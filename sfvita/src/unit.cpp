#include "media.hpp"
#include <cassert>
int main() {
    uiLanguage = PT_BR;
    assert(tr("Film") == "Filmes" && tr("X   Pausa") == "X   Pausar");
    assert(tr("Home") == "Início" && localeLabel(PT_BR) == "Português (Brasil)");
    uiLanguage = 99;
    assert(tr("Film") == "Film");
    uiLanguage = 0;
    const string mixed = "#EXTM3U\n#EXT-X-STREAM-INF:RESOLUTION=640x360,CODECS=\"hvc1.1.6.L90.B0\"\nhevc.m3u8\n"
                         "#EXT-X-STREAM-INF:RESOLUTION=640x360,CODECS=\"avc1.64001e\"\navc.m3u8\n";
    experimentalHEVC = false;
    assert(variant("https://test.invalid/master.m3u8", mixed, 360).url == "https://test.invalid/avc.m3u8");
    experimentalHEVC = true;
    assert(variant("https://test.invalid/master.m3u8", mixed, 360).url == "https://test.invalid/hevc.m3u8");
    experimentalHEVC = false;
    set<string> storage;
    for (int id = 0; id < COUNT; id++) {
        assert(storage.insert(prefix(id)).second);
        assert(languageOf(id) < LANG_COUNT || (brazilSource(id) && languageOf(id) == BR_ALL));
    }
    assert(audioMatch("por","pt"));
    auto br = brParse("#EXTM3U\n#EXTINF:-1 tvg-id=\"a.br\" group-title=\"News\",Canal A (720p)\nhttps://test.invalid/a.m3u8\n"
                      "#EXTINF:-1 tvg-id=\"a.br\" group-title=\"Notícias\",Canal A (480p)\nhttps://test.invalid/b.m3u8\n"
                      "#EXTINF:-1 group-title=\"Sports\",Canal B\nhttps://test.invalid/c.m3u8\n"
                      "#EXTINF:-1,Insecure\nhttp://test.invalid/d.m3u8\n",BR_IPTV);
    assert(br.size()==3 && brPage(BR_ALL,br,"",1).list.size()==2);
    assert(brPage(BR_ALL,br,"@news",1).list.size()==1);
    assert(brPage(BR_ALL,br,"noticias",1).list.size()==1);
    assert(brEpoch("19700101030000 +0300")==0);
    assert(brGuide("<tv><programme start=\"20260101000000 +0000\" stop=\"20260101010000 +0000\" channel=\"a.br\"><title>News</title></programme></tv>",brEpoch("20260101003000 +0000")).at("a.br")=="News");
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
    auto capped = variant("https://test.invalid/master.m3u8",
        "#EXTM3U\n#EXT-X-STREAM-INF:RESOLUTION=1280x720\nhigh.m3u8\n"
        "#EXT-X-STREAM-INF:RESOLUTION=960x544\nnative.m3u8\n"
        "#EXT-X-STREAM-INF:RESOLUTION=854x480\nlow.m3u8\n",720);
    assert(capped.url == "https://test.invalid/native.m3u8");
    assert(variant("https://test.invalid/master.m3u8",
        "#EXTM3U\n#EXT-X-STREAM-INF:RESOLUTION=1280x720\nhigh.m3u8\n",720).url == "https://test.invalid/high.m3u8");
    assert(variant("https://test.invalid/master.m3u8",
        "#EXTM3U\n#EXT-X-STREAM-INF:RESOLUTION=1920x1080\nfull.m3u8\n#EXT-X-STREAM-INF:RESOLUTION=1280x720\nhd.m3u8\n",544).url == "https://test.invalid/hd.m3u8");
    assert(variant("https://test.invalid/master.m3u8",
        "#EXTM3U\n#EXT-X-STREAM-INF:RESOLUTION=3840x2160\nuhd.m3u8\n",544).url.empty());
    assert(fittedVideoSize(1280,720)==make_pair(960,540));
    assert(fittedVideoSize(1920,1080)==make_pair(960,540));
    assert(fittedVideoSize(640,360)==make_pair(640,360));
    assert(fittedVideoSize(720,720)==make_pair(544,544));
    for (auto fmt : {AV_PIX_FMT_NV12, AV_PIX_FMT_YUV420P}) {
        vector<uint8_t> in(1280*720*3/2,128), out(960*540*3/2+64,0xA5);
        const uint8_t *src[4] = {in.data(),in.data()+1280*720,fmt==AV_PIX_FMT_NV12?nullptr:in.data()+1280*720*5/4,nullptr};
        uint8_t *dst[4] = {out.data(),out.data()+960*540,fmt==AV_PIX_FMT_NV12?nullptr:out.data()+960*540*5/4,nullptr};
        int stride[4] = {1280,fmt==AV_PIX_FMT_NV12?1280:640,fmt==AV_PIX_FMT_NV12?0:640,0};
        int pitch[4] = {960,fmt==AV_PIX_FMT_NV12?960:480,fmt==AV_PIX_FMT_NV12?0:480,0};
        VideoScaler scaler;
        assert(scaler.scale(src,stride,1280,720,fmt,dst,pitch,960,540));
        assert(out[0]>=126 && out[0]<=130 && out[960*540]>=126 && out[960*540]<=130);
        assert(all_of(out.end()-64,out.end(),[](uint8_t v){return v==0xA5;}));
    }
    assert(vitaVideoSize(960,544) && !vitaVideoSize(1280,720) && !vitaVideoSize(960,545));
    assert(Download::limit == 28u * 1024 * 1024);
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
