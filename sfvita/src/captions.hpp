#pragma once
#include "common.hpp"

struct CaptionCue {
    int start, end;
    string text;
};
using CueList = vector<CaptionCue>;

// WebVTT allows MM:SS.mmm; SRT uses HH:MM:SS,mmm.
int captionTime(string value) {
    value = trimValue(value);
    replace(value.begin(), value.end(), ',', '.');
    int h = 0, m = 0, s = 0, ms = 0;
    if (sscanf(value.c_str(), "%3d:%2d:%2d.%3d", &h, &m, &s, &ms) != 4) {
        h = 0;
        if (sscanf(value.c_str(), "%2d:%2d.%3d", &m, &s, &ms) != 3) return -1;
    }
    if (h < 0 || h > 99 || m < 0 || m > 59 || s < 0 || s > 59 || ms < 0) return -1;
    return ((h * 60 + m) * 60 + s) * 1000 + ms;
}
template<class Fn> void captionLines(const string &data, Fn line) {
    for (size_t i = 0; i < data.size();) {
        auto j = data.find('\n', i);
        line(trimValue(data.substr(i, min(j - i, size_t(8192)))));
        if (j == string::npos) break;
        i = j + 1;
    }
}
CueList parseCaptions(const string &data, int64_t videoBaseMs = 0, int segmentMs = 0, int length = 0) {
    CueList cues;
    int64_t offset = 0;
    bool mapped = false;
    int start = -1, end = -1;
    string body;
    auto flush = [&] {
        if (start >= 0 && end > start && !body.empty() && cues.size() < 8000) {
            auto line = plain(body);
            if (!line.empty()) cues.push_back({start, end, move(line)});
        }
        start = end = -1;
        body.clear();
    };
    captionLines(data, [&](const string &line) {
        if (line.empty()) { flush(); return; }
        if (length && line.rfind("X-TIMESTAMP-MAP=", 0) == 0) {
            auto local = line.find("LOCAL:"), pts = line.find("MPEGTS:");
            if (local == string::npos || pts == string::npos) return;
            int ms = captionTime(line.substr(local + 6));
            auto ticks = strtoll(line.c_str() + pts + 7, nullptr, 10);
            if (ms < 0 || ticks < 0 || ticks >= (1LL << 33)) return;
            offset = ticks / 90 - ms - videoBaseMs;
            constexpr int64_t wrap = (1LL << 33) / 90;
            offset %= wrap;
            if (offset < -wrap / 2) offset += wrap;
            if (offset > wrap / 2) offset -= wrap;
            mapped = true;
            return;
        }
        auto split = line.find("-->");
        if (split != string::npos) {
            flush();
            start = captionTime(line.substr(0, split));
            end = captionTime(line.substr(split + 3));
        } else if (start >= 0 && body.size() < 512) {
            if (!body.empty()) body += ' ';
            body += line.substr(0, 512 - body.size());
        }
    });
    flush();
    stable_sort(cues.begin(), cues.end(), [](const auto &a, const auto &b) { return a.start < b.start; });
    // Some segments use a local zero instead of programme timestamps.
    if (!mapped && length && !cues.empty() && cues.back().end <= length + 500 && cues.front().start < segmentMs)
        offset = segmentMs;
    for (auto &cue : cues) {
        cue.start += offset;
        cue.end += offset;
    }
    return cues;
}
string captionAt(const CueList &cues, int ms) {
    auto p = upper_bound(cues.begin(), cues.end(), ms, [](int t, const CaptionCue &c) { return t < c.start; });
    if (p == cues.begin()) return {};
    --p;
    return ms < p->end ? p->text : "";
}
struct CaptionSegment {
    int start, length;
    string url;
};
vector<CaptionSegment> captionSegments(const string &data, const string &base, int first) {
    vector<CaptionSegment> list;
    int length = 0;
    captionLines(data, [&](const string &line) {
        if (line.empty() || list.size() >= 10000 || first > INT_MAX - 120000) return;
        if (line.rfind("#EXTINF:", 0) == 0)
            length = int(min(120., max(0., atof(line.c_str() + 8))) * 1000 + .5);
        else if (line.front() != '#' && length) {
            auto url = absolute(base, line);
            if (captionUrl(url)) list.push_back({first, length, move(url)});
            first += length;
            length = 0;
        }
    });
    return list;
}

// A separate client fetches text only after a track is enabled. It never
// holds the display lock during network requests or parsing.
struct Captions {
    vector<CaptionTrack> tracks;
    string referer, preference;
    int64_t baseMs = 0;
    Thread worker = nullptr;
    Mutex lock;
    atomic<bool> quit{false}, abortRequest{false}, failed{false};
    atomic<int> requested{-1}, position{0};
    CueList current, next;
    int loaded = -1;
    void configure(Stream &stream, int64_t startMs) {
        baseMs = startMs;
        tracks = move(stream.captions);
        referer = stream.referer;
        auto rank = [](const CaptionTrack &t) {
            if (t.language == "pt-br") return 0;
            return audioMatch(t.language, "pt") || lower(t.label).find("portug") != string::npos ? 1 : 2;
        };
        stable_sort(tracks.begin(), tracks.end(), [&](auto &a, auto &b) { return rank(a) < rank(b); });
    }
    int preferred() const {
        for (size_t i = 0; i < tracks.size(); ++i)
            if (!preference.empty() && tracks[i].key() == preference) return int(i);
        return -1;
    }
    void select(int index) {
        if (index < -1 || index >= int(tracks.size())) return;
        preference = index < 0 ? "" : tracks[index].key();
        failed = false;
        requested = index;
        abortRequest = true;
        if (index >= 0 && !worker) {
            lock.init();
            worker = launch([](void *p) { static_cast<Captions *>(p)->loop(); return 0; }, this, "legendas");
            if (!worker) { lock.destroy(); failed = true; }
        }
    }
    void close() {
        quit = abortRequest = true;
        if (worker) {
            join(worker);
            worker = nullptr;
            lock.destroy();
        }
        current = {}; next = {}; tracks.clear();
        requested = loaded = -1;
        quit = failed = false;
    }
    string at(int ms) {
        position = ms;
        if (!worker || requested < 0) return {};
        Guard g(lock);
        if (loaded != requested) return {};
        auto line = captionAt(current, ms);
        return line.empty() ? captionAt(next, ms) : line;
    }
    void loop() {
        Client client("pt");
        client.liveTimeouts();
        while (!quit) {
            abortRequest = false;
            int index = requested.load();
            if (index < 0) { sleepMS(40); continue; }
            auto active = [&] { return !quit && !abortRequest && requested == index; };
            auto fetch = [&](const string &url) {
#ifdef UI_TEST
                if (url == "https://fixture.invalid/pt.vtt") {
                    Reply rep;
                    rep.data = "WEBVTT\n\n00:01.000 --> 00:04.000\nTeste de legendas em português.\n";
                    return rep;
                }
#endif
                return active() ? client.get(url, &abortRequest, referer, 1500000) : Reply{};
            };
            auto publish = [&](CueList cues, bool future) {
                if (!active()) return;
                Guard g(lock);
                if (future) next = move(cues);
                else {
                    loaded = index;
                    current = move(cues);
                    next.clear();
                }
            };
            auto playlist = fetch(tracks[index].url);
            if (!active()) continue;
            if (playlist.data.rfind("#EXTM3U", 0) != 0) {
                auto cues = parseCaptions(playlist.data);
                if (active()) failed = cues.empty();
                publish(move(cues), false);
            } else if (playlist.data.find("#EXT-X-KEY:") == string::npos) {
                int first = playlist.data.find("#EXT-X-ENDLIST") == string::npos ? position.load() : 0;
                string cached;
                CueList prefetched;
                while (active()) {
                    auto segments = captionSegments(playlist.data, playlist.url, first);
                    if (segments.empty()) { failed = true; break; }
                    bool live = playlist.data.find("#EXT-X-ENDLIST") == string::npos;
                    int shown = -1;
                    while (active()) {
                        int ms = position.load();
                        auto p = upper_bound(segments.begin(), segments.end(), ms,
                            [](int t, const CaptionSegment &s) { return t < s.start; });
                        int i = max(0, int(p - segments.begin()) - 1);
                        const auto &s = segments[i];
                        if (live && ms >= s.start + s.length) break;
                        if (i != shown) {
                            auto load = [&](const CaptionSegment &seg) {
                                auto rep = fetch(seg.url);
                                if (active()) failed = rep.data.empty();
                                return parseCaptions(rep.data, baseMs, seg.start, seg.length);
                            };
                            publish(s.url == cached ? move(prefetched) : load(s), false);
                            cached.clear();
                            if (active() && i+1 < int(segments.size())) {
                                cached = segments[i+1].url;
                                prefetched = load(segments[i+1]);
                                publish(prefetched, true);
                            }
                            shown = i;
                        }
                        sleepMS(40);
                    }
                    if (!active() || !live) break;
                    for (int n = 0; n < 10 && active(); ++n) sleepMS(40);
                    playlist = fetch(tracks[index].url);
                    if (!active()) break;
                    auto update = captionSegments(playlist.data, playlist.url, 0);
                    first = position.load();
                    if (!update.empty())
                        for (auto &old : segments)
                            if (old.url == update.front().url) { first = old.start; break; }
                }
            } else failed = true;
            while (active()) sleepMS(40);
        }
    }
};
