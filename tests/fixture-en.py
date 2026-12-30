"""Generate an emulator-only playback driver from a private copy of the source tree."""
from pathlib import Path
import shutil
base=Path(__file__).resolve().parents[1]
test=base/'emulator-test'
test.mkdir(exist_ok=True)
for path in ('src','assets','vendor'):
    shutil.copytree(base/'sfvita'/path,test/path,dirs_exist_ok=True)
shutil.copyfile(base/'sfvita/vita.ld',test/'vita.ld')
(test/'build.sh').write_text((base/'sfvita/build.sh').read_text().replace('VitaFlix-0.6.5-PTBR.vpk','Bench.vpk').replace('-O3 ', '-O2 '))
driver=(base/'tests/bench.cpp').read_text().replace('player.start(0,0,"av-test");','''uiLanguage=EN;
 player.item.src=EN;
 player.item.id=123;
 player.item.tv=true;
 player.episodeItem.id=456;
 player.start(123,456,"EN recovery test");''')
(test/'src/main.cpp').write_text(driver)
player=test/'src/play.hpp'
s=player.read_text()
s=s.replace('if (verify)\n            s.url = "https://fixture.invalid/', 'if (false)\n            s.url = "https://fixture.invalid/')
player.write_text(s)
client=test/'src/provider.hpp'
s=client.read_text().replace('        r.cap = cap;',r'''        r.cap = cap;
        r.status = 200;
        r.url = url;
        string path = "en/iframe/123?episode_id=456&next_episode=1&language=en";
        if (url == string(scAddresses[0]) + path) {
            r.err = CURLE_COULDNT_RESOLVE_HOST;
            r.status = 0;
        } else if (url == string(scAddresses[1]) + path && ref == string(scAddresses[1]) + "en/") {
            r.data = "<iframe src='https://vixcloud.invalid/episode'></iframe>";
        } else if (url == "https://vixcloud.invalid/episode") {
            r.data = "window.masterPlaylist = {url: 'https://vixcloud.invalid/list', params: {}};";
        } else if (url == "https://vixcloud.invalid/list") {
            r.data = "#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=2200000,RESOLUTION=1280x720\nhttps://fixture.invalid/check.m3u8\n";
        } else {
            r.status = 404;
        }
        return r;''')
client.write_text(s)
