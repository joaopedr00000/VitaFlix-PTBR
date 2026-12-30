#include "media.hpp"
#include "captions.hpp"
#include <cassert>
#include "test_en.inc"
#include "test_pt.inc"
int main() {
    englishTests();
    ptTests();
    const string host = "new-1.example.org";
    assert(validScHost(host));
    for (auto raw : scAddresses) {
        string url = raw;
        assert(canonicalScUrl(url) == url);
        assert(canonicalScUrl(url.substr(0, url.size() - 1)) == url);
        assert(canonicalScUrl(url + "it/") == url && scSite("it", url + "it") == url + "it");
        assert(catalog(0, 1, "", "it", url) == url + "it");
        assert(scSite("en", url) == url + "en");
    }
    assert(canonicalScUrl("HTTPS://EXAMPLE.ORG/IT/") == "https://example.org/");
    for (auto bad : {"https://", "http://example.org", "https://user@example.org", "https://example.org:8080",
                     "https://example.org#k", "https://example.org/?q=a", "https://example.org/../../",
                     "https://example.org/en", "https://example.org/it/it", "https://example.org//",
                     "https://example.org\r\n", "example.org"})
        assert(canonicalScUrl(bad).empty());
    assert(validScHost(string(63, 'a') + ".org"));
    assert(!validScHost(string(64, 'a') + ".org"));
    assert(!validScHost(string(254, 'a') + ".org"));
    for (auto bad : {"",
                     ".com",
                     "one.",
                     ".",
                     "a..it",
                     "example.org/it",
                     "test.-x.org",
                     "-x.org",
                     "z-.org",
                     "x.org:80",
                     "x@y.org",
                     "http://example.org",
                     "x.org\n",
                     "x.y",
                     "127.0.0.1",
                     "localhost",
                     "a#.com",
                     "a?.it",
                     "a b.it",
                     "x_1.it",
                     "a.b\\.it"}) {
        assert(!validScHost(bad));
        assert(scSite("it", bad) == roots[IT]);
    }
    Feed it{IT};
    assert(it.address() == roots[IT]);
    it.scUrl = "https://" + host + "/";
    string base = "https://" + host + "/it";
    assert(it.address() == base && it.baseUrl() == base);
    it.tab = 1;
    it.pg = 2;
    assert(it.address() == base + "/archive?type=movie&page=2");
    it.tab = 2;
    assert(it.address() == base + "/archive?type=tv&page=2");
    it.tab = 3;
    it.q = "A B";
    assert(it.address() == base + "/search?q=A%20B&page=2&lang=it");
    it.show.id = 42;
    it.show.slug = "show";
    it.season = 2;
    assert(it.address() == base + "/titles/42-show/season-2");
    assert(playbackAddress(it.baseUrl(), 42, 0, "it") == base + "/iframe/42?language=it");
    assert(playbackAddress(it.baseUrl(), 42, 7, "it") ==
           base + "/iframe/42?episode_id=7&next_episode=1&language=it");
    assert(scSite("en", host) == roots[EN]);
    for (int src = EN + 1; src < COUNT; ++src) {
        for (int tab = 0; tab < 4; ++tab) {
            Feed original{src, tab}, changed = original;
            changed.scUrl = it.scUrl;
            assert(changed.address() == original.address() && changed.baseUrl() == original.baseUrl());
        }
    }
    puts("OK URL validation, Italian catalog, search, seasons, film and episode URLs, independent providers");
    set<string> storage;
    for (int id = 0; id < COUNT; id++) {
        assert(storage.insert(prefix(id)).second);
        assert(languageOf(id) < LANG_COUNT || ((brazilSource(id) || id == SUPERFLIX) && languageOf(id) == BR_ALL));
    }
    uiLanguage = PT_BR;
    assert(tr("Film") == "Filmes" && tr("Home") == "Início" && tr("X   Pausa") == "X   Pausar");
    assert(tr("Salva URL") == "Salvar URL" && localeLabel(PT_BR) == "Português (Brasil)");
    assert(tr("Impostazioni") == "Configurações" && audioMatch("por", "pt") && audioMatch("pt-BR", "pt"));
    uiLanguage = 99;
    assert(tr("Film") == "Film");
    uiLanguage = 0;
    string br = "#EXTM3U\n#EXTINF:-1 tvg-id=\"demo.br\" group-title=\"Notícias\",TV São Paulo "
                "(720p)\nhttps://example.org/a.m3u8\n"
                "#EXTINF:-1 group-title=\"News\",TV Sao Paulo (480p)\nhttps://example.org/b.m3u8\n"
                "#EXTINF:-1 group-title=\"News\",Offline\nhttp://example.org/c.m3u8\n";
    auto channels = brParse(br, BR_CUSTOM);
    assert(channels.size() == 2 && brPage(BR_ALL, channels, "sao", 1).list.size() == 1);
    assert(brPage(BR_ALL, channels, "@news", 1).list.size() == 1 &&
           brPage(BR_ALL, channels, "@sports", 1).list.empty());
    assert(brParse(br, BR_ATLAS).size() == 1 && brParse("not a list", BR_CUSTOM).empty());
    assert(encodeTitles(brPage(BR_ALL, channels, "", 1).list).find("m3u8") == string::npos);
    auto guide = brGuide("<programme channel=\"demo.br\" start=\"20200101000000 +0000\" "
                         "stop=\"20200101010000 +0000\"><title>Demo</title></programme>",
                         1577836850);
    assert(guide["demo.br"] == "Demo");
    string mixed = "#EXTM3U\n#EXT-X-STREAM-INF:RESOLUTION=1280x720,CODECS=\"hvc1.1.6.L90.B0\"\na.m3u8\n"
                   "#EXT-X-STREAM-INF:RESOLUTION=854x480,CODECS=\"avc1.64001e\"\nb.m3u8\n"
                   "#EXT-X-STREAM-INF:RESOLUTION=1280x720,CODECS=\"avc1.64001f\"\nc.m3u8\n";
    assert(variant("https://example.org/m.m3u8", mixed, 544).url == "https://example.org/b.m3u8");
    mixed.erase(mixed.find("#EXT-X-STREAM-INF:RESOLUTION=854"), mixed.find("b.m3u8\n") + 7 -
                mixed.find("#EXT-X-STREAM-INF:RESOLUTION=854"));
    assert(variant("https://example.org/m.m3u8", mixed, 480).url == "https://example.org/c.m3u8");
    assert(variant("https://example.org/m.m3u8", mixed.substr(0, mixed.find("a.m3u8") + 7), 720).url.empty());
    puts("OK pt-BR, local M3U, duplicate channels, guide, categories and 720p H.264 selection");
    string fr =
        R"FR(<div class='search-item search-series' onclick='showSeasons(this)' data-seasons='[{&quot;n&quot;:2,&quot;l&quot;:&quot;\/42-show.html&quot;}]'><div class='search-title'>Show</div></div><div class='search-item' onclick="location.href='/67-film.html'"><div class='search-title'>Film</div></div>)FR";
    auto found = listings(Feed{FR, 3}, fr);
    assert(found.list.size() == 2 && found.list[0].id == 42 && found.list[0].tv && found.list[1].id == 67 &&
           !found.list[1].tv);
    puts("OK French search results with grouped seasons and movies");
    string unused;
    string example =
        "#EXTM3U\n#EXTINF:-1 tvg-id=\"one\" group-title=\"Group\",One\nhttps://example.invalid/video.m3u8\n";
    auto live = playlistItems(ES, example, "one", 1, "", unused);
    assert(live.list.size() == 1 && live.list[0].name == "One");
    assert(encodeTitles(live.list).find("video.m3u8") == string::npos);
    playlistItems(ES, example, "", 1, live.list[0].slug, unused);
    assert(unused == "https://example.invalid/video.m3u8");
    for (int src = EN; src <= DE; src++) {
        if (liveSource(src))
            continue;
        auto data = load("assets/data/" + prefix(src) + "home.json");
        auto cache = decodeTitles(data, src);
        assert(!cache.list.empty());
        auto items = decodeTitles(encodeTitles(cache.list), src);
        assert(cache.list.size() == items.list.size());
    }
    assert(audioMatch("ita", "it") && audioMatch("eng", "en") && audioMatch("fr-FR", "fr") &&
           audioMatch("ger", "de") && !audioMatch("it", "en"));
    auto x = variant("https://test.invalid/m.m3u8",
                     "#EXTM3U\n#EXT-X-STREAM-INF:RESOLUTION=1920x1080\na.m3u8\n#EXT-X-STREAM-INF:RESOLUTION="
                     "854x480\nb.m3u8\n",
                     720, "es");
    assert(x.url == "https://test.invalid/b.m3u8");
    string payload = "header";
    for (int i = 0; i < 9; i++) {
        payload += string("\x47\x40\x01\x10", 4);
        payload += string(184, '\0');
    }
    assert(Download::transportPayload(payload) && payload.size() == 9 * 188);
    payload.assign(2000, 'x');
    assert(!Download::transportPayload(payload));
    puts("OK provider IDs, live search and lookup, favourites, VOD caches, audio selection, resolution and "
         "TS data");
}
