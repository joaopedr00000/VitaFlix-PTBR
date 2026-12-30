// Feed families shared by the Android catalogues. Only HTTPS links are used.
string trimValue(string v) {
    auto a = v.find_first_not_of(" \n\r\t");
    return a == string::npos ? "" : v.substr(a, v.find_last_not_of(" \n\r\t") - a + 1);
}
bool hasAny(const string &x, initializer_list<const char *> matches) {
    for (auto m : matches)
        if (x.find(m) != string::npos)
            return true;
    return false;
}
// Only include US movie and series channels that passed a native A/V sample.
bool usScreenChannel(const string &id) {
    static const char *allowed[] = {
        "24HourFreeMovies.us@SD", "30ATVClassicMovies.us@SD", "EBSCinema.us@SD",
        "FrightFlix.us@SD", "GrjngoWesternMovies.de@SD", "MadeInHollywood.us@SD",
        "Movies.us@KPVMLD", "NOST.us@SD"};
    for (auto value : allowed)
        if (id == value)
            return true;
    return false;
}
// Live favourites store a channel identifier, never the temporary media URL.
Page playlistItems(int src, const string &data, const string &query, int pg, string wanted, string &url,
                   vector<string> *alternatives = nullptr) {
    Page p;
    size_t off = 0;
    string logo, group, title, identity;
    int skip = 80 * (pg - 1);
    set<int> ids;
    const string match = lower(query);
    while (off < data.size()) {
        size_t end = data.find('\n', off);
        string line = trimValue(data.substr(off, end - off));
        off = end == string::npos ? data.size() : end + 1;
        if (line.rfind("#EXTINF:", 0) == 0) {
            auto comma = line.find_last_of(',');
            title = comma == string::npos ? "" : clean(line.substr(comma + 1));
            logo = part(line, "tvg-logo=\"", "\"");
            group = part(line, "group-title=\"", "\"");
            identity = part(line, "tvg-id=\"", "\"");
        } else if (!line.empty() && line[0] != '#' && !title.empty()) {
            auto display = trimValue(title);
            title.clear();
            if (display.empty() || line.rfind("https://", 0) != 0 ||
                hasAny(line, {".mpd", ".mp4", "|", " "}) || line.size() > 4096)
                continue;
            if (src == US_SCREEN && !usScreenChannel(identity))
                continue;
            if (!match.empty() && lower(display + " " + group).find(match) == string::npos)
                continue;
            Title t;
            t.src = src;
            t.name = display;
            t.id = stableID(src == US_SCREEN ? identity : identity + "|" + display + "|" + group);
            t.slug = "channel-" + to_string(t.id);
            if (!wanted.empty()) {
                if (t.slug == wanted) {
                    if (alternatives && alternatives->size() < 4) {
                        if (find(alternatives->begin(), alternatives->end(), line) == alternatives->end())
                            alternatives->push_back(line);
                        continue;
                    }
                    url = line;
                    break;
                }
                continue;
            }
            if (!ids.insert(t.id).second || skip-- > 0)
                continue;
            t.plot = clean(group);
            if (logo.rfind("https://", 0) == 0 && logo.size() < 450 && logo.find('?') == string::npos)
                t.poster = logo;
            append(p, move(t));
            if (p.list.size() >= 80)
                break;
        }
    }
    return p;
}
Page fetchChannels(Client &cli, const Feed &f, atomic<bool> *stop, int &status) {
    auto rep = cli.get(roots[f.src], stop, "", 6500000);
    status = rep.err ? -rep.err : rep.status;
    string unused;
    return playlistItems(f.src, rep.data, f.tab == 3 ? f.q : "", f.pg, "", unused);
}
