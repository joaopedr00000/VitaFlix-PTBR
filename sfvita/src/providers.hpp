#pragma once
#include "provider.hpp"
#include <sys/stat.h>
#include <ctime>
// Native versions of the catalogue and episode flows from Streamflix for Android.
namespace SC {
#include "registry.inc"
struct Feed {
    int src = 0, tab = 0, pg = 1, season = -1;
    string q;
    Title show;
    // Freeze the host at queue time, even if the user edits the settings during a download.
    string scUrl;
    string baseUrl() const { return src <= EN ? scSite(codes[src], scUrl) : roots[src]; }
    string address(bool alsoTV = false) const {
        if (liveSource(src))
            return roots[src];
        if (src == NASA)
            return show.id ? show.slug : roots[NASA] + "/";
        const string &base = roots[src];
        string p = to_string(pg), text = escape(q);
        bool tv = alsoTV || tab == 2;
        if (show.id) {
            if (src <= EN)
                return details(show, season, codes[src], scUrl);
            if (src == FR)
                return base + "/engine/ajax/sx.php?id=" + to_string(show.id);
            return show.slug;
        }
        if (src <= EN)
            return catalog(tab, pg, q, codes[src], scUrl);
        if (src == SUPERFLIX) {
            if (tab == 3) return base + "/pesquisar?q=" + text + "&page=" + p;
            string section = !tv ? "filmes" : q == "@animes" ? "animes" : q == "@doramas" ? "doramas" : "series";
            return base + "/" + section + "?page=" + p;
        }
        if (src == FR)
            return base + (tab == 3 ? "/engine/ajax/search.php"
                           : tv     ? "/s-tv/page/" + p
                                    : "/films/page/" + p + "/");
        if (src == DE)
            return base +
                   (tab == 3 ? "/search/title/" + text + "/"
                    : tv     ? "/serien/view/page/"
                             : "/movies/new/page/") +
                   p;
        return "";
    }
    string post() const {
        return src == FR && tab == 3 && !show.id ? "query=" + escape(q) + "&page=" + to_string(pg) : "";
    }
};
string lower(string a) {
    for (auto &c : a)
        c = tolower((unsigned char)c);
    return a;
}
string plain(const string &x) {
    string s;
    bool tag = false;
    for (char c : x) {
        if (c == '<')
            tag = true;
        else if (c == '>')
            tag = false;
        else if (!tag)
            s += c;
    }
    s = clean(s);
    auto i = s.find_first_not_of(" ");
    return i == string::npos ? "" : s.substr(i, s.find_last_not_of(' ') - i + 1);
}
string attr(const string &x, string key, size_t start = 0) {
    auto end = x.find('>', start);
    auto i = x.find(" " + key + "=", start);
    if (i == string::npos || i >= end)
        return "";
    i += key.size() + 2;
    if (i >= x.size() || (x[i] != '\'' && x[i] != '"'))
        return "";
    return entity(quoted(x, i));
}
string txt(const string &b, const string &marker, const string &end = "<") {
    auto a = b.find(marker);
    if (a == string::npos)
        return "";
    return plain(part(b, ">", end, a));
}
template <typename F> void blocks(const string &s, const string &marker, F add) {
    for (size_t a = s.find(marker); a != string::npos;) {
        size_t b = s.find(marker, a + marker.size());
        add(s.substr(a, min(size_t(100000), b - a)));
        a = b;
    }
}
void embedCaptions(Stream &s, const string &base, const string &html) {
    blocks(html, "<track ", [&](const string &tag) {
        auto kind = lower(attr(tag, "kind"));
        if (kind.empty() || kind == "subtitles" || kind == "captions")
            s.addCaption(base, attr(tag, "src"), attr(tag, "srclang"), attr(tag, "label"));
    });
    for (string marker : {"var tracks", "\"tracks\":", "tracks:", "\"subtitles\":"}) {
        auto pos = html.find(marker);
        if (pos == string::npos) continue;
        auto start = html.find('[', pos);
        if (start == string::npos || start - pos > 48) continue;
        J tracks = cJSON_ParseWithLength(html.data() + start, min(size_t(65536), html.size() - start)), row;
        cJSON_ArrayForEach(row, tracks) {
            auto kind = lower(str(row, "kind")), url = str(row, "file");
            if (url.empty()) url = str(row, "src");
            if (url.empty()) url = str(row, "url");
            if (kind == "subtitles" || kind == "captions" ||
                (kind.empty() && (url.find(".vtt") != string::npos || url.find(".srt") != string::npos)))
                s.addCaption(base, url, str(row, "srclang").empty() ? str(row, "lang") : str(row, "srclang"),
                             str(row, "label"));
        }
        cJSON_Delete(tracks);
    }
}
int numberAt(const string &s, const string &marker) {
    auto a = s.find(marker);
    if (a == string::npos)
        return 0;
    a += marker.size();
    if (a >= s.size() || !isdigit((unsigned char)s[a]))
        return 0;
    return atoi(s.substr(a, 9).c_str());
}
int stableID(const string &s) {
    uint32_t h = 2166136261u;
    for (unsigned char c : s)
        h = (h ^ c) * 16777619;
    return int(h & 0x7fffffff) | 1;
}
bool valid(const Title &t) {
    return t.id > 0 && !t.name.empty() &&
           (t.src <= EN ? key(t.slug)
                        : (liveSource(t.src) ? key(t.slug) : origin(t.slug) == origin(roots[t.src])));
}
void append(Page &p, Title t) {
    if (!valid(t) || p.list.size() >= 160)
        return;
    for (auto &k : p.list)
        if (k.id == t.id && k.tv == t.tv)
            return;
    p.list.push_back(move(t));
}
#include "superflix.inc"
bool deEpisode(const string &name, int &s, int &e, size_t &cut) {
    auto n = lower(name);
    for (auto i = n.rfind('s'); i != string::npos && i > 0; i = n.rfind('s', i - 1)) {
        if (sscanf(n.c_str() + i, "s%3de%4d", &s, &e) == 2) {
            cut = i;
            return true;
        }
    }
    return false;
}
Page listings(const Feed &f, const string &html) {
    if (f.src == SUPERFLIX)
        return superCatalog(html);
    if (f.src <= EN) {
        auto p = parse(html, codes[f.src]);
        for (auto &t : p.list) {
            t.src = f.src;
            t.sub = t.sub && f.src == IT;
        }
        return p;
    }
    Page p;
    const auto &root = roots[f.src];
    auto poster = [&](Title &t, const string &b, size_t off = 0) {
        auto i = b.find("<img", off);
        auto img = attr(b, "src", i);
        if (img.empty())
            img = attr(b, "data-src", i);
        t.poster = absolute(root + "/", img);
        if (t.name.empty())
            t.name = attr(b, "alt", i);
    };
    if (f.src == FR) {
        bool search = f.tab == 3;
        // A search response can contain grouped seasons or an individual movie.
        // Match the class name without relying on HTML quote style.
        if (search) {
            blocks(html, "search-item", [&](const string &b) {
                auto name = txt(b, "search-title");
                auto addResult = [&](const string &path, int season, string image) {
                    int id = numberAt(path, "/");
                    if (!id || id > 999999999)
                        return;
                    Title t;
                    t.id = id;
                    t.src = FR;
                    t.name = name;
                    t.slug = root + "/index.php?newsid=" + to_string(id);
                    t.tv = season > 0 || path.find("-saison-") != string::npos ||
                           name.find("Saison ") != string::npos;
                    if (season > 0)
                        t.name += "  /  S" + to_string(season);
                    poster(t, b);
                    if (!image.empty())
                        t.poster = absolute(root + "/", image);
                    append(p, move(t));
                };
                auto seasons = attr(b, "data-seasons");
                if (!seasons.empty()) {
                    auto doc = cJSON_Parse(seasons.c_str());
                    J row;
                    cJSON_ArrayForEach(row, doc) addResult(str(row, "l"), num(row, "n"), str(row, "p"));
                    cJSON_Delete(doc);
                } else {
                    auto target = attr(b, "onclick");
                    if (target.find(root) != string::npos)
                        target.erase(0, target.find(root) + root.size());
                    addResult(target, 0, "");
                }
            });
            return p;
        }
        blocks(html, "class=\"short-in", [&](const string &b) {
            Title t;
            t.src = FR;
            t.id = numberAt(b, "newsid=");
            t.slug = root + "/index.php?newsid=" + to_string(t.id);
            t.name = txt(b, "class=\"short-title");
            t.date = txt(b, "class=\"short-year", "</div>");
            t.plot = txt(b, "id=\"desc-", "</span>");
            t.tv = f.tab == 2 || b.find("mli-eps") != string::npos || t.name.find("Saison ") != string::npos;
            poster(t, b);
            append(p, move(t));
        });
    } else if (f.src == DE) {
        blocks(html, "<article class=\"liste", [&](string b) {
            b.resize(min(b.size(), b.find("</article>")));
            Title t;
            t.src = DE;
            auto a = b.find("<a ");
            t.slug = absolute(root + "/", attr(b, "href", a));
            t.name = attr(b, "title", a);
            int s = 0, e = 0;
            size_t cut = 0;
            t.tv = deEpisode(t.name, s, e, cut);
            if (t.tv)
                t.name = plain(t.name.substr(0, cut));
            else
                t.tv = f.tab == 2;
            t.id = stableID(t.tv ? t.name : t.slug);
            auto im = b.find("cover-opacity");
            if (im != string::npos)
                poster(t, b, b.rfind("<img", im));
            append(p, move(t));
        });
    }
    return p;
}
Page episodesFor(const Feed &f, const string &body) {
    if (f.src == SUPERFLIX)
        return superEpisodes(f, body);
    if (f.src <= EN)
        return parse(body, codes[f.src]);
    Page p;
    map<int, map<int, Episode>> all;
    auto add = [&](int s, int e, string label, string plot = "", string url = "") {
        if (s < 0 || s > 2000 || e < 1 || e > 10000 || (!url.empty() && origin(url) != roots[f.src]))
            return;
        all[s][e] = {e, e, label.empty() ? tr("Episodio ") + to_string(e) : label, plot, url};
    };
    if (f.src == FR) {
        int s = max(1, numberAt(f.show.name, "Saison "));
        J d = cJSON_Parse(body.c_str()), v;
        for (auto group : {"vf", "vostfr", "vo"}) {
            cJSON_ArrayForEach(v, prop(d, group)) {
                if (!v->string || !v->child)
                    continue;
                auto j = prop(prop(d, "info"), v->string);
                add(s, atoi(v->string), str(j, "title"), str(j, "synopsis"));
            }
        }
        cJSON_Delete(d);
    } else if (f.src == DE) {
        blocks(body, "class=\"staffelWrapperLoop", [&](const string &b) {
            blocks(b, "<a ", [&](const string &a) {
                if (a.substr(0, a.find('>')).find("getStaffelStream") == string::npos)
                    return;
                auto u = absolute(roots[DE] + "/", attr(a, "href"));
                int s, e;
                size_t cut;
                if (deEpisode(u, s, e, cut))
                    add(s, e, "", "", u);
            });
        });
    }
    for (auto &it : all)
        p.seasons.push_back(it.first);
    if (!all.empty()) {
        p.season = f.season >= 0 ? f.season : all.begin()->first;
        for (auto &v : all[p.season])
            p.episodes.push_back(move(v.second));
    }
    return p;
}
#include "channels.inc"
#include "briptv.inc"
#include "nasa.inc"
Page fetch(Client &cli, const Feed &f, atomic<bool> *stop, int &status) {
    if (f.src == NASA)
        return nasaFetch(cli, f, stop, status);
    if (brazilSource(f.src))
        return fetchBrazil(cli, f, stop, status);
    if (liveSource(f.src))
        return fetchChannels(cli, f, stop, status);
    auto rep = f.src == EN
                   ? englishRequest(cli, f.baseUrl(), f.address(), f.scUrl.empty(),
                                    f.show.id ? ScStep::Episodes : ScStep::Catalog, stop, 3200000)
                   : cli.get(f.address(), stop, f.baseUrl() + "/", 3200000, f.post());
    status = rep.err ? -rep.err : rep.status;
    if (rep.data.empty())
        return {};
    if (f.show.id)
        return episodesFor(f, rep.data);
    auto p = listings(f, rep.data);
    if (f.tab == 0 && f.src > EN) {
        if (!stop || !*stop) {
            auto b = cli.get(f.address(true), stop, f.baseUrl() + "/", 3200000);
            Feed t = f;
            if (!t.tab)
                t.tab = 2;
            auto tv = listings(t, b.data);
            if (f.tab == 0) {
                Page merged;
                for (size_t i = 0; i < max(p.list.size(), tv.list.size()); i++) {
                    if (i < p.list.size())
                        append(merged, move(p.list[i]));
                    if (i < tv.list.size())
                        append(merged, move(tv.list[i]));
                }
                p = move(merged);
            } else
                for (auto &a : tv.list)
                    append(p, move(a));
        }
    }
    return p;
}
string field(const string &x, const char *k) {
    auto d = cJSON_Parse(x.c_str());
    auto s = str(d, k);
    cJSON_Delete(d);
    return s;
}
struct PlaybackAttempts {
    set<string> tried;
    vector<string> sources;
    string current;
    string superFrameUrl;
    bool skippedNotice = false;
    bool reopened = false;
    int switches = 0, resumeMs = 0;
    string sourceName(size_t i) const {
        if (i >= sources.size()) return "";
        // Never display signed paths, credentials or URL parameters.
        const auto &url = sources[i];
        size_t start = url.find("://");
        if (start == string::npos) return "";
        start += 3;
        auto host = url.substr(start, url.find_first_of("/?#", start) - start);
        auto at = host.rfind('@');
        return at == string::npos ? host : host.substr(at + 1);
    }
    bool choose(size_t i, int src, int position) {
        if (i >= sources.size()) return false;
        // Prefer the explicit selection for this session only. Keep the
        // previous stream as the first backup if the new source fails.
        auto selected = sources[i];
        auto prefer = [&](const string &url) {
            auto p = find(sources.begin(), sources.end(), url);
            if (p != sources.end()) rotate(sources.begin(), p, p + 1);
        };
        prefer(current);
        prefer(selected);
        current.clear();
        tried.clear();
        reopened = skippedNotice = false;
        switches = 0;
        resumeMs = liveSource(src) ? 0 : max(0, position);
        return true;
    }
    bool retry(int src, int position, int duration, bool failed) {
        if (switches >= 7 || tried.empty()) return false;
        if (!liveSource(src) && !failed && duration <= position + 5000) return false;
        ++switches;
        if (!liveSource(src) && position > 0) resumeMs = position;
        return true;
    }
};
struct Resolver {
    Client &c;
    atomic<bool> *stop;
    int target;
    const Title &t;
    const Episode &e;
    int season;
    string scUrl;
    Stream stream;
    set<string> seen;
    set<string> *attempted = nullptr;
    PlaybackAttempts *session = nullptr;
    bool nextServer(const string &id) {
        return !ended() && (!attempted || attempted->insert(id).second);
    }
    bool ended() const { return (stop && *stop) || !stream.url.empty(); }
    bool playlist(string u, string ref) {
        if (ended() || origin(u).empty() || !seen.insert(u).second)
            return false;
        auto rep = c.get(u, stop, ref, 1800000);
        if (rep.data.compare(0, 7, "#EXTM3U"))
            return false;
        auto v = variant(rep.url, rep.data, target, codes[t.src]);
        if (v.url.empty()) {
            stream.error = tr("Nessun flusso HLS compatibile");
            return false;
        }
        if (v.url == rep.url && v.manifest.empty())
            v.manifest = move(rep.data);
        v.language = codes[t.src];
        v.referer = ref;
        stream = move(v);
        return true;
    }
    void host(string u, string ref) {
        if (origin(u).empty() || !nextServer(u))
            return;
        auto base = origin(u);
        if (u.find(".m3u8") != string::npos) {
            playlist(u, ref);
            return;
        }
        if (seen.size() >= 10 || !seen.insert(u).second)
            return;
        if (base.find("vidara") != string::npos || base == "https://ano.cx" || base == "https://bufsao.com") {
            auto path = u.substr(0, u.find('?'));
            auto code = path.substr(path.rfind('/') + 1);
            if (!key(code))
                return;
            auto data = c.get(base + "/api/stream", stop, u, 500000,
                              "{\"filecode\":\"" + code + "\",\"device\":\"web\"}", true);
            playlist(field(data.data, "streaming_url"), base + "/");
            return;
        }
        if (base.find("vidzy") == string::npos && base.find("firestream") == string::npos)
            return;
        auto page = c.get(u, stop, ref, 1400000);
        auto &x = page.data;
        for (size_t a = 0; (a = x.find(".m3u8", a)) != string::npos && !ended(); a += 5) {
            auto b = x.rfind("https://", a);
            if (b == string::npos || a - b > 1800)
                continue;
            auto j = x.find_first_of(" \r\n\t'\"<>", b);
            if (j >= a + 5 && j - b < 4096)
                playlist(entity(x.substr(b, j - b)), u);
        }
    }
    void french() {
        auto url = roots[FR] + "/engine/ajax/" + (t.tv ? "sx" : "film_api") + ".php?id=" + to_string(t.id);
        auto r = c.get(url, stop, t.slug);
        J d = cJSON_Parse(r.data.c_str());
        vector<string> choices;
        if (t.tv) {
            for (auto l : {"vf", "vostfr", "vo"}) {
                auto info = prop(prop(d, l), to_string(e.n).c_str());
                for (auto player : {"vidzy", "vidara", "filmoon"})
                    choices.push_back(str(info, player));
            }
        } else {
            for (auto l : {"vff", "vfq", "default", "vostfr"})
                for (auto player : {"vidzy", "vidara", "filmoon"})
                    choices.push_back(str(prop(prop(d, "players"), player), l));
        }
        cJSON_Delete(d);
        hosts(choices, t.slug);
    }
    void hosts(const vector<string> &links, const string &ref) {
        vector<string> local;
        auto &choices = session ? session->sources : local;
        if (choices.empty()) {
            for (const auto &u : links)
                if (!origin(u).empty() && find(choices.begin(), choices.end(), u) == choices.end())
                    choices.push_back(u);
        }
        for (const auto &u : choices) {
            if (ended()) break;
            host(u, ref);
            if (session && !stream.url.empty()) session->current = u;
        }
    }
    void links() {
        string url = t.tv ? e.url : t.slug;
        if (origin(url) != roots[t.src])
            return;
        auto r = c.get(url, stop);
        if (r.status == 403) {
            stream.error = tr("Provider non accessibile (403)");
            return;
        }
        vector<string> links;
        if (t.src == DE) {
            blocks(r.data, "class=\"currentStreamLinks", [&](const string &x) {
                blocks(x.substr(0, x.find("</ul>")), "<a ", [&](const string &a) {
                    for (auto k : {"href", "data-player-url"}) {
                        auto u = attr(a, k);
                        if (u.find("vidara") != string::npos || u.find("firestream") != string::npos)
                            links.push_back(u);
                    }
                });
            });
            stable_sort(links.begin(), links.end(), [](auto &a, auto &b) {
                return (a.find("vidara") != string::npos) > (b.find("vidara") != string::npos);
            });
        }
        for (auto &u : links) u = absolute(url, u);
        hosts(links, url);
    }
    void live() {
        vector<string> local;
        auto &candidates = session ? session->sources : local;
        if (candidates.empty()) {
            if (brazilSource(t.src)) {
                candidates = brazilURLs(c, t, stop);
            } else {
                auto r = c.get(roots[t.src], stop, "", 6500000);
                string unused;
                playlistItems(t.src, r.data, "", 1, t.slug, unused, &candidates);
            }
        }
        c.liveTimeouts();
        auto connect = [&](const string &candidate) {
            if (!playlist(candidate, "")) return false;
            if (session) session->current = candidate;
            return true;
        };
        for (const auto &candidate : candidates) {
            if (ended()) return;
            if (nextServer(candidate) && connect(candidate)) return;
        }
        // A single-URL channel can still recover from a temporary Wi-Fi drop.
        if (!ended() && session && !session->reopened && !session->current.empty()) {
            session->reopened = true;
            logmsg("Live: reopening last playlist");
            connect(session->current);
        }
    }
    template<class Http, class Open> void superflix(Http &http, Open open) {
        if (ended()) return;
        // Keep only the embed list for this title. Signed media URLs are
        // resolved on demand, and an exhausted embed is not fetched again.
        string frame = session ? session->superFrameUrl : "";
        vector<string> local;
        auto &embeds = session ? session->sources : local;
        if (embeds.empty()) {
            frame = e.url;
            if (!t.tv && origin(t.slug) == roots[SUPERFLIX]) {
                auto detail = http.get(t.slug, stop, roots[SUPERFLIX] + "/");
                frame = superMovieFrame(detail.data);
            }
            if (!superFrame(frame, t.tv) || ended()) return;
            auto player = http.get(frame, stop, roots[SUPERFLIX] + "/");
            embeds = superServers(player.data);
            if (session) session->superFrameUrl = frame;
        }
        for (auto &embed : embeds) {
            if (ended()) break;
            if (attempted && attempted->count(embed)) continue;
            auto page = http.get(embed, stop, origin(frame) + "/");
            if (origin(page.url) == origin(embed)) {
                auto urls = superSources(page.data);
                for (size_t index = 0; index < urls.size() && !ended(); ++index) {
                    // Tokens may rotate on every request. Use the stable player and
                    // option index to avoid returning to the same broken stream.
                    if (nextServer(embed + "#" + to_string(index)) && open(urls[index], origin(embed) + "/")) {
                        embedCaptions(stream, page.url, page.data);
                        if (attempted && index + 1 == urls.size()) attempted->insert(embed);
                        if (session) session->current = embed;
                        logmsg("SuperFlix: HLS " + origin(embed) + " option=" + to_string(index + 1));
                        return;
                    }
                }
            }
            if (attempted) attempted->insert(embed);
            logmsg("SuperFlix: " + origin(embed) + " HTTP/curl " + to_string(scCode(page)) + " sem HLS");
        }
        if (session && session->skippedNotice && !ended())
            stream.error = tr("Solo clip breve. Nessun altro server disponibile");
    }
    Stream run() {
        if (t.src <= EN)
            return resolve(c, t.id, e.id, stop, target, codes[t.src], scUrl);
        stream.error = tr("Nessun flusso HLS compatibile");
        if (t.src == SUPERFLIX)
            superflix(c, [&](const string &url, const string &ref) { return playlist(url, ref); });
        else if (t.src == NASA) {
            const string &url = t.tv ? e.url : t.slug;
            if (nasaPageUrl(url, false)) {
                auto document = c.get(url, stop, roots[NASA] + "/");
                string media = part(document.data, "data-video-url=\"", "\"");
                if (origin(media) == "https://nasaplus.akamaized.net" && media.find(".m3u8") != string::npos)
                    playlist(media, url);
                else if (document.data.empty())
                    stream.error = scProblem(scCode(document), "Player non disponibile");
            }
        } else if (liveSource(t.src))
            live();
        else if (session && !session->sources.empty())
            hosts({}, t.src == FR || !t.tv ? t.slug : e.url);
        else if (t.src == FR)
            french();
        else
            links();
        return stream;
    }
};
string encodeTitles(const vector<Title> &items) {
    J doc = cJSON_CreateArray();
    for (const auto &f : items) {
        J v = cJSON_CreateObject();
        cJSON_AddItemToArray(doc, v);
        cJSON_AddNumberToObject(v, "id", f.id);
        auto put = [&](const char *k, const string &s) { cJSON_AddStringToObject(v, k, s.c_str()); };
        put("name", f.name);
        put("slug", f.slug);
        put("plot", f.plot);
        put("poster", f.poster);
        put("hero", f.hero);
        put("date", f.date);
        put("score", f.score);
        cJSON_AddBoolToObject(v, "tv", f.tv);
        cJSON_AddBoolToObject(v, "sub", f.sub);
    }
    auto data = cJSON_PrintUnformatted(doc);
    string out = data ? data : "";
    cJSON_free(data);
    cJSON_Delete(doc);
    return out;
}
Page decodeTitles(const string &raw, int src) {
    Page p;
    J doc = cJSON_Parse(raw.c_str()), v;
    cJSON_ArrayForEach(v, doc) {
        Title t{num(v, "id"),
                str(v, "slug"),
                str(v, "name"),
                str(v, "plot"),
                str(v, "date"),
                str(v, "score"),
                str(v, "poster"),
                str(v, "hero"),
                bool(num(v, "tv")),
                bool(num(v, "sub")),
                src};
        if (valid(t))
            p.list.push_back(move(t));
    }
    cJSON_Delete(doc);
    return p;
}
} // namespace SC
