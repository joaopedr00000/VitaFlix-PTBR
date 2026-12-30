// Browse the public NASA+ grid. Keep stable page links for favourites and
// resolve the published HLS source only when the viewer chooses Play.
bool nasaPageUrl(const string &url, bool tv) {
    const string prefix = roots[NASA] + (tv ? "/series/" : "/video/");
    return url.rfind(prefix, 0) == 0 && url.size() > prefix.size() + 1 && url.back() == '/' &&
           key(url.substr(prefix.size(), url.size() - prefix.size() - 1));
}
Page nasaGrid(const Feed &f, const string &html) {
    Page out;
    Page films, series;
    map<int, vector<Episode>> seasons;
    set<string> visited;
    const bool show = f.show.id != 0;
    for (size_t pos = 0; pos < html.size();) {
        auto a = html.find("<article ", pos);
        if (a == string::npos)
            break;
        size_t end = html.find("</article>", a);
        if (end == string::npos)
            break;
        pos = end + 10;
        if (end - a > 32000)
            continue;
        string card = html.substr(a, end - a);
        const bool tv = card.find("series-grid--link") != string::npos;
        if ((tv && (show || f.tab == 1)) || (!tv && ((!show && f.tab == 2) ||
            card.find("video-grid--link") == string::npos)))
            continue;
        auto link = card.find(tv ? "series-grid--link" : "video-grid--link");
        Title t;
        t.slug = attr(card, "href", link);
        if (!nasaPageUrl(t.slug, tv) || !visited.insert(t.slug).second)
            continue;
        t.name = txt(card, tv ? "series-grid--title" : "video-grid--title");
        if (t.name.empty())
            continue;
        t.id = stableID(t.slug);
        t.tv = tv;
        t.src = NASA;
        if (show) {
            auto marker = html.rfind("<section id=\"season-", a);
            int season = 1;
            if (marker != string::npos)
                season = clamp(atoi(html.c_str() + marker + strlen("<section id=\"season-")), 1, 1000);
            auto &list = seasons[season];
            list.push_back({t.id, int(list.size()) + 1, t.name, "", t.slug});
            continue;
        }
        if (f.tab == 3 && lower(t.name).find(lower(f.q)) == string::npos)
            continue;
        auto poster = trimValue(part(card, "background-image:url(", ")"));
        if (origin(poster) == roots[NASA])
            t.poster = poster.substr(0, poster.find('?')) + "?w=360";
        t.plot = tv ? "NASA+   /   Series" : "NASA+   /   " + txt(card, "font-family-mono");
        append(tv ? series : films, move(t));
    }
    if (show && !seasons.empty()) {
        for (auto &row : seasons)
            out.seasons.push_back(row.first);
        out.season = f.season < 0 ? seasons.begin()->first : f.season;
        out.episodes = move(seasons[out.season]);
    } else {
        for (size_t i = 0; i < max(films.list.size(), series.list.size()); ++i) {
            if (i < films.list.size())
                append(out, move(films.list[i]));
            if (i < series.list.size())
                append(out, move(series.list[i]));
        }
    }
    return out;
}
Page nasaFetch(Client &cli, const Feed &f, atomic<bool> *stop, int &status) {
    status = 200;
    if (f.show.id && !nasaPageUrl(f.show.slug, true)) {
        status = 400;
        return {};
    }
    if (!f.show.id && f.pg > 1)
        return {};
    auto rep = cli.get(f.address(), stop, roots[NASA] + "/", 3200000);
    status = scCode(rep);
    return nasaGrid(f, rep.data);
}
