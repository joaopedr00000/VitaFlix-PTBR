// Only the built-in English pair can switch automatically. A user-entered
// third-party site is isolated. Never forward its paths to a built-in site.
atomic<int> enMirror{0};

int scCode(const Reply &r) {
    return r.err ? -r.err : int(r.status);
}
string scProblem(int code, const char *fallback) {
    const char *key = code == -CURLE_COULDNT_RESOLVE_HOST ? "Host non trovato"
                      : code == -CURLE_OPERATION_TIMEDOUT  ? "Connessione scaduta"
                      : code == -CURLE_PEER_FAILED_VERIFICATION ? "Certificato HTTPS non valido"
                      : code == 403 ? "Accesso rifiutato dal provider"
                                    : fallback;
    return tr(key) + " (" + to_string(code) + ")";
}
bool scTransient(const Reply &r) {
    if (r.err)
        return r.err == CURLE_COULDNT_RESOLVE_HOST || r.err == CURLE_COULDNT_CONNECT ||
               r.err == CURLE_OPERATION_TIMEDOUT || r.err == CURLE_RECV_ERROR ||
               r.err == CURLE_SEND_ERROR || r.err == CURLE_PARTIAL_FILE ||
               r.err == CURLE_GOT_NOTHING || r.err == CURLE_TOO_MANY_REDIRECTS ||
               r.err == CURLE_SSL_CONNECT_ERROR;
    return r.status == 404 || r.status == 408 || r.status == 410 || r.status >= 500 ||
           (r.status >= 200 && r.status < 300 && r.data.empty());
}
string scFrameUrl(const Reply &frame) {
    // Limit src lookup to its iframe tag. Support either quote style.
    size_t pos = 0;
    while ((pos = frame.data.find("<iframe", pos)) != string::npos) {
        size_t end = frame.data.find('>', pos);
        if (end == string::npos)
            break;
        string tag = frame.data.substr(pos, end - pos);
        pos = end + 1;
        size_t src = tag.find("src");
        while (src != string::npos) {
            if (src && isspace((unsigned char)tag[src - 1])) {
                size_t at = tag.find_first_not_of(" \t\r\n", src + 3);
                if (at != string::npos && tag[at] == '=') {
                    at = tag.find_first_not_of(" \t\r\n", at + 1);
                    if (at != string::npos && (tag[at] == '"' || tag[at] == '\'')) {
                        auto url = absolute(frame.url, entity(quoted(tag, at)));
                        if (origin(url).rfind("https://vixcloud.", 0) == 0)
                            return url;
                    }
                }
            }
            src = tag.find("src", src + 3);
        }
    }
    return {};
}
enum class ScStep { Catalog, Episodes, Frame };
template <class Http>
Reply englishRequest(Http &cli, const string &site, const string &url, bool automatic,
                     ScStep step, atomic<bool> *stop, size_t cap) {
    const string primary = string(scAddresses[0]) + "en", second = string(scAddresses[1]) + "en";
    const bool paired = site == primary || site == second;
    const int first = automatic && paired ? enMirror.load() : int(site == second);
    const char *name = step == ScStep::Frame ? "play" : step == ScStep::Episodes ? "episodes" : "catalog";
    if (url.compare(0, site.size(), site) || (url.size() > site.size() && url[site.size()] != '/'))
        return {};
    for (int attempt = 0; attempt < (paired ? 2 : 1); ++attempt) {
        if (stop && *stop)
            return {};
        int index = first ^ attempt;
        string base = paired ? (index ? second : primary) : site;
        auto r = cli.get(base + url.substr(site.size()), stop, base + "/", cap);
        if ((stop && *stop) || r.err == CURLE_ABORTED_BY_CALLBACK)
            return {};
        bool usable = !r.err && r.status >= 200 && r.status < 300 && !r.data.empty();
        if (usable && step == ScStep::Frame)
            usable = !scFrameUrl(r).empty();
        if (usable && step != ScStep::Frame)
            usable = r.data.front() == '{' || r.data.find("data-page=\"") != string::npos;
        if (usable) {
            if (paired && automatic)
                enMirror.store(index);
            if (attempt)
                logmsg(string("SC EN ") + name + " recovered via #" + to_string(index + 1));
            return r;
        }
        logmsg(string("SC EN ") + name + (paired ? " #" + to_string(index + 1) : " custom") +
               " HTTP/curl " + to_string(scCode(r)));
        // A valid but empty search still has data-page. Dead sites sometimes
        // serve an unrelated HTML document with a success status.
        bool malformed = !r.err && r.status >= 200 && r.status < 300;
        if (!paired || attempt || (!malformed && !scTransient(r)))
            return r;
    }
    return {};
}
