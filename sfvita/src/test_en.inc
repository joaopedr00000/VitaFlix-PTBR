// Deterministic transport tests. The production request loop is run unmodified.
struct MockEn {
    vector<Reply> script;
    vector<string> urls;
    bool abort = false;
    Reply get(const string &url, atomic<bool> *stop, const string &ref, size_t) {
        assert(ref == origin(url) + "/en/");
        assert(urls.size() < script.size());
        if (abort && stop)
            *stop = true;
        Reply r = script[urls.size()];
        r.url = url;
        urls.push_back(url);
        return r;
    }
};
void englishTests() {
    const string primary = string(scAddresses[0]) + "en", alt = string(scAddresses[1]) + "en";
    assert(scSite("en") == primary && canonicalScUrl(alt + "/", "en") == scAddresses[1]);
    assert(canonicalScUrl("https://example.org/it", "en").empty());
    assert(canonicalScUrl("https://example.org/en", "it").empty());
    Feed other{EN, 3};
    other.scUrl = scAddresses[1];
    other.q = "A B";
    assert(other.address() == alt + "/search?q=A%20B&page=1&lang=en");
    other.show.id = 42;
    other.show.slug = "show";
    other.season = 2;
    assert(other.address() == alt + "/titles/42-show/season-2");
    const string episode = "/iframe/42?episode_id=7&next_episode=1&language=en";
    assert(playbackAddress(primary, 42, 7, "en") == primary + episode);
    Reply good{"<iframe data-src='skip' src = 'https://vixcloud.invalid/e?a=1&amp;b=2'></iframe>", "", 0, 200};
    Reply page{"<div data-page=\"{&quot;titles&quot;:[]}\"></div>", "", 0, 200};
    assert(scFrameUrl(good) == "https://vixcloud.invalid/e?a=1&b=2");
    assert(scFrameUrl({"<iframe></iframe><img src=\"https://vixcloud.invalid/x\">"}).empty());
    for (int code : {-6, -7, -28, -35, -47, -52, -56, 404, 410, 502, 503, 504, 200}) {
        enMirror = 0;
        Reply unavailable{"", "", 0, max(0, code), max(0, -code)};
        if (code == 200)
            unavailable.data = "<html>Maintenance</html>";
        MockEn test{{unavailable, good, page}};
        auto r = englishRequest(test, primary, primary + episode, true, ScStep::Frame, nullptr, 1000);
        assert(scFrameUrl(r) == scFrameUrl(good) && test.urls.size() == 2);
        assert(test.urls[0] == primary + episode && test.urls[1] == alt + episode);
        assert(enMirror.load() == 1);
        auto p = englishRequest(test, primary, primary + "/titles/42-show", true, ScStep::Episodes, nullptr, 1000);
        assert(test.urls.back() == alt + "/titles/42-show" && p.status == 200);
    }
    enMirror = 0;
    for (int code : {-60, 401, 403, 429, 451}) {
        MockEn test{{Reply{"", "", 0, max(0, code), max(0, -code)}}};
        auto r = englishRequest(test, primary, primary + episode, true, ScStep::Frame, nullptr, 1000);
        assert(scCode(r) == code && test.urls.size() == 1);
    }
    atomic<bool> stopped{false};
    Reply off{"", "", 0, 0, 6};
    MockEn custom{{off}};
    string local = "https://example.org/en";
    englishRequest(custom, local, local + episode, false, ScStep::Frame, nullptr, 1000);
    assert(custom.urls.size() == 1);
    MockEn cancel{{off}, {}, true};
    englishRequest(cancel, primary, primary, true, ScStep::Catalog, &stopped, 1000);
    englishRequest(cancel, primary, primary, true, ScStep::Catalog, &stopped, 1000);
    assert(cancel.urls.size() == 1);
    MockEn both{{off, off}};
    auto r = englishRequest(both, alt, alt, false, ScStep::Catalog, nullptr, 1000);
    assert(both.urls.size() == 2 && both.urls[1] == primary && r.err == 6);
    MockEn empty{{page}};
    englishRequest(empty, primary, primary + "/search?q=zero", true, ScStep::Catalog, nullptr, 1000);
    assert(empty.urls.size() == 1 && enMirror.load() == 0);
    puts("OK English catalog, episode and film routes, retry limits, cancellation and address isolation");
    assert(languageOf(NASA) == EN && languageOf(US_SCREEN) == EN && !liveSource(NASA) && liveSource(US_SCREEN));
    assert(!brazilSource(US_SCREEN) && !brazilSource(NASA) && brazilSource(BR_CUSTOM));
    assert(nasaPageUrl("https://plus.nasa.gov/video/one/", false));
    assert(!nasaPageUrl("https://plus.nasa.gov.evil.test/video/one/", false));
    assert(!nasaPageUrl("https://plus.nasa.gov/video/../", false));
    Feed show{NASA};
    show.show.id = 9;
    string card = "<article id=\"1\"><a class=\"video-grid--link\" href=\"https://plus.nasa.gov/video/test/\">"
                  "<h4 class=\"video-grid--title\">Test</h4></a></article>";
    string grid = "<section id=\"season-2-series\">" + card + card;
    auto series = nasaGrid(show, grid);
    assert(series.season == 2 && series.episodes.size() == 1 && series.episodes.front().name == "Test");
    assert(nasaGrid(Feed{NASA, 2}, card).list.empty());
    assert(nasaGrid(Feed{NASA, 1}, card).list.size() == 1);
    assert(!usScreenChannel("missing") && usScreenChannel("24HourFreeMovies.us@SD"));
    puts("OK US channel selection and NASA+ grid, season labels and episode deduplication");
}
