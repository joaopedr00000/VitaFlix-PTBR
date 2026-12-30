// Keep provider IDs stable across upgrades. New providers must be appended.
enum Source {
    IT,
    EN,
    ES,
    FR,
    DE,
    LANG_COUNT,
    BR_ALL = 13,
    BR_IPTV,
    BR_CAT,
    BR_PLUTO,
    BR_RUNTIME,
    BR_ATLAS,
    BR_CUSTOM,
    US_SCREEN,
    NASA,
    SUPERFLIX,
    COUNT
};
constexpr int PL = 5, PT_BR = 6; // UI locales only, not provider IDs
const string classes[COUNT] = {
    "StreamingCommunity", "StreamingCommunity", "PlutoTvEs", "FrenchStream", "FilmPalast", "IptvOrg",
    "IptvSpain",          "PlutoTvMx",          "PlutoTvAr", "PlutoTvDe",    "PlutoTvFr",  "PlutoTvIt",
    "PlutoTvUs",          "VitaFlixBrasil",     "IptvOrgBr", "CatTvBr",      "PlutoTvBr",  "RuntimeBr",
    "BroadcastAtlasBr",   "CustomM3uBr", "UsScreen", "NasaPlus", "SuperFlix"};
const string codes[COUNT] = {"it", "en", "es", "fr", "de", "en", "es", "es", "es", "de",
                             "fr", "it", "en", "pt", "pt", "pt", "pt", "pt", "pt", "pt", "en", "en", "pt"};
const string names[COUNT] = {"StreamingCommunity", "StreamingCommunity (EN)",
                             "Pluto TV ES",        "FrenchStream",
                             "Filmpalast",         "IPTV-All World",
                             "IPTV Spain",         "Pluto TV MX",
                             "Pluto TV AR",        "Pluto TV DE",
                             "Pluto TV FR",        "Pluto TV IT",
                             "Pluto TV US",        "VitaFlix Brasil",
                             "IPTV-org Brasil",    "CatTV Brasil",
                             "Pluto TV Brasil",    "Runtime Brasil",
                             "Broadcast Atlas BR", "Minha lista M3U",
                             "US Movies & Series",    "NASA+", "SuperFlix"};
const string roots[COUNT] = {
    scSite("it"),
    scSite("en"),
    "https://raw.githubusercontent.com/BuddyChewChew/app-m3u-generator/main/playlists/plutotv_es.m3u",
    "https://fs16.lol",
    "https://filmpalast.to",
    "https://iptv-org.github.io/iptv/index.m3u",
    "https://iptv-org.github.io/iptv/languages/spa.m3u",
    "https://raw.githubusercontent.com/BuddyChewChew/app-m3u-generator/main/playlists/plutotv_mx.m3u",
    "https://raw.githubusercontent.com/BuddyChewChew/app-m3u-generator/main/playlists/plutotv_ar.m3u",
    "https://raw.githubusercontent.com/BuddyChewChew/app-m3u-generator/main/playlists/plutotv_de.m3u",
    "https://raw.githubusercontent.com/BuddyChewChew/app-m3u-generator/main/playlists/plutotv_fr.m3u",
    "https://raw.githubusercontent.com/BuddyChewChew/app-m3u-generator/main/playlists/plutotv_it.m3u",
    "https://raw.githubusercontent.com/BuddyChewChew/app-m3u-generator/main/playlists/plutotv_us.m3u",
    "local:br-aggregate",
    "https://iptv-org.github.io/iptv/countries/br.m3u",
    "https://raw.githubusercontent.com/SamuelSantos-R/cattv-playlist/main/playlist/br.m3u",
    "https://raw.githubusercontent.com/BuddyChewChew/app-m3u-generator/main/playlists/plutotv_br.m3u",
    "https://raw.githubusercontent.com/josemtocco/m3u-fast-br/main/playlists/runtime-tv.m3u",
    "https://broadcastatlas.com/official.m3u",
    "local:iptv.m3u",
    "https://iptv-org.github.io/iptv/countries/us.m3u",
    "https://plus.nasa.gov",
    "https://superflix59.lol"};
const unsigned char support[COUNT] = {3, 3, 2, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3};
const string labels[COUNT] = {"Italiano",
                              "English",
                              "Español",
                              "Français",
                              "Deutsch",
                              "English",
                              "Español",
                              "Español",
                              "Español",
                              "Deutsch",
                              "Français",
                              "Italiano",
                              "English",
                              "Português (Brasil)",
                              "Português (Brasil)",
                              "Português (Brasil)",
                              "Português (Brasil)",
                              "Português (Brasil)",
                              "Português (Brasil)",
                              "Português (Brasil)",
                              "English",
                              "English",
                              "Português (Brasil)"};
string localeLabel(int lang) {
    return lang == PL ? "Polski" : lang == PT_BR ? "Português (Brasil)" : labels[lang];
}
bool brazilSource(int id) {
    return id >= BR_ALL && id <= BR_CUSTOM;
}
// The selected TV provider remains saved. Search and favourites follow the
// last catalogue visited, with independent storage for channels and titles.
int tabProvider(int selected, int tab, int previous) {
    if (!brazilSource(selected) || tab == 0) return selected;
    if (tab == 1 || tab == 2 || previous == SUPERFLIX) return SUPERFLIX;
    return selected;
}
int languageOf(int id) {
    if (brazilSource(id) || id == SUPERFLIX)
        return BR_ALL;
    for (int i = 0; i < LANG_COUNT; i++)
        if (codes[id] == codes[i])
            return i;
    return EN;
}
bool liveSource(int id) {
    return id == ES || (id >= LANG_COUNT && id != NASA && id != SUPERFLIX);
}
string prefix(int src) {
    if (src == IT)
        return "";
    return codes[src] + ((liveSource(src) || src >= LANG_COUNT) ? "-" + classes[src] : "") + "-";
}
