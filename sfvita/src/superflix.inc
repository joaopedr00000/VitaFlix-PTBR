// Keep only catalogue permalinks in favourites. Resolve the current player
// and its short-lived HTTPS playlists at play time, without running scripts.
struct SuperPages {
    static constexpr int limit = 20;
    int current, total;
    int first() const { return ((current - 1) / limit) * limit + 1; }
    int last() const { return total ? min(total, first() + limit - 1) : first() + limit - 1; }
    int change(int step, int block) const {
        if (!block) return clamp(current + step, first(), last());
        int page = first() + block * limit;
        return page < 1 || (total && page > total) ? current : page;
    }
    string counter(bool blocks) const {
        if (blocks)
            return to_string(1 + (current - 1) / limit) + (total ? "/" + to_string((total + limit - 1) / limit) : "");
        return to_string(current - first() + 1) + "/" + to_string(last() - first() + 1);
    }
};
// Screen coordinates are shared by drawing and touch hit-testing.
enum class SuperAction { Series, Anime, Drama, PrevPage, NextPage, PrevBlock, NextBlock, None };
struct SuperButton {
    int x, w;
    SuperAction action;
    static constexpr int top = 315, height = 42;
    bool contains(int px, int py) const {
        return x <= px && px < x + w && top <= py && py < top + height;
    }
};
constexpr SuperButton superButtons[] = {
    {34, 110, SuperAction::Series}, {150, 104, SuperAction::Anime}, {260, 108, SuperAction::Drama},
    {390, 56, SuperAction::PrevPage}, {594, 56, SuperAction::NextPage},
    {666, 56, SuperAction::PrevBlock}, {870, 56, SuperAction::NextBlock}
};
SuperAction superHit(int x, int y, bool seriesTab) {
    for (auto button : superButtons)
        if ((seriesTab || button.action > SuperAction::Drama) && button.contains(x, y))
            return button.action;
    return SuperAction::None;
}
Page superCatalog(const string &html) {
    Page p;
    auto stat = part(html, "-stat\">Página ", "</span>");
    p.pages = numberAt(stat, " de ");
    blocks(html, "<a ", [&](const string &card) {
        auto path = attr(card, "href");
        bool tv = path.rfind("/serie/", 0) == 0 || path.rfind("/anime/", 0) == 0 ||
                  path.rfind("/dorama/", 0) == 0;
        if ((!tv && path.rfind("/filme/", 0) != 0) || !key(path.substr(path.find('/', 1)+1))) return;
        Title t;
        t.src = SUPERFLIX;
        t.tv = tv;
        t.name = clean(attr(card, "title"));
        t.slug = roots[SUPERFLIX] + path;
        t.id = stableID(path);
        auto img = card.find("<img");
        if (img < card.find("</a>")) {
            string poster = attr(card, "src", img);
            if (origin(poster) == "https://image.tmdb.org") {
                auto size = poster.find("/w342/");
                if (size != string::npos) poster.replace(size, 6, "/w185/");
                t.poster = move(poster);
            }
        }
        auto year = path.substr(path.size() - 4);
        if (year.find_first_not_of("0123456789") == string::npos) t.date = year;
        append(p, move(t));
    });
    return p;
}
bool superFrame(const string &url, bool tv, int *season = nullptr, int *episode = nullptr) {
    int id = 0, s = 0, e = 0, server = 0, end = 0;
    if (tv && url.rfind("https://fembed1.lol/anime/", 0) == 0) {
        sscanf(url.c_str(), "https://fembed1.lol/anime/%9d/%4d/%5d%n", &id, &s, &e, &end);
        server = 1;
    } else if (tv && url.rfind("https://fembed1.lol/dorama/", 0) == 0) {
        sscanf(url.c_str(), "https://fembed1.lol/dorama/%9d/%4d/%5d%n", &id, &s, &e, &end);
        server = 1;
    } else if (tv)
        sscanf(url.c_str(), "https://fembed1.lol/serie/%9d/%4d/%5d/servidor-%2d%n", &id, &s, &e, &server, &end);
    else
        sscanf(url.c_str(), "https://fembed1.lol/filme/%9d/servidor-%2d%n", &id, &server, &end);
    if (id <= 0 || server < 1 || size_t(end) != url.size() || (tv && (s < 0 || e <= 0))) return false;
    if (season) *season = s;
    if (episode) *episode = e;
    return true;
}
string superMovieFrame(const string &html) {
    for (size_t i = 0; (i = html.find("data-src=", i)) != string::npos;) {
        i += 9;
        auto url = quoted(html, i);
        if (superFrame(url, false)) return url;
        if (i == string::npos) break;
    }
    return {};
}
Page superEpisodes(const Feed &f, const string &body) {
    map<int, map<int, Episode>> all;
    // Long seasons can be present only in the page's episode JSON.
    for (size_t i = 0; (i = body.find("https://fembed1.lol/", i)) != string::npos;) {
        auto end = body.find_first_of("\"' \r\n\t<>", i);
        if (end == string::npos) break;
        auto url = body.substr(i, end - i);
        i = end;
        int s, n;
        if (superFrame(url, true, &s, &n))
            all[s][n] = {stableID(url), n, "Episódio " + to_string(n), "", url};
    }
    Page p;
    for (auto &entry : all) p.seasons.push_back(entry.first);
    if (!all.empty()) {
        p.season = all.count(f.season) ? f.season : all.begin()->first;
        for (auto &entry : all[p.season]) p.episodes.push_back(move(entry.second));
    }
    return p;
}
vector<string> superServers(const string &html) {
    vector<string> urls;
    auto config = cJSON_Parse(part(html, "window.PLAYER_CONFIG=", ";</script>").c_str());
    // Prefer players with native HLS. Ignore ad links and unrelated redirects.
    for (const string prefix : {"https://mgeb.space/embed/", "https://warezcdn.click/",
                                "https://myembed.biz/", "https://vidsrc.ir/embed/"}) {
        J entry;
        cJSON_ArrayForEach(entry, prop(config, "servers")) {
            auto url = str(entry, "url");
            if (url.rfind(prefix, 0) == 0 && url.size() < 512) {
                urls.push_back(url.substr(0, url.find('#')));
                break;
            }
        }
    }
    cJSON_Delete(config);
    return urls;
}
vector<string> superSources(const string &html) {
    vector<string> urls;
    auto add = [&](string u) {
        if (urls.size() < 8 && u.size() <= 4096 && u.find_first_of(" \r\n\t") == string::npos &&
            !canonicalScUrl(origin(u)).empty() && find(urls.begin(), urls.end(), u) == urls.end())
            urls.push_back(move(u));
    };
    auto pos = html.find("var sources");
    if (pos != string::npos) {
        auto raw = part(html, "=", ";", pos);
        auto sources = cJSON_Parse(raw.c_str());
        J row;
        cJSON_ArrayForEach(row, sources)
            if (str(row, "type") == "hls") add(str(row, "file"));
        cJSON_Delete(sources);
    }
    blocks(html, "<source ", [&](const string &tag) {
        auto url = attr(tag, "src");
        if (url.find(".m3u8") != string::npos || lower(attr(tag, "type")).find("mpegurl") != string::npos)
            add(url);
    });
    return urls;
}
