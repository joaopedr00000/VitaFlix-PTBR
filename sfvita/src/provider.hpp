#pragma once
#include "i18n.hpp"
#include "sc_site.hpp"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cctype>
#include <climits>
#include <string>
#include <vector>
#include <deque>
#include <map>
#include <set>
#include <curl/curl.h>
#include "cJSON.h"
using namespace std;
void logmsg(string s);
namespace SC {
inline atomic<bool> experimentalHEVC{false};
constexpr int maxVideoWidth = 960, maxVideoHeight = 544;
bool vitaVideoSize(int w, int h) {
    return w > 0 && h > 0 && w <= maxVideoWidth && h <= maxVideoHeight;
}
bool hardwareVideoSize(int w, int h) {
    return w >= 64 && h >= 64 && w <= 1280 && h <= 720;
}
// Only decoded pictures need to fit in memory. Keep oversized inputs out of
// the display queue and size the software decoder separately from the screen.
pair<int, int> fittedVideoSize(int w, int h) {
    if (w < 2 || h < 2) return {0, 0};
    if (vitaVideoSize(w, h)) return {w & ~1, h & ~1};
    if (int64_t(w) * maxVideoHeight >= int64_t(h) * maxVideoWidth)
        return {maxVideoWidth, max(2, int(int64_t(h) * maxVideoWidth / w) & ~1)};
    return {max(2, int(int64_t(w) * maxVideoHeight / h) & ~1), maxVideoHeight};
}
struct Title {
    int id = 0;
    string slug, name, plot, date, score, poster, hero;
    bool tv = false, sub = false;
    int src = 0;
};
struct Episode {
    int id, n;
    string name, plot, url;
};
struct Page {
    vector<Title> list;
    vector<int> seasons;
    vector<Episode> episodes;
    int season = 0;
    int pages = 0;
};
string part(const string &s, const string &a, const string &b, size_t off = 0) {
    auto i = s.find(a, off);
    if (i == string::npos)
        return "";
    i += a.length();
    auto j = s.find(b, i);
    return j == string::npos ? "" : s.substr(i, j - i);
}
string clean(string s) {
    for (auto &c : s)
        if (c == '\n' || c == '\t' || c == '\r')
            c = ' ';
    for (auto p : {make_pair("&amp;", "&"),
                   {"&gt;", ">"},
                   {"&lt;", "<"},
                   {"&nbsp;", " "},
                   {"&#039;", "'"},
                   {"&#39;", "'"},
                   {"&quot;", "\""},
                   {"&apos;", "'"},
                   {"’", "'"},
                   {"–", "-"},
                   {"“", "\""},
                   {"”", "\""},
                   {"…", "..."},
                   {"  ", " "}}) {
        size_t pos = 0;
        while ((pos = s.find(p.first, pos)) != string::npos) {
            s.replace(pos, strlen(p.first), p.second);
            pos += strlen(p.second);
        }
    }
    return s;
}
bool key(const string &s) {
    return !s.empty() && s.size() <= 185 && s != ".." && s != "." &&
           s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.") ==
               string::npos;
}
using J = cJSON *;
J prop(J o, const char *k) {
    return cJSON_GetObjectItemCaseSensitive(o, k);
}
string str(J o, const char *k) {
    J v = prop(o, k);
    return cJSON_IsString(v) ? v->valuestring : cJSON_IsNumber(v) ? to_string(v->valueint) : "";
}
int num(J o, const char *k) {
    J v = prop(o, k);
    return v ? v->valueint : 0;
}
string translated(J t, const char *field, const string &lang) {
    J v;
    cJSON_ArrayForEach(v,
                       prop(t, "translations")) if (str(v, "locale") == lang && str(v, "key") == field &&
                                                    !str(v, "value").empty()) return clean(str(v, "value"));
    return clean(str(t, field));
}
string entity(const string &s) {
    string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '&') {
            auto e = s.find(';', i);
            if (e - i <= 7) {
                string z = s.substr(i, e - i + 1), q = clean(z);
                if (z != q) {
                    out += q;
                    i = e;
                    continue;
                }
            }
        }
        out += s[i];
    }
    return out;
}
Page parse(const string &html, string lang = "it") {
    Page p;
    string raw = html.size() && html[0] == '{' ? html : entity(part(html, "data-page=\"", "\""));
    J doc = cJSON_Parse(raw.c_str()), r = prop(doc, "props");
    if (!r)
        r = doc;
    string cdn = str(r, "cdn_url");
    J v;
    auto add = [&](J t) {
        Title a;
        a.id = num(t, "id");
        a.slug = translated(t, "slug", lang);
        a.name = translated(t, "name", lang);
        if (!a.id || a.name.empty() || !key(a.slug))
            return;
        a.tv = str(t, "type") == "tv";
        a.sub = num(t, "sub_ita");
        a.plot = translated(t, "plot", lang);
        a.date = translated(t, "release_date", lang);
        if (a.date.empty())
            a.date = str(t, "last_air_date");
        a.date = a.date.substr(0, 4);
        a.score = str(t, "score").substr(0, 3);
        J im;
        cJSON_ArrayForEach(im, prop(t, "images")) {
            auto f = str(im, "filename");
            if (!key(f))
                continue;
            if (str(im, "type") == "poster")
                a.poster = cdn + "/images/" + f;
            if (str(im, "type") == "background")
                a.hero = cdn + "/images/" + f;
        }
        for (auto &other : p.list)
            if (other.id == a.id)
                return;
        p.list.push_back(move(a));
    };
    if (prop(r, "loadedSeason")) {
        J t = prop(r, "title");
        add(t);
        cJSON_ArrayForEach(v, prop(t, "seasons")) p.seasons.push_back(num(v, "number"));
        J s = prop(r, "loadedSeason");
        p.season = num(s, "number");
        cJSON_ArrayForEach(v, prop(s, "episodes")) if (num(v, "id")) p.episodes.push_back(
            {num(v, "id"), num(v, "number"), translated(v, "name", lang), translated(v, "plot", lang)});
        sort(p.seasons.begin(), p.seasons.end());
        sort(p.episodes.begin(), p.episodes.end(), [](auto &a, auto &b) { return a.n < b.n; });
    } else {
        cJSON_ArrayForEach(v, prop(r, "titles")) add(v);
        if (!prop(r, "titles")) {
            J s;
            cJSON_ArrayForEach(s, prop(r, "sliders")) {
                cJSON_ArrayForEach(v, prop(s, "titles")) add(v);
                if (p.list.size() >= 60)
                    break;
            }
        }
    }
    cJSON_Delete(doc);
    return p;
}
struct Reply {
    string data, url;
    size_t cap = 0;
    long status = 0;
    int err = 0;
};
size_t receive(char *data, size_t s, size_t n, void *arg) {
    Reply &r = *(Reply *)arg;
    size_t len = s * n;
    if (len > r.cap - r.data.size())
        return 0;
    r.data.append(data, len);
    return len;
}
size_t header(char *b, size_t s, size_t n, void *arg) {
    if (s * n >= 5 && !memcmp(b, "HTTP/", 5))
        ((Reply *)arg)->data.clear();
    return s * n;
}
int progress(void *x, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    return x && ((atomic<bool> *)x)->load() ? 1 : 0;
}
struct Client {
    curl_slist *headers = nullptr;
    CURL *c = curl_easy_init();
    Client(string lang = "it") {
        if (!c)
            return;
        curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(c, CURLOPT_MAXREDIRS, 5L);
        curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "https");
        curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, "https");
        curl_easy_setopt(c, CURLOPT_USERAGENT, "VitaFlix/0.6.7-PTBR");
        headers = curl_slist_append(nullptr, ("Accept-Language: " + lang + ",en;q=0.5").c_str());
        curl_easy_setopt(c, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 9L);
        curl_easy_setopt(c, CURLOPT_TIMEOUT, 24L);
        curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 800L);
        curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 10L);
        curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, receive);
        curl_easy_setopt(c, CURLOPT_HEADERFUNCTION, header);
        curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, progress);
        curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(c, CURLOPT_TCP_KEEPALIVE, 1L);
        curl_easy_setopt(c, CURLOPT_BUFFERSIZE, 65536L);
#ifdef __vita__
        curl_easy_setopt(c, CURLOPT_CAINFO, "app0:data/ca.pem");
#endif
    }
    void liveTimeouts() {
        if (!c) return;
        curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 4L);
        curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 4L);
        curl_easy_setopt(c, CURLOPT_TIMEOUT, 12L);
    }
    ~Client() {
        if (c)
            curl_easy_cleanup(c);
        curl_slist_free_all(headers);
    }
    Reply get(const string &url, atomic<bool> *stop = nullptr, string ref = "", size_t cap = 2600000,
              const string &body = {}, bool json = false) {
        Reply r;
        r.cap = cap;
        if (!c || url.rfind("https://", 0) != 0)
            return r;
        curl_easy_setopt(c, CURLOPT_URL, url.c_str());
        curl_easy_setopt(c, CURLOPT_REFERER, ref.empty() ? nullptr : ref.c_str());
        curl_easy_setopt(c, CURLOPT_ACCEPT_ENCODING, "gzip");
        curl_easy_setopt(c, CURLOPT_XFERINFODATA, stop);
        curl_easy_setopt(c, CURLOPT_WRITEDATA, &r);
        curl_easy_setopt(c, CURLOPT_HEADERDATA, &r);
        curl_slist *post = nullptr;
        if (!body.empty()) {
            if (json) {
                post = curl_slist_append(nullptr, "Content-Type: application/json");
                curl_easy_setopt(c, CURLOPT_HTTPHEADER, post);
            }
            curl_easy_setopt(c, CURLOPT_POSTFIELDS, body.c_str());
        } else
            curl_easy_setopt(c, CURLOPT_HTTPGET, 1L);
        r.err = curl_easy_perform(c);
        if (post) {
            curl_easy_setopt(c, CURLOPT_HTTPHEADER, headers);
            curl_slist_free_all(post);
        }
        if (!body.empty()) {
            curl_easy_setopt(c, CURLOPT_POSTFIELDS, nullptr);
            curl_easy_setopt(c, CURLOPT_HTTPGET, 1L);
        }
        curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &r.status);
        char *end = nullptr;
        curl_easy_getinfo(c, CURLINFO_EFFECTIVE_URL, &end);
        if (end)
            r.url = end;
        if (r.err || r.status < 200 || r.status >= 300)
            r.data.clear();
        return r;
    }
};
string escape(string s) {
    string out;
    for (unsigned char c : s) {
        if (isalnum(c) || strchr("-_.~", c))
            out += c;
        else {
            char hex[5];
            snprintf(hex, sizeof hex, "%%%02X", c);
            out += hex;
        }
    }
    return out;
}
string catalog(int tab, int page = 1, string search = "", string lang = "it", const string &scUrl = {}) {
    const string site = scSite(lang, scUrl);
    if (tab == 0)
        return site;
    if (tab == 3)
        return site + "/search?q=" + escape(search) + "&page=" + to_string(page) + "&lang=" + lang;
    return site + "/archive?type=" + string(tab == 1 ? "movie" : "tv") +
           (page > 1 ? "&page=" + to_string(page) : "");
}
string details(Title t, int season = -1, string lang = "it", const string &scUrl = {}) {
    const string site = scSite(lang, scUrl);
    return site + "/titles/" + to_string(t.id) + "-" + t.slug +
           (season < 0 ? "" : "/season-" + to_string(season));
}
string origin(const string &u) {
    return u.rfind("https://", 0) == 0 ? u.substr(0, u.find('/', 8)) : "";
}
string absolute(string base, string path) {
    if (path.empty())
        return "";
    if (path.find("http://") == 0)
        return "https://" + path.substr(7);
    if (path.find("https://") == 0)
        return path;
    if (path.find("//") == 0)
        return "https:" + path;
    if (path[0] == '/')
        return origin(base) + path;
    base = base.substr(0, base.find('?'));
    return base.substr(0, base.rfind('/') + 1) + path;
}
string quoted(const string &x, size_t &pos) {
    if (pos >= x.size())
        return "";
    pos = x.find_first_of("'\"", pos);
    if (pos == string::npos)
        return "";
    char c = x[pos++];
    size_t end = x.find(c, pos);
    if (end == string::npos) {
        pos = end;
        return "";
    }
    string s = x.substr(pos, end - pos);
    pos = end + 1;
    for (size_t i = 0; (i = s.find("\\/", i)) != string::npos;)
        s.erase(i, 1);
    return s;
}
#include "sc_request.inc"
struct CaptionTrack {
    string url, language, label;
    string key() const { return language.empty() ? label : language; }
};
bool captionUrl(const string &u) {
    return u.size() <= 4096 && u.find_first_of(" \r\n\t") == string::npos &&
           !canonicalScUrl(origin(u)).empty();
}
struct Stream {
    string url, referer, error, manifest, language = "it";
    vector<CaptionTrack> captions;
    void addCaption(string base, string path, string code, string label) {
        if (captions.size() >= 16 || path.empty() || path.size() > 4096 ||
            (path.find("://") != string::npos && path.rfind("https://", 0) != 0)) return;
        auto u = absolute(base, path);
        if (!captionUrl(u)) return;
        for (auto &track : captions) if (track.url == u) return;
        for (char &c : code) c = tolower((unsigned char)c);
        code = code.substr(0, 20);
        if (label.empty()) label = code.empty() ? to_string(captions.size() + 1) : code;
        captions.push_back({move(u), code, clean(label.substr(0, 80))});
    }
};
bool audioMatch(string l, const string &code) {
    for (auto &c : l)
        c = tolower((unsigned char)c);
    return l == code || l.rfind(code + "-", 0) == 0 || (code == "it" && l == "ita") ||
           (code == "en" && l == "eng") || (code == "fr" && (l == "fre" || l == "fra")) ||
           (code == "es" && (l == "esp" || l == "spa")) || (code == "de" && (l == "ger" || l == "deu")) ||
           (code == "pl" && l == "pol") || (code == "pt" && l == "por");
}
Stream variant(string base, const string &data, int target, string preferred = "it") {
    Stream st;
    if (data.rfind("#EXTM3U", 0))
        return st;
    if (data.find("#EXTINF:") != string::npos) {
        st.url = base;
        return st;
    }
    string chosen, line, group;
    int best = INT_MAX;
    for (size_t i = 0; (i = data.find("#EXT-X-STREAM-INF:", i)) != string::npos;) {
        auto end = data.find('\n', i);
        if (end == string::npos)
            break;
        string v = data.substr(i, end - i);
        i = end + 1;
        int w = 0, h = 0;
        auto off = v.find("RESOLUTION=");
        if (off != string::npos &&
            (sscanf(v.c_str() + off, "RESOLUTION=%9dx%9d", &w, &h) != 2 || w < 2 || h < 2))
            continue;
        string codec = part(v, "CODECS=\"", "\"");
        for (auto &ch : codec)
            ch = tolower((unsigned char)ch);
        bool hevc = codec.find("hvc1") != string::npos || codec.find("hev1") != string::npos;
        if ((hevc && !experimentalHEVC) ||
            codec.find("av01") != string::npos || codec.find("vp09") != string::npos ||
            codec.find("vp9") != string::npos || codec.find("dvhe") != string::npos)
            continue;
        auto lf = data.find_first_of("\r\n", i);
        auto link = data.substr(i, lf - i);
        if (link.empty() || link[0] == '#')
            continue;
        // Prefer native pictures, then AVC hardware, then the least expensive
        // software rendition. An HD-only master remains playable.
        int tier = !w ? 2 : vitaVideoSize(w,h) ? 0 : hardwareVideoSize(w,h) ? 1 : 3;
        int dist = tier == 0 ? abs(h - target) : max(w, h);
        int cost = (hevc ? 10000000 : 0) + tier * 2000000 + min(dist, 99999) * 16 +
                   (codec.find("avc1") == string::npos ? 4 : 0);
        auto rate = v.find("FRAME-RATE=");
        if (rate != string::npos && atof(v.c_str() + rate + 11) > 31)
            cost += 2;
        if (cost < best) {
            best = cost;
            line = v;
            chosen = absolute(base, link);
            group = part(v, "AUDIO=\"", "\"");
        }
    }
    st.url = chosen;
    auto subGroup = part(line, "SUBTITLES=\"", "\"");
    if (!chosen.empty() && !subGroup.empty()) {
        for (size_t i = 0; (i = data.find("#EXT-X-MEDIA:", i)) != string::npos;) {
            size_t j = data.find_first_of("\r\n", i);
            auto entry = data.substr(i, j - i);
            i = j;
            if (entry.find("TYPE=SUBTITLES") != string::npos &&
                part(entry, "GROUP-ID=\"", "\"") == subGroup)
                st.addCaption(base, part(entry, "URI=\"", "\""), part(entry, "LANGUAGE=\"", "\""),
                              part(entry, "NAME=\"", "\""));
        }
    }
    if (!group.empty() && !chosen.empty()) {
        string audio;
        int priority = 0;
        for (size_t i = 0; (i = data.find("#EXT-X-MEDIA:", i)) != string::npos;) {
            size_t j = data.find_first_of("\r\n", i);
            auto v = data.substr(i, j - i);
            i = j;
            if (v.find("TYPE=AUDIO") == string::npos || part(v, "GROUP-ID=\"", "\"") != group)
                continue;
            auto lang = part(v, "LANGUAGE=\"", "\"");
            int score = audioMatch(lang, preferred) ? 3 : v.find("DEFAULT=YES") != string::npos ? 2 : 1;
            string u = part(v, "URI=\"", "\"");
            if (score > priority && !u.empty()) {
                v.replace(v.find("URI=\"") + 5, u.size(), absolute(base, u));
                priority = score;
                audio = v;
            }
        }
        if (!audio.empty()) {
            st.url = base;
            st.manifest = "#EXTM3U\n" + audio + "\n" + line + "\n" + chosen + "\n";
        }
    }
    return st;
}
Stream vix(Client &cli, const string &src, const string &ref, atomic<bool> *cancel, int target, string lang) {
    Stream st;
    st.error = tr("Player non disponibile");
    if (origin(src).rfind("https://vixcloud.", 0) != 0)
        return st;
    auto doc = cli.get(src, cancel, ref);
    if (doc.data.empty()) {
        st.error = scProblem(scCode(doc), "Player non disponibile");
        return st;
    }
    string cfg = part(doc.data, "window.masterPlaylist", "};");
    if (cfg.empty())
        return st;
    auto off = cfg.find("url:");
    string master = quoted(cfg, off);
    if (origin(master) != origin(doc.url) || master.empty())
        return st;
    auto args = part(cfg, "{", "}", cfg.find("params:"));
    size_t i = 0;
    while (i < args.size()) {
        auto k = quoted(args, i);
        if (!key(k))
            break;
        auto v = quoted(args, i);
        if (i == string::npos)
            return st;
        master += (master.find('?') == string::npos ? "?" : "&") + escape(k) + "=" + escape(v);
    }
    auto m = cli.get(master, cancel, doc.url);
    if (m.data.empty()) {
        st.error = scProblem(scCode(m), "Playlist non disponibile");
        return st;
    }
    st = variant(m.url, m.data, target, lang);
    st.language = lang;
    st.referer = doc.url;
    st.error = st.url.empty() ? tr("Playlist non disponibile") : "";
    return st;
}
string playbackAddress(const string &site, int id, int ep, const string &lang) {
    return site + "/iframe/" + to_string(id) + "?" +
           (ep ? "episode_id=" + to_string(ep) + "&next_episode=1&" : "") + "language=" + lang;
}
Stream resolve(Client &cli, int id, int ep, atomic<bool> *cancel, int target = 480, string lang = "it",
               const string &scUrl = {}) {
    const string site = scSite(lang, scUrl);
    Stream st;
    st.error = tr("Player non disponibile");
    string path = playbackAddress(site, id, ep, lang);
    auto frame = lang == "en"
                     ? englishRequest(cli, site, path, scUrl.empty(), ScStep::Frame, cancel, 2600000)
                     : cli.get(path, cancel, site + "/");
    if (frame.data.empty()) {
        st.error = scProblem(scCode(frame), "Provider non raggiungibile");
        return st;
    }
    auto src = scFrameUrl(frame);
    if (src.empty() || (cancel && *cancel))
        return st;
    return vix(cli, src, frame.url, cancel, target, lang);
}
} // namespace SC
