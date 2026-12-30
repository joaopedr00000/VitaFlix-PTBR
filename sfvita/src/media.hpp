#pragma once
#include "common.hpp"
#include <climits>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
#include <libavutil/opt.h>
}
// Fixed +6.02 dB on decoded stereo PCM. A shared peak limiter preserves
// channel balance and uses the existing output block, without adding latency.
struct StereoGain {
    static constexpr int unity = 1 << 15, target = 2 * unity;
    int gain = target;
    void apply(int16_t *pcm, int frames) {
        int peak = 0;
        for (int i = 0; i < frames * 2; ++i)
            peak = max(peak, abs(int(pcm[i])));
        int ceiling = peak <= 16383 ? target : max(unity, 32767 * unity / peak);
        gain = min(gain, ceiling);
        for (int i = 0; i < frames; ++i) {
            // Return to 2x gradually (~100 ms at 48 kHz) after a loud block.
            gain = min(ceiling, gain + 7);
            pcm[2*i] = int(pcm[2*i]) * gain / unity;
            pcm[2*i+1] = int(pcm[2*i+1]) * gain / unity;
        }
    }
};
// Budget for one 8-bit 4:2:0 software decoder surface, including alignment.
constexpr int64_t maxDecodePixels = (14LL << 20) * 2 / 3;
bool sourceVideoSize(int w, int h) {
    return w >= 2 && h >= 2 && int64_t(w) * h <= maxDecodePixels;
}
// Cached, bounded scaler: no allocation for already-native pictures.
struct VideoScaler {
    SwsContext *ctx = nullptr;
    ~VideoScaler() { reset(); }
    void reset() { sws_freeContext(ctx); ctx = nullptr; }
    bool scale(const uint8_t *const src[4], const int stride[4], int sw, int sh,
               AVPixelFormat fmt, uint8_t *const dst[4], const int pitch[4], int dw, int dh) {
        if (!sourceVideoSize(sw,sh) || !vitaVideoSize(dw,dh) ||
            (fmt != AV_PIX_FMT_NV12 && fmt != AV_PIX_FMT_YUV420P && fmt != AV_PIX_FMT_YUVJ420P))
            return false;
        ctx = sws_getCachedContext(ctx,sw,sh,fmt,dw,dh,fmt,SWS_POINT,nullptr,nullptr,nullptr);
        return ctx && sws_scale(ctx,src,stride,0,sh,dst,pitch)==dh;
    }
};
atomic<bool> cancelled{false};
// Download compressed HLS segments independently from the decoder. Each
// track has its own cursor so separate audio cannot evict the video queue.
atomic<int> aheadMs{-1};
atomic<int> nextCount{0};
int bufferGoal = 45000;
atomic<int> availableWindowMs{0};
atomic<bool> cacheSaturated{false};
constexpr int prefetchSegments = 48;
constexpr int prefetchMaxMs = 180000;
int reserveTarget(bool recovering = false) {
    int window = availableWindowMs.load();
    int target = recovering ? 1500 : bufferGoal;
    return window > 0 ? min(target, window) : target;
}
// A refill only needs a short playable runway. Prefetch keeps filling the
// full configured reserve in parallel, even after playback resumes.
bool bufferReady(bool recovering, int ahead, int goal, unsigned waited, bool full,
                 unsigned pictures, int audioSamples, bool audioClock, int startupFrames) {
    if (!pictures) return false;
    if (recovering) {
        bool audioReady = !audioClock || audioSamples >= 4096 || full;
        return audioReady && (full || (pictures >= 6 && (ahead < 0 || ahead >= goal || waited >= 900)) ||
                              (waited >= 1500 && pictures >= 3));
    }
    return (ahead < 0 || ahead >= goal || cacheSaturated || waited >= unsigned(min(30000, goal + 5000))) &&
           (pictures >= unsigned(startupFrames) || full) && (audioSamples >= 16384 || !audioClock || full);
}
struct Download {
    struct Segment {
        string url;
        int ms;
    };
    struct Track {
        vector<Segment> segs;
        string playlist;
        int pos = -1;
    };
    struct Worker {
        Download *owner = nullptr;
        Thread thread = nullptr;
        string url;
        atomic<bool> stop{false};
    };
    Worker workers[3];
    Mutex m;
    atomic<bool> quit{false};
    Stream stream;
    vector<Track> tracks;
    map<string, pair<int, int>> keys;
    map<string, string> ready;
    set<string> failed;
    size_t bytes = 0;
    int hits = 0, misses = 0, parallel = 0;
    static constexpr unsigned limit = 36u << 20;
    static constexpr unsigned maxReady = prefetchSegments * 2;
    size_t budget = limit;
    bool live = false;
    atomic<bool> initialPlaylist{true};
    void init(const Stream &s, bool isLive) {
        live = isLive;
        stream = s;
        m.init();
        aheadMs = -1;
        nextCount = 0;
        availableWindowMs = 0;
        cacheSaturated = false;
        for (auto &w : workers) {
            if (parallel >= 2 && s.manifest.find("TYPE=AUDIO") == string::npos)
                break;
            w.owner = this;
            w.thread = launch(
                [](void *x) {
                    auto &job = *(Worker *)x;
                    job.owner->loop(job);
                    return 0;
                },
                &w, "HLS");
            if (w.thread)
                parallel++;
        }
    }
    string get(Client &c, const string &url, atomic<bool> *stop) {
        if (verify) {
            if (url.rfind("https://fixture.invalid/", 0) != 0)
                return "";
            string name = url.substr(24);
            if (!key(name))
                return "";
            if (name.size() > 3 && name.substr(name.size() - 3) == ".ts") {
                int delay = name == "check0.ts"   ? 180
                            : name == "check1.ts" ? 6100
                            : name == "check3.ts" ? 5600
                                                  : 1700;
                for (int t = 0; t < delay && !*stop; t += 20)
                    sleepMS(20);
            }
            return load(save + name);
        }
        // Reuse the resolver's response once, then refresh sliding playlists
        // from the network. A generated master with separate audio stays fixed.
        if (url == stream.url && !stream.manifest.empty() &&
            (!live || stream.manifest.find("#EXTINF:") == string::npos || initialPlaylist.exchange(false))) {
            return stream.manifest;
        }
        return c.get(url, stop, stream.referer, 12 << 20).data;
    }
    void index(const string &url, const string &text) {
        Track t;
        t.playlist = url;
        size_t i = 0;
        int len = 0;
        while (i < text.size() && t.segs.size() < 10000) {
            auto end = text.find_first_of("\r\n", i);
            auto line = text.substr(i, end - i);
            if (line.compare(0, 8, "#EXTINF:") == 0)
                len = int(1000 * min(120., max(.01, atof(line.c_str() + 8))));
            if (!line.empty() && line[0] != '#' && len) {
                auto link = absolute(url, line);
                if (link.rfind("https://", 0) == 0)
                    t.segs.push_back({move(link), len});
                len = 0;
            }
            if (end == string::npos)
                break;
            i = end + 1;
        }
        if (t.segs.empty() || !parallel)
            return;
        Guard g(m);
        // Refresh sliding live playlists, retaining the consumer position by URL.
        auto old = find_if(tracks.begin(), tracks.end(), [&](const Track &v) { return v.playlist == url; });
        if (old == tracks.end()) {
            if (tracks.size() >= 3) return;
            tracks.push_back(move(t));
        } else {
            if (old->pos >= 0 && old->pos < (int)old->segs.size()) {
                const auto &current = old->segs[old->pos].url;
                auto it = find_if(t.segs.begin(), t.segs.end(), [&](const Segment &v) { return v.url == current; });
                if (it != t.segs.end()) t.pos = int(it - t.segs.begin());
            }
            *old = move(t);
        }
        keys.clear();
        for (int lane = 0; lane < (int)tracks.size(); ++lane)
            for (int n = 0; n < (int)tracks[lane].segs.size(); ++n)
                keys[tracks[lane].segs[n].url] = {lane, n};
        for (auto it = ready.begin(); it != ready.end();) {
            if (!keys.count(it->first)) { bytes -= it->second.capacity(); it = ready.erase(it); }
            else ++it;
        }
        for (auto it = failed.begin(); it != failed.end();) {
            if (!keys.count(*it)) it = failed.erase(it); else ++it;
        }
        report();
    }
    bool active(const string &url) {
        for (auto &w : workers)
            if (w.url == url)
                return true;
        return false;
    }
    bool wanted(const string &url) {
        auto i = keys.find(url);
        if (i == keys.end())
            return false;
        auto &t = tracks[i->second.first];
        int n = i->second.second;
        return t.pos >= 0 && n >= t.pos && n <= t.pos + prefetchSegments;
    }
    void report() {
        int minimum = INT_MAX, window = INT_MAX, count = 0;
        bool blocked = false;
        for (auto &t : tracks) {
            if (t.pos < 0)
                continue;
            int n = t.pos + 1, ms = 0, total = 0;
            for (int k = n; k < (int)t.segs.size() && k <= t.pos + prefetchSegments; ++k)
                total += t.segs[k].ms;
            while (n < (int)t.segs.size() && ready.count(t.segs[n].url)) {
                ms += t.segs[n++].ms;
                count++;
            }
            if (n < (int)t.segs.size() && failed.count(t.segs[n].url))
                blocked = true;
            // A finished lane must not hold a still-playing lane at zero.
            if (total > 0) {
                minimum = min(minimum, ms);
                window = min(window, total);
            }
        }
        aheadMs = minimum == INT_MAX ? -1 : minimum;
        availableWindowMs = window == INT_MAX ? 0 : window;
        cacheSaturated = blocked || bytes >= budget * 9 / 10 || ready.size() >= maxReady;
        nextCount = count;
    }
    void plan(Worker &w) {
        if (bytes >= budget || ready.size() >= maxReady)
            return;
        int best = prefetchMaxMs + 1;
        for (auto &t : tracks) {
            if (t.pos < 0)
                continue;
            int ms = 0;
            for (int n = t.pos + 1;
                 n < (int)t.segs.size() && n <= t.pos + prefetchSegments && ms < min(prefetchMaxMs, max(45000, bufferGoal * 2)); n++) {
                auto &s = t.segs[n];
                if (ms < best && !ready.count(s.url) && !active(s.url) && !failed.count(s.url)) {
                    best = ms;
                    w.url = s.url;
                    break;
                }
                ms += s.ms;
            }
        }
        w.stop = false;
    }
    void loop(Worker &w) {
        Client c(stream.language);
        if (live) c.liveTimeouts();
        while (!quit && !cancelled) {
            string url;
            {
                Guard g(m);
                if (quit)
                    break;
                plan(w);
                url = w.url;
            }
            if (url.empty()) {
                sleepMS(30);
                continue;
            }
            string data;
            for (int attempt = 0; attempt < (live ? 1 : 3) && !quit && !cancelled && !w.stop && data.empty(); ++attempt) {
                if (attempt) for (int ms = 0; ms < attempt * 200 && !quit && !cancelled && !w.stop; ms += 20) sleepMS(20);
                if (!quit && !cancelled && !w.stop) data = get(c, url, &w.stop);
            }
            {
                Guard g(m);
                w.url.clear();
                if (!w.stop && wanted(url)) {
                    if (data.empty())
                        failed.insert(url);
                    else if (!ready.count(url) && bytes + data.capacity() <= budget && ready.size() < maxReady) {
                        bytes += data.capacity();
                        ready.emplace(url, move(data));
                    } else {
                        // A segment that cannot fit the bounded cache is fetched on demand.
                        failed.insert(url);
                    }
                }
                report();
            }
        }
    }
    // Some hosts label HLS transport streams with a CDN-specific suffix.
    // Normalize only media entries of a provider playlist, on the reader
    // thread. Worker threads continue to use original, absolute HTTPS URLs.
    map<string, string> transports;
    void normalize(const string &url, string &text) {
        if (stream.language != "de" && stream.language != "es" && stream.language != "fr" &&
            stream.language != "pl" && stream.language != "pt")
            return;
        if (text.find("#EXT-X-BYTERANGE") != string::npos || text.find("#EXT-X-MAP") != string::npos ||
            text.find("#EXT-X-KEY") != string::npos)
            return;
        size_t i = 0;
        bool segment = false;
        string out;
        while (i < text.size()) {
            auto end = text.find_first_of("\r\n", i);
            string line = text.substr(i, end - i);
            if (line.rfind("#EXTINF:", 0) == 0)
                segment = true;
            if (segment && !line.empty() && line[0] != '#') {
                segment = false;
                string remote = absolute(url, line);
                string path = remote.substr(0, remote.find('?'));
                auto dot = path.rfind('.');
                string suffix = dot == string::npos ? "" : lower(path.substr(dot));
                bool megaTS = path == "https://mgeb.space/includes/hls.php" &&
                              remote.find("&file=") != string::npos &&
                              (remote.find(".ts&") != string::npos || remote.compare(remote.size()-3, 3, ".ts") == 0);
                if ((suffix == ".woff2" || suffix == ".image" || megaTS) && !origin(remote).empty() &&
                    transports.size() < 12000) {
                    line = "https://transport.invalid/" + to_string(transports.size()) + ".ts";
                    transports.emplace(line, move(remote));
                }
            }
            if (!line.empty()) {
                out += line;
                out += '\n';
            }
            if (end == string::npos)
                break;
            i = end + 1;
        }
        text = move(out);
    }
    static bool transportPayload(string &s) {
        // Only accept a sequence of synchronized 188-byte MPEG-TS packets.
        // Discard any non-media prefix before handing packets to the demuxer.
        for (size_t off = 0; off < 65536 && off + 188 * 7 <= s.size(); off++) {
            if (s[off] != 0x47)
                continue;
            unsigned n = 0;
            for (; n < 7; n++)
                if (s[off + n * 188] != 0x47 || !(s[off + n * 188 + 3] & 0x30))
                    break;
            if (n == 7) {
                s.erase(0, off);
                return true;
            }
        }
        return false;
    }
    string read(Client &c, const string &requestUrl) {
        auto actual = transports.find(requestUrl);
        const string &url = actual == transports.end() ? requestUrl : actual->second;
        if (url.rfind("https://transport.invalid/", 0) == 0)
            return {};
        string data;
        bool isSegment = false;
        {
            Guard g(m);
            auto k = keys.find(url);
            if (k != keys.end()) {
                isSegment = true;
                auto &t = tracks[k->second.first];
                int old = t.pos;
                t.pos = k->second.second;
                if (old >= 0 && t.pos != old + 1)
                    failed.clear();
                for (auto it = ready.begin(); it != ready.end();) {
                    if (!wanted(it->first)) {
                        bytes -= it->second.capacity();
                        it = ready.erase(it);
                    } else
                        ++it;
                }
                for (auto &w : workers)
                    if (!w.url.empty() && !wanted(w.url))
                        w.stop = true;
                report();
            }
        }
        if (isSegment) {
            while (!cancelled) {
                bool wait = false;
                {
                    Guard g(m);
                    auto p = ready.find(url);
                    if (p != ready.end()) {
                        bytes -= p->second.capacity();
                        data = move(p->second);
                        ready.erase(p);
                        hits++;
                        report();
                    } else
                        wait = active(url);
                }
                if (!wait)
                    break;
                sleepMS(6);
            }
            if (data.empty())
                misses++;
        }
        for (int n = 0; n < (live ? 2 : 3) && !cancelled && data.empty(); n++) {
            if (n) for (int ms = 0; ms < n * 200 && !cancelled; ms += 20) sleepMS(20);
            if (!cancelled) data = get(c, url, &cancelled);
        }
        if (actual != transports.end())
            return transportPayload(data) ? move(data) : string();
        if (data.compare(0, 7, "#EXTM3U") == 0 && data.find("#EXTINF:") != string::npos) {
            // Live and VOD both benefit from compressed segment prefetch.
            // Byte-range segments reuse URLs and cannot use this URL-keyed cache.
            if (data.find("#EXT-X-BYTERANGE") == string::npos)
                index(url, data);
            normalize(url, data);
        }
        return data;
    }
    void close() {
        quit = true;
        {
            Guard g(m);
            for (auto &w : workers)
                w.stop = true;
        }
        for (auto &w : workers)
            join(w.thread);
        m.destroy();
    }
};
static Download *downloads = nullptr;
static Client *mainClient = nullptr;
extern "C" void *sc_read_url(const char *u, const unsigned char **p, int *n) {
    if (cancelled || !downloads || !mainClient)
        return nullptr;
    auto data = downloads->read(*mainClient, u);
    if (data.empty())
        return nullptr;
    auto s = new string(move(data));
    *p = (const unsigned char *)s->data();
    *n = int(s->size());
    return s;
}
extern "C" void sc_release(void *p) {
    delete (string *)p;
}
// Some SuperFlix hosts serve a short video instead of the requested title.
// Only match known clip lengths on this provider, never a live window.
bool superNotice(int64_t durationUs) {
    return durationUs > 0 && (durationUs <= 10000000 ||
                              (durationUs >= 29000000 && durationUs < 31000000));
}
struct Media {
    Download cache;
    AVFormatContext *f = nullptr;
    int vi = -1, ai = -1;
    bool hevcRejected = false, resolutionRejected = false;
    bool shortNotice = false;
    AVCodecContext *video = nullptr, *audio = nullptr;
    SwrContext *swr = nullptr;
    AVFrame *frame = av_frame_alloc();
    AVPacket *pkt = av_packet_alloc();
    int rate = 0, fmt = -1, channels = 0;
    ~Media() {
        av_packet_free(&pkt);
        av_frame_free(&frame);
        swr_free(&swr);
        avcodec_free_context(&video);
        avcodec_free_context(&audio);
        avformat_close_input(&f);
        if (downloads == &cache) {
            cache.close();
            downloads = nullptr;
            mainClient = nullptr;
        }
    }
    AVCodecContext *decoder(int i) {
        if (i < 0)
            return nullptr;
        auto par = f->streams[i]->codecpar;
        auto d = avcodec_find_decoder(par->codec_id);
        if (!d)
            return nullptr;
        auto c = avcodec_alloc_context3(d);
        if (!c)
            return nullptr;
        if (avcodec_parameters_to_context(c, par) < 0) {
            avcodec_free_context(&c);
            return nullptr;
        }
        c->thread_count = 1;
        if (par->codec_type == AVMEDIA_TYPE_VIDEO)
            c->max_pixels = maxDecodePixels;
        if (par->codec_id == AV_CODEC_ID_H264)
            c->skip_loop_filter = AVDISCARD_ALL;
        if (avcodec_open2(c, d, nullptr) < 0)
            avcodec_free_context(&c);
        return c;
    }
    bool open(Client &cli, const Stream &s, bool live = false, bool reconnect = false,
              bool superflix = false) {
        av_log_set_level(AV_LOG_QUIET);
        mainClient = &cli;
        downloads = &cache;
        if (live) cli.liveTimeouts();
        cache.init(s, live);
        f = avformat_alloc_context();
        if (!f || !pkt || !frame)
            return false;
        f->interrupt_callback.callback = [](void *) -> int { return cancelled.load(); };
        // Some live broadcasts start between keyframes: wait for the SPS/PPS.
        f->probesize = 5 << 20;
        f->max_analyze_duration = 7000000;
        AVDictionary *o = nullptr;
        for (auto k : {"http_multiple", "http_persistent", "http_seekable"})
            av_dict_set(&o, k, "0", 0);
        av_dict_set(&o, "protocol_whitelist", "crypto,https", 0);
        // Start at the earliest available live segment to build a safety reserve.
        av_dict_set(&o, "live_start_index", live && reconnect ? "-3" : "0", 0);
        int ret = avformat_open_input(&f, s.url.c_str(), av_find_input_format("hls"), &o);
        av_dict_free(&o);
        if (ret < 0) return false;
        // HLS usually knows the full duration after opening the media playlist.
        // Some demuxers only expose it after stream probing.
        auto notice = [&] {
            if (live || !superflix || !superNotice(f->duration)) return false;
            logmsg("SuperFlix: skipping short clip ms=" + to_string(f->duration / 1000));
            shortNotice = true;
            return true;
        };
        if (notice() || avformat_find_stream_info(f, nullptr) < 0 || notice()) return false;
        vi = av_find_best_stream(f, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        if (vi < 0)
            return false;
        auto vp = f->streams[vi]->codecpar;
        if (vp->codec_id != AV_CODEC_ID_H264 && vp->codec_id != AV_CODEC_ID_HEVC)
            return false;
        if (!vp->width || !vp->height) {
            logmsg("Video: missing dimensions after probe");
            return false;
        }
        if (!sourceVideoSize(vp->width, vp->height) || (vp->width & 1) || (vp->height & 1)) {
            resolutionRejected = true;
            return false;
        }
        if ((vp->codec_id == AV_CODEC_ID_HEVC && !experimentalHEVC) ||
            (vp->format != AV_PIX_FMT_NONE && vp->format != AV_PIX_FMT_YUV420P &&
             vp->format != AV_PIX_FMT_YUVJ420P) || vp->bits_per_raw_sample > 8) {
            hevcRejected = vp->codec_id == AV_CODEC_ID_HEVC;
            return false;
        }
        // Leave more space for reference frames on high-resolution software decodes.
        if (int64_t(vp->width) * vp->height > 1920 * 1088) {
            Guard g(cache.m);
            cache.budget = 12u << 20;
            cache.report();
        }
        int priority = -1;
        for (unsigned i = 0; i < f->nb_streams; i++) {
            auto st = f->streams[i];
            auto lang = av_dict_get(st->metadata, "language", nullptr, 0);
            if (st->codecpar->codec_type != AVMEDIA_TYPE_AUDIO ||
                !avcodec_find_decoder(st->codecpar->codec_id))
                continue;
            string l = lang ? lang->value : "";
            int score = (audioMatch(l, s.language) ? 8 : 0) +
                        ((st->disposition & AV_DISPOSITION_DEFAULT) ? 2 : 0) +
                        (st->codecpar->codec_id == AV_CODEC_ID_AAC);
            if (score > priority) {
                priority = score;
                ai = i;
            }
        }
        video = decoder(vi);
        audio = decoder(ai);
        if (!video) return false;
        if (!sourceVideoSize(video->width, video->height)) {
            resolutionRejected = true;
            return false;
        }
        if (audio)
            logmsg("Traccia " + to_string(ai) + " " + avcodec_get_name(audio->codec_id));
        return true;
    }
    // Build the resampler from the first decoded frame. Some HLS programs
    // advertise a missing or provisional channel layout while probing.
    int convert(AVFrame *fr, uint8_t *out, int limit) {
        int hz = fr->sample_rate ? fr->sample_rate : audio->sample_rate, ch = fr->ch_layout.nb_channels;
        if (ch <= 0 || hz < 8000 || hz > 192000)
            return -1;
        if (!swr || hz != rate || fmt != fr->format || channels != ch) {
            swr_free(&swr);
            AVChannelLayout src = {}, stereo = AV_CHANNEL_LAYOUT_STEREO;
            if (fr->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC)
                av_channel_layout_default(&src, ch);
            else
                av_channel_layout_copy(&src, &fr->ch_layout);
            int r = swr_alloc_set_opts2(&swr, &stereo, AV_SAMPLE_FMT_S16, 48000, &src,
                                        (AVSampleFormat)fr->format, hz, 0, nullptr);
            av_channel_layout_uninit(&src);
            if (r < 0 || !swr || swr_init(swr) < 0) {
                swr_free(&swr);
                return -1;
            }
            rate = hz;
            fmt = fr->format;
            channels = ch;
            logmsg("PCM " + to_string(ch) + "ch " + to_string(hz) + " Hz -> stereo 48000 Hz");
        }
        return swr_convert(swr, &out, limit, (const uint8_t **)fr->extended_data, fr->nb_samples);
    }
    int timeMs(int i, int64_t pts) {
        return pts == AV_NOPTS_VALUE ? 0
                                     : int(av_rescale_q(pts, f->streams[i]->time_base, {1, 1000}) -
                                           (f->start_time == AV_NOPTS_VALUE ? 0 : f->start_time / 1000));
    }
    template <class Fn> void decode(AVCodecContext *c, AVPacket *pk, Fn fn) {
        if (!c || avcodec_send_packet(c, pk) < 0)
            return;
        while (!cancelled && avcodec_receive_frame(c, frame) >= 0) {
            fn(frame);
            av_frame_unref(frame);
        }
    }
};
