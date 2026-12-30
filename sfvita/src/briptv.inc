// Brazilian free-to-air / FAST IPTV. No proxy, DRM, regional spoofing or access tokens.
constexpr size_t brMaxList = 6500000;
const char *const brazilCategoryLabels[] = {"Tutti i canali", "Film",           "Serie TV",
                                            "Sport",          "Notizie",        "Bambini",
                                            "Musica",         "TV generalista", "Intrattenimento"};
const char *const brazilCategoryKeys[] = {"",      "@movies", "@series",  "@sports",       "@news",
                                          "@kids", "@music",  "@general", "@entertainment"};
constexpr int brazilCategoryCount = sizeof(brazilCategoryKeys) / sizeof(brazilCategoryKeys[0]);
string brPath(const string &name) {
#ifdef __vita__
    return "ux0:data/streamflix/" + name;
#else
    return "./" + name;
#endif
}
string brRead(const string &path, size_t limit = brMaxList) {
    FILE *fp = fopen(path.c_str(), "rb");
    if (!fp)
        return {};
    string out;
    if (fseek(fp, 0, SEEK_END) == 0) {
        long n = ftell(fp);
        if (n > 0 && size_t(n) <= limit && fseek(fp, 0, SEEK_SET) == 0) {
            out.resize(n);
            if (fread(out.data(), 1, out.size(), fp) != out.size())
                out.clear();
        }
    }
    fclose(fp);
    return out;
}
bool brWrite(const string &path, const string &data) {
    if (data.empty() || data.size() > brMaxList)
        return false;
    string tmp = path + ".tmp";
    FILE *fp = fopen(tmp.c_str(), "wb");
    if (!fp)
        return false;
    bool ok = fwrite(data.data(), 1, data.size(), fp) == data.size();
    if (fclose(fp))
        ok = false;
    if (ok && rename(tmp.c_str(), path.c_str()) == 0)
        return true;
    remove(tmp.c_str());
    return false;
}
bool brManifest(const string &s) {
    return s.rfind("#EXTM3U", 0) == 0 || s.rfind("\xef\xbb\xbf#EXTM3U", 0) == 0;
}
string brFold(string s) {
    const pair<const char *, const char *> accents[] = {
        {"á", "a"}, {"à", "a"}, {"â", "a"}, {"ã", "a"}, {"ä", "a"}, {"Á", "a"}, {"À", "a"},
        {"Â", "a"}, {"Ã", "a"}, {"é", "e"}, {"ê", "e"}, {"É", "e"}, {"Ê", "e"}, {"í", "i"},
        {"Í", "i"}, {"ó", "o"}, {"ô", "o"}, {"õ", "o"}, {"Ó", "o"}, {"Ô", "o"}, {"Õ", "o"},
        {"ú", "u"}, {"Ú", "u"}, {"ü", "u"}, {"ç", "c"}, {"Ç", "c"}};
    for (const auto &a : accents) {
        size_t i = 0;
        while ((i = s.find(a.first, i)) != string::npos) {
            s.replace(i, strlen(a.first), a.second);
            ++i;
        }
    }
    return lower(s);
}
string brIdentity(string title) {
    title = brFold(title);
    size_t end = title.find_last_not_of(" \r\t");
    if (end != string::npos)
        title.resize(end + 1);
    // Ignore only resolution suffixes, not channel names in parentheses.
    auto open = title.rfind(" (");
    if (open != string::npos && title.back() == ')' &&
        hasAny(title.substr(open), {"360p", "480p", "540p", "576p", "720p", "1080p", "2160p", "hd", "sd"}))
        title.resize(open);
    return trimValue(title);
}
string brCategoryKey(const string &group) {
    string g = brFold(group);
    if (hasAny(g, {"movie", "filme", "cinema"}))
        return "@movies";
    if (hasAny(g, {"series", "serie", "novela", "soap"}))
        return "@series";
    if (hasAny(g, {"sport", "esport", "futebol"}))
        return "@sports";
    if (hasAny(g, {"news", "noticia", "jornal"}))
        return "@news";
    if (hasAny(g, {"kids", "infantil", "crianca", "animation", "desenho"}))
        return "@kids";
    if (hasAny(g, {"music", "musica"}))
        return "@music";
    if (hasAny(g, {"general", "public", "legisl", "aberta", "educa", "regional"}))
        return "@general";
    return "@entertainment";
}
string brCategoryName(const string &group) {
    string key = brCategoryKey(group);
    for (int i = 1; i < brazilCategoryCount; ++i)
        if (key == brazilCategoryKeys[i])
            return tr(brazilCategoryLabels[i]);
    return group;
}
bool brHost(const string &url, const string &domain) {
    if (url.rfind("https://", 0))
        return false;
    auto host = lower(url.substr(8, url.find_first_of("/?#", 8) - 8));
    return host == domain || (host.size() > domain.size() &&
                              host.compare(host.size() - domain.size(), domain.size(), domain) == 0 &&
                              host[host.size() - domain.size() - 1] == '.');
}
bool brOfficial(const string &url) {
    return brHost(url, "ebc.com.br") || brHost(url, "camara.gov.br") || brHost(url, "senado.leg.br") ||
           brHost(url, "tv.cultura.com.br") || brHost(url, "tvcultura.com.br") || brHost(url, "pluto.tv") ||
           brHost(url, "runtime.tv");
}
bool brAtlasEntry(const string &header, const string &url) {
    auto h = brFold(header);
    return hasAny(h, {"tvg-country=\"br\"", "country=\"br\"", "country=\"brazil\"", "country=\"brasil\"",
                      "group-title=\"brazil", "group-title=\"brasil", ".br\"", ".br@"}) ||
           (brOfficial(url) && (brHost(url, "ebc.com.br") || brHost(url, "camara.gov.br") ||
                                brHost(url, "senado.leg.br") || brHost(url, "tvcultura.com.br")));
}
struct BRChannel {
    string name, group, identity, logo, url, canonical;
    int id;
};
vector<BRChannel> brParse(const string &data, int provider, atomic<bool> *stop = nullptr) {
    vector<BRChannel> out;
    if (!brManifest(data))
        return out;
    size_t off = 0;
    string header, title, logo, group, identity;
    while (off < data.size() && out.size() < 8000 && (!stop || !*stop)) {
        auto end = data.find('\n', off);
        string line = trimValue(data.substr(off, end - off));
        off = end == string::npos ? data.size() : end + 1;
        if (line.rfind("#EXTINF:", 0) == 0) {
            header = line;
            // Find the first unquoted comma: channel names may contain commas.
            bool quoted = false;
            size_t sep = string::npos;
            for (size_t i = 0; i < line.size(); ++i) {
                if (line[i] == '"')
                    quoted = !quoted;
                if (line[i] == ',' && !quoted) {
                    sep = i;
                    break;
                }
            }
            title = sep == string::npos ? "" : trimValue(clean(line.substr(sep + 1)));
            logo = part(line, "tvg-logo=\"", "\"");
            group = part(line, "group-title=\"", "\"");
            identity = part(line, "tvg-id=\"", "\"");
        } else if (!line.empty() && line[0] != '#' && !title.empty()) {
            if (line.rfind("https://", 0) == 0 && line.size() <= 4096 &&
                !hasAny(line, {".mpd", ".mp4", "|", " ", "\t"}) && title.size() <= 240 &&
                (provider != BR_ATLAS || brAtlasEntry(header, line))) {
                string canonical = brIdentity(title);
                if (!canonical.empty()) {
                    if (logo.rfind("https://", 0) != 0 || logo.size() > 450 || logo.find('?') != string::npos)
                        logo.clear();
                    if (group.size() > 200)
                        group.resize(200);
                    if (identity.size() > 256)
                        identity.clear();
                    out.push_back({title, group, identity, logo, line, canonical, stableID(canonical)});
                }
            }
            title.clear();
        }
    }
    return out;
}
// Direct public broadcaster URLs, also available offline as catalogue entries.
const string brPublic = "#EXTM3U\n"
                        "#EXTINF:-1 tvg-id=\"TVBrasil.br\" group-title=\"General\",TV "
                        "Brasil\nhttps://tvbrasil-stream.ebc.com.br/index.m3u8\n"
                        "#EXTINF:-1 tvg-id=\"CanalGov.br\" group-title=\"Public\",Canal "
                        "Gov\nhttps://canalgov-stream.ebc.com.br/index.m3u8\n"
                        "#EXTINF:-1 tvg-id=\"TVCamara.br\" group-title=\"Legislative\",TV "
                        "Câmara\nhttps://stream3.camara.gov.br/tv1/manifest.m3u8\n"
                        "#EXTINF:-1 tvg-id=\"TVSenado.br\" group-title=\"Legislative\",TV "
                        "Senado\nhttps://stream3.camara.gov.br/tvsenado/manifest.m3u8\n";
vector<BRChannel> brFeed(Client &cli, int id, atomic<bool> *stop, bool refresh, bool writeCache) {
    if (stop && *stop)
        return {};
    if (id == BR_CUSTOM)
        return brParse(brRead(brPath("iptv.m3u")), id, stop);
    string path = brPath("br-feed-" + to_string(id) + ".m3u");
    string raw;
    struct stat info{};
    bool fresh = stat(path.c_str(), &info) == 0 && time(nullptr) >= info.st_mtime &&
                 time(nullptr) - info.st_mtime < 900;
    if (!refresh && fresh)
        raw = brRead(path);
    if (!brManifest(raw)) {
        auto rep = cli.get(roots[id], stop, "", brMaxList);
        if (brManifest(rep.data) && !brParse(rep.data, id, stop).empty() && (!stop || !*stop)) {
            raw = move(rep.data);
            if (writeCache)
                brWrite(path, raw);
        } else
            raw = brRead(path);
    }
    return brParse(raw, id, stop);
}
vector<BRChannel> brCollect(Client &cli, int id, atomic<bool> *stop, bool refresh, bool writeCache) {
    if (id != BR_ALL) {
        auto out = brFeed(cli, id, stop, refresh, writeCache);

        return out;
    }
    auto out = brParse(brPublic, BR_ALL, stop);
    // Fast and recently tested lists first, then broader catalogue, then FAST.
    for (int source : {BR_CAT, BR_IPTV, BR_PLUTO, BR_RUNTIME, BR_ATLAS}) {
        if (stop && *stop)
            break;
        auto channels = brFeed(cli, source, stop, refresh, writeCache);
        if (out.size() + channels.size() > 16000)
            break;
        out.insert(out.end(), make_move_iterator(channels.begin()), make_move_iterator(channels.end()));
    }
    return out;
}
// XMLTV: read an optional local guide; no network download or DTD expansion.
long long brEpoch(const string &s) {
    if (s.size() < 14)
        return -1;
    for (int i = 0; i < 14; ++i)
        if (!isdigit((unsigned char)s[i]))
            return -1;
    auto n = [&](int i, int len) { return atoi(s.substr(i, len).c_str()); };
    int y = n(0, 4), m = n(4, 2), d = n(6, 2), h = n(8, 2), mi = n(10, 2), sec = n(12, 2);
    if (y < 1970 || y > 2099 || m < 1 || m > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || sec > 60)
        return -1;
    y -= m <= 2;
    int era = y / 400, yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    long long t = (era * 146097LL + doe - 719468) * 86400 + h * 3600 + mi * 60 + sec;
    auto z = s.find_first_not_of(" \t", 14);
    if (z != string::npos && (s[z] == '+' || s[z] == '-')) {
        if (z + 5 > s.size())
            return -1;
        for (size_t i = z + 1; i < z + 5; ++i)
            if (!isdigit((unsigned char)s[i]))
                return -1;
        int zh = n(z + 1, 2), zm = n(z + 3, 2);
        if (zh > 23 || zm > 59)
            return -1;
        t -= (s[z] == '+' ? 1 : -1) * (zh * 3600 + zm * 60);
    }
    return t;
}
map<string, string> brGuide(const string &xml, long long now) {
    map<string, string> programmes;
    if (xml.size() > 13000000 || xml.find("<!ENTITY") != string::npos)
        return programmes;
    size_t i = 0;
    while ((i = xml.find("<programme ", i)) != string::npos && programmes.size() < 8000) {
        auto end = xml.find('>', i);
        if (end == string::npos)
            break;
        auto close = xml.find("</programme>", end);
        if (close == string::npos)
            break;
        auto attr = xml.substr(i, end - i);
        auto id = part(attr, "channel=\"", "\"");
        long long start = brEpoch(part(attr, "start=\"", "\"")), stop = brEpoch(part(attr, "stop=\"", "\""));
        if (!id.empty() && start >= 0 && start <= now && now < stop) {
            auto a = xml.find("<title", end);
            if (a != string::npos && a < close) {
                a = xml.find('>', a);
                auto b = xml.find("</title>", a);
                if (a != string::npos && b != string::npos && b < close && b - a <= 500)
                    programmes.emplace(id, clean(entity(xml.substr(a + 1, b - a - 1))));
            }
        }
        i = close + 12;
    }
    return programmes;
}
Page brPage(int src, const vector<BRChannel> &all, const string &query, int pg,
            const map<string, string> &guide = {}) {
    Page p;
    set<string> seen;
    set<int> ids;
    int skip = 80 * max(0, min(120, pg - 1));
    string q = brFold(query);
    bool category = !q.empty() && q[0] == '@';
    for (const auto &a : all) {
        if (category
                ? brCategoryKey(a.group) != q
                : (!q.empty() &&
                   brFold(a.name + " " + a.group + " " + brCategoryName(a.group)).find(q) == string::npos))
            continue;
        if (!seen.insert(a.canonical).second || !ids.insert(a.id).second)
            continue;
        if (skip > 0) {
            --skip;
            continue;
        }
        Title t;
        t.src = src;
        t.id = a.id;
        t.slug = "channel-" + to_string(a.id);
        t.name = a.name;
        t.poster = a.logo;
        t.plot = a.group.empty() ? tr("TV in diretta") : brCategoryName(a.group);
        auto it = guide.find(a.identity);
        if (it != guide.end() && !it->second.empty())
            t.plot += "  /  " + tr("Programma in onda") + ": " + it->second;
        append(p, move(t));
        if (p.list.size() >= 80)
            break;
    }
    return p;
}
Page fetchBrazil(Client &cli, const Feed &f, atomic<bool> *stop, int &status) {
    auto all = brCollect(cli, f.src, stop, false, true);
    status = all.empty() ? (f.src == BR_CUSTOM ? 200 : 503) : 200;
    auto guide = brGuide(brRead(brPath("epg.xml"), 13000000), time(nullptr));
    return brPage(f.src, all, f.q, f.pg, guide);
}
vector<string> brazilURLs(Client &cli, const Title &t, atomic<bool> *stop) {
    auto all = brCollect(cli, t.src, stop, false, false);
    vector<string> urls;
    set<string> seen;
    for (const auto &a : all)
        if (a.id == t.id && seen.insert(a.url).second) {
            urls.push_back(a.url);
            if (urls.size() >= 4)
                break;
        }
    return urls;
}
