void ptTests() {
    auto subtitled = variant("https://video.example.org/v/master.m3u8",
        "#EXTM3U\n#EXT-X-MEDIA:TYPE=SUBTITLES,GROUP-ID=\"cc\",LANGUAGE=\"en\",NAME=\"English\",URI=\"en/index.m3u8\"\n"
        "#EXT-X-MEDIA:TYPE=SUBTITLES,GROUP-ID=\"other\",LANGUAGE=\"fr\",URI=\"fr/index.m3u8\"\n"
        "#EXT-X-STREAM-INF:RESOLUTION=960x540,SUBTITLES=\"cc\"\nvideo.m3u8\n", 544);
    assert(subtitled.captions.size() == 1 && subtitled.captions[0].url == "https://video.example.org/v/en/index.m3u8");
    embedCaptions(subtitled, "https://video.example.org/v/embed",
        R"(<track kind="subtitles" srclang="pt-BR" label="Português" src="/br.vtt">)"
        R"(<track kind="metadata" src="/thumbs.vtt"><track kind="captions" src="file:///bad.srt">)"
        R"(var tracks = [{"file":"es.srt","kind":"captions","lang":"es"},{"file":"/br.vtt","kind":"subtitles"}];)");
    Captions cc;
    cc.configure(subtitled, 0);
    assert(cc.tracks.size() == 3 && cc.tracks[0].language == "pt-br" && cc.tracks[2].language == "es");
    cc.preference = "es";
    assert(cc.preferred() == 2);
    auto srt = parseCaptions("1\r\n00:00:01,250 --> 00:00:03,500\r\n<i>Olá</i>\r\nmundo!\r\n\r\n"
                             "2\n00:00:05,000 --> 00:00:06,100\nFim");
    assert(srt.size() == 2 && captionAt(srt, 1249).empty() && captionAt(srt, 1250) == "Olá mundo!");
    assert(captionAt(srt, 3500).empty() && captionAt(srt, 5000) == "Fim" && captionAt(srt, 1600) == "Olá mundo!");
    auto vtt = parseCaptions("WEBVTT\nX-TIMESTAMP-MAP=LOCAL:00:00:00.000,MPEGTS:990000\n\n"
                             "00:00.500 --> 00:03.000 align:start\nTeste &amp; vídeo\n", 1000, 10000, 5000);
    assert(vtt.size() == 1 && captionAt(vtt, 10499).empty() && captionAt(vtt, 10500) == "Teste & vídeo");
    auto seg = captionSegments("#EXTM3U\n#EXTINF:5.200,\na.vtt\n#EXTINF:3,\nb.vtt\n",
                               "https://video.example.org/v/index.m3u8", 0);
    assert(seg.size() == 2 && seg[1].start == 5200 && seg[1].url == "https://video.example.org/v/b.vtt");
    assert(captionAt(parseCaptions("WEBVTT\n\n00:00.000 --> 00:01.000\nFim", 0, 5200, 3000), 5500) == "Fim");
    assert(parseCaptions("not a subtitle\n50:99.001 --> 50:59.001\ninvalid").empty());
    puts("OK HLS WebVTT, SRT, HTML and JSON tracks, Portuguese priority, timing, seek and timestamp map");
    StereoGain boost;
    int16_t pcm[] = {0, 0, 8192, -8192, 16383, -16383, 123};
    boost.apply(pcm, 3);
    assert(pcm[0] == 0 && pcm[1] == 0 && pcm[2] == 16384 && pcm[3] == -16384 &&
           pcm[4] == 32766 && pcm[5] == -32766 && pcm[6] == 123);
    int16_t loud[] = {-32768, 32767, 8000, -8000};
    boost.apply(loud, 2);
    assert(loud[0] == -32768 && loud[1] == 32767 && loud[2] == 8000 && loud[3] == -8000);
    vector<int16_t> quiet(4800 * 2, 1000);
    boost.apply(quiet.data(), 4800);
    assert(quiet[0] == quiet[1] && quiet[0] < 1100 && quiet.back() == 2000);
    for (int v = 1; v <= 32767; ++v) {
        StereoGain fresh;
        int16_t pair[] = {int16_t(v), int16_t(-v)};
        fresh.apply(pair, 1);
        assert(pair[0] >= v && pair[1] == -pair[0]);
    }
    puts("OK fixed stereo 2x gain, signed peaks, limiter release and silence");
    assert(!liveSource(SUPERFLIX) && !brazilSource(SUPERFLIX) && languageOf(SUPERFLIX) == BR_ALL);
    for (int tv = BR_ALL; tv <= BR_CUSTOM; ++tv) {
        assert(tabProvider(tv, 0, SUPERFLIX) == tv);
        for (int section : {1, 2}) assert(tabProvider(tv, section, tv) == SUPERFLIX);
        for (int section : {3, 4}) {
            assert(tabProvider(tv, section, tv) == tv);
            assert(tabProvider(tv, section, SUPERFLIX) == SUPERFLIX);
        }
    }
    for (int section = 0; section < 5; ++section)
        assert(tabProvider(NASA, section, NASA) == NASA);
    puts("OK Brazilian TV, movies and series tabs, search and favourite routing");
    Feed f{SUPERFLIX, 3};
    SuperPages pages{20, 923};
    assert(pages.change(1, 0) == 20 && pages.change(0, 1) == 21);
    pages.current = 921;
    assert(pages.last() == 923 && pages.change(0, 1) == 921 && pages.change(0, -1) == 901);
    assert(pages.counter(true) == "47/47" && pages.counter(false) == "1/3");
    for (auto button : superButtons) {
        assert(superHit(button.x + button.w / 2, 335, true) == button.action);
        assert(superHit(button.x, 314, true) == SuperAction::None);
        assert(superHit(button.x + button.w, 335, true) == SuperAction::None);
        if (button.action <= SuperAction::Drama)
            assert(superHit(button.x, 335, false) == SuperAction::None);
    }
    Feed group{SUPERFLIX, 2, 103, -1, "@doramas"};
    assert(group.address() == roots[SUPERFLIX] + "/doramas?page=103");
    group.q = "@animes";
    assert(group.address() == roots[SUPERFLIX] + "/animes?page=103");
    auto extra = listings(group,
        "<span class=\"sf-animes-stat\">Página 103 de 144</span>"
        "<a href=\"/anime/teste-2025\" title=\"Teste\"></a><a href=\"/dorama/outro-2026\" title=\"Outro\"></a>");
    assert(extra.pages == 144 && extra.list.size() == 2 && extra.list[0].tv && extra.list[1].tv);
    assert(episodesFor(group, R"({"url":"https://fembed1.lol/anime/42/2/5"})").episodes.size() == 1);
    assert(episodesFor(group, R"({"url":"https://fembed1.lol/dorama/42/2/5"})").episodes.size() == 1);
    f.q = "A B";
    assert(f.address() == roots[SUPERFLIX] + "/pesquisar?q=A%20B&page=1");
    auto catalog = listings(f,
        "<a href=\"/filme/teste-2026\" title=\"Um &amp; Dois\"><img\n src=\"https://image.tmdb.org/t/p/w342/p.jpg\"></a>"
        "<a href=\"/serie/teste-2026\" title=\"Teste\"></a><a href=\"/serie/../a\" title=\"Invalid\"></a>");
    assert(catalog.list.size() == 2 && catalog.list[0].name == "Um & Dois" && catalog.list[1].tv);
    assert(catalog.list[0].poster == "https://image.tmdb.org/t/p/w185/p.jpg");
    assert(superMovieFrame("<button data-src=\"https://fembed1.lol/filme/42/servidor-1\">") ==
           "https://fembed1.lol/filme/42/servidor-1");
    f.season = 2;
    auto series = episodesFor(f, R"(<button data-url="https://fembed1.lol/serie/42/1/1/servidor-1">
        <button data-url="https://fembed1.lol/serie/42/2/3/servidor-1">
        <button data-url="https://fembed1.lol/serie/42/2/3/servidor-1">
        <button data-url="https://fembed1.lol/serie/42/2/8/servidor-1?redirect">)");
    assert(series.seasons.size() == 2 && series.episodes.size() == 1 && series.episodes.front().n == 3);
    auto servers = superServers(R"(<script>window.PLAYER_CONFIG={"servers":[{"url":"https://warezcdn.click/filme/42#test"},
        {"url":"https://mgeb.space/embed/42"},{"url":"https://mgeb.space.invalid/embed/42"}]};</script>)");
    assert(servers.size() == 2 && servers.front() == "https://mgeb.space/embed/42");
    auto sources = superSources(R"(var sources = [{"file":"https://example.org/master.txt","type":"hls"},
        {"file":"https://example.org/ad","type":"iframe"},{"file":"http://bad.example/a","type":"hls"}];)");
    assert(sources.size() == 1 && sources.front() == "https://example.org/master.txt");
    PlaybackAttempts attempts;
    assert(superNotice(10000000) && superNotice(29960000) && superNotice(30000000) && superNotice(30999000));
    assert(!superNotice(AV_NOPTS_VALUE) && !superNotice(0) && !superNotice(20000000) &&
           !superNotice(31000000) && !superNotice(5400000000LL));
    Client client;
    Episode e{};
    Resolver r{client, &cancelled, 544, catalog.list.front(), e, 0, ""};
    r.attempted = &attempts.tried;
    r.session = &attempts;
    assert(r.nextServer("first") && !r.nextServer("first") && r.nextServer("second"));
    struct FakeSite {
        int requests = 0;
        Reply get(const string &url, atomic<bool> *, const string &) {
            ++requests;
            Reply out;
            out.url = url;
            out.status = 200;
            if (origin(url) == roots[SUPERFLIX])
                out.data = R"(<button data-src="https://fembed1.lol/filme/42/servidor-1">)";
            else if (origin(url) == "https://fembed1.lol")
                out.data = R"(window.PLAYER_CONFIG={"servers":[{"url":"https://mgeb.space/embed/42"},{"url":"https://myembed.biz/filme/42"}]};</script>)";
            else if (origin(url) == "https://mgeb.space")
                out.data = R"(var sources = [{"type":"hls","file":"https://example.org/bad.m3u8"},{"type":"hls","file":"https://example.org/first.m3u8"}];)";
            else
                out.data = R"(<source src="https://example.org/backup.m3u8">)";
            return out;
        }
    } site;
    vector<string> opened;
    auto open = [&](const string &url, const string &) {
        opened.push_back(url);
        return url.find("bad") == string::npos;
    };
    r.superflix(site, open);
    assert(site.requests == 3 && opened.size() == 2 && opened.back() == "https://example.org/first.m3u8");
    attempts.skippedNotice = true;
    assert(attempts.retry(SUPERFLIX, 0, 0, true) && !attempts.resumeMs);
    r.superflix(site, open);
    assert(site.requests == 4 && opened.size() == 3 && opened.back() == "https://example.org/backup.m3u8");
    r.superflix(site, open);
    assert(site.requests == 4 && opened.size() == 3 &&
           r.stream.error == tr("Solo clip breve. Nessun altro server disponibile"));
    puts("OK short clip fallback, no duplicate embed requests, clear exhaustion message");
    assert(!attempts.retry(SUPERFLIX, 59900, 60000, false));
    assert(attempts.retry(SUPERFLIX, 25000, 60000, false) && attempts.resumeMs == 25000);
    assert(attempts.retry(SUPERFLIX, 0, 0, true) && attempts.resumeMs == 25000);
    assert(attempts.current == attempts.sources[1] && !attempts.choose(3, SUPERFLIX, 0));
    assert(attempts.choose(0, SUPERFLIX, 42000) && attempts.resumeMs == 42000 && attempts.tried.empty());
    assert(!attempts.skippedNotice && !attempts.switches && attempts.current.empty());
    r.superflix(site, open);
    assert(opened.back() == "https://example.org/first.m3u8" && site.requests == 5);
    assert(attempts.choose(1, SUPERFLIX, 3000) && attempts.sourceName(0) == "myembed.biz");
    r.superflix(site, open);
    assert(opened.back() == "https://example.org/backup.m3u8" && site.requests == 6);
    attempts.sources = {"https://user:password@tv.example.org?token=abc", "https://example.net/channel"};
    assert(attempts.sourceName(0) == "tv.example.org");
    assert(attempts.choose(1, BR_ALL, 15000) && !attempts.resumeMs && attempts.sourceName(0) == "example.net");
    puts("OK manual source priority, hidden credentials, VOD resume and live reset");
    attempts = {};
    attempts.tried.insert("live");
    assert(attempts.retry(BR_ALL, 25000, 0, false) && !attempts.resumeMs);
    attempts.switches = 7;
    assert(!attempts.retry(BR_ALL, 0, 0, true));
    puts("OK SuperFlix catalogue, seasons, server selection, fallback and resume");

    for (int w : {1280, 1920, 2560, 3840}) {
        int h = w * 9 / 16;
        auto st = variant("https://example.org/m", "#EXTM3U\n#EXT-X-STREAM-INF:RESOLUTION=" +
                          to_string(w) + "x" + to_string(h) + "\nonly.m3u8\n", 544);
        assert(st.url == "https://example.org/only.m3u8");
        auto size = fittedVideoSize(w, h);
        assert(size == make_pair(960,540));
        VideoScaler scaler;
        vector<uint8_t> src(w*h*3/2 + 64, 126), dst(960*540*3/2 + 64, 0xa5);
        const uint8_t *in[4] = {src.data(), src.data()+w*h, src.data()+w*h*5/4};
        uint8_t *out[4] = {dst.data(), dst.data()+960*540, dst.data()+960*540*5/4};
        int stride[4] = {w,w/2,w/2}, pitch[4] = {960,480,480};
        assert(scaler.scale(in,stride,w,h,AV_PIX_FMT_YUV420P,out,pitch,960,540));
        auto checkOutput = [&]() {
            assert(all_of(dst.begin(), dst.end()-64, [](uint8_t v) { return v == 126; }));
            assert(all_of(dst.end()-64, dst.end(), [](uint8_t v) { return v == 0xa5; }));
        };
        checkOutput();
        fill(dst.begin(), dst.end(), 0xa5);
        in[2] = nullptr; out[2] = nullptr;
        stride[1] = w; pitch[1] = 960;
        assert(scaler.scale(in,stride,w,h,AV_PIX_FMT_NV12,out,pitch,960,540));
        checkOutput();
    }
    assert(fittedVideoSize(1080,1920) == make_pair(306,544));
    assert(!sourceVideoSize(0,0) && !sourceVideoSize(INT_MAX, INT_MAX));
    puts("OK AVC 720p through UHD-only manifests, planar and NV12 downscale to 960x540");

    Download d;
    d.parallel = 1;
    d.stream.language = "pt";
    string base = "https://example.org/live.m3u8";
    string list = "#EXTM3U\n#EXTINF:6,\na.ts\n#EXTINF:6,\nb.ts\n#EXTINF:6,\nc.ts\n";
    d.index(base, list);
    d.tracks[0].pos = 0;
    d.plan(d.workers[0]);
    assert(d.workers[0].url == "https://example.org/b.ts");
    d.ready[d.workers[0].url] = "data";
    d.bytes = d.ready.begin()->second.capacity();
    d.report();
    assert(aheadMs == 6000 && reserveTarget() == 12000);
    assert(reserveTarget(true) == 1500);
    assert(!bufferReady(false, 6000, reserveTarget(), 1000, false, 20, 16384, true, 16));
    assert(bufferReady(true, 6000, reserveTarget(true), 0, false, 6, 4096, true, 16));
    assert(!bufferReady(true, 0, 1500, 899, false, 6, 4096, true, 16));
    assert(bufferReady(true, 0, 1500, 900, false, 6, 4096, true, 16));
    assert(bufferReady(true, 0, 1500, 1500, false, 3, 0, false, 16));
    assert(!bufferReady(true, 0, 1500, 2000, false, 0, 4096, true, 16));
    assert(!bufferReady(true, 1500, 1500, 2000, false, 6, 0, true, 16));
    puts("OK quick refill, audio and frame readiness, independent startup reserve");
    d.index(base, "#EXTM3U\n#EXTINF:6,\nc.ts\n#EXTINF:6,\nd.ts\n");
    assert(!d.bytes && d.ready.empty() && aheadMs == -1);
    string ts = "#EXTM3U\n#EXTINF:6,\nsegment.woff2\n";
    d.normalize(base, ts);
    assert(ts.find("transport.invalid/0.ts") != string::npos);
    ts = "#EXTM3U\n#EXTINF:6,\nhttps://mgeb.space/includes/hls.php?url=sample&file=1.ts&referer=test\n";
    d.normalize(base, ts);
    assert(ts.find("transport.invalid/1.ts") != string::npos);
    puts("OK live HLS prefetch, short window, eviction and TS normalization");
}
