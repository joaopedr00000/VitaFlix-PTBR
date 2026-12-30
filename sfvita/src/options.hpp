#pragma once
#include <psp2/apputil.h>
#include <psp2/system_param.h>
// Source IDs stay stable so upgrades never bind saved preferences to a different source.
bool hasLocalList = false;
bool selectable(int id) {
    return id >= 0 && id < COUNT && support[id] && (id != BR_CUSTOM || hasLocalList);
}
int defaultProvider() {
    if (uiLanguage == PT_BR)
        return BR_ALL;
    if (uiLanguage == PL)
        return EN;
    if (selectable(uiLanguage))
        return uiLanguage;
    for (int id = 0; id < COUNT; id++)
        if (selectable(id) && languageOf(id) == uiLanguage)
            return id;
    return EN;
}
string systemCode() {
    return uiLanguage == PL ? "pl" : uiLanguage == PT_BR ? "pt-BR" : codes[uiLanguage];
}
bool firstChoice = true;
bool appUtilOwned = false;
void systemLocale() {
    sceSysmoduleLoadModule(SCE_SYSMODULE_APPUTIL);
    SceAppUtilInitParam init{};
    SceAppUtilBootParam boot{};
    appUtilOwned = sceAppUtilInit(&init, &boot) >= 0;
    int id = SCE_SYSTEM_PARAM_LANG_ENGLISH_US;
    int r = sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &id);
    switch (id) {
    case SCE_SYSTEM_PARAM_LANG_ITALIAN:
        uiLanguage = IT;
        break;
    case SCE_SYSTEM_PARAM_LANG_FRENCH:
        uiLanguage = FR;
        break;
    case SCE_SYSTEM_PARAM_LANG_GERMAN:
        uiLanguage = DE;
        break;
    case SCE_SYSTEM_PARAM_LANG_PORTUGUESE_PT:
    case SCE_SYSTEM_PARAM_LANG_PORTUGUESE_BR:
        uiLanguage = PT_BR;
        break;
    case SCE_SYSTEM_PARAM_LANG_POLISH:
        uiLanguage = PL;
        break;
    case SCE_SYSTEM_PARAM_LANG_SPANISH:
        uiLanguage = ES;
        break;
    default:
        uiLanguage = EN;
    }
    logmsg("System language " + to_string(id) + " result=" + to_string(r));
}

constexpr int qualityOptions[] = {360, 480, 544, 544}, reserveOptions[] = {20, 30, 45, 60, 90};
struct Options {
    int provider = IT, quality = 3, reserve = 2, touch = 1, stats = 0, hevc = 0;
    string itUrl, enUrl;
    string &addressFor(int providerId) { return providerId == EN ? enUrl : itUrl; }
} config;
int optionRow = 0;
bool writeText(const string &path, const string &data) {
    if (data.empty())
        return false;
    FILE *fp = fopen(path.c_str(), "wb");
    if (!fp)
        return false;
    auto n = fwrite(data.data(), 1, data.size(), fp);
    return fclose(fp) == 0 && n == data.size();
}
const string optionsPath = save + "impostazioni.json";
void loadConfig() {
    config = {};
    firstChoice = true;
    config.provider = defaultProvider();
    J d = cJSON_Parse(load(optionsPath).c_str());
    if (!d)
        d = cJSON_Parse(load(optionsPath + ".bak").c_str());
    if (!d)
        return;
    auto field = [&](const char *k, int &dest, int maxval) {
        auto j = prop(d, k);
        if (cJSON_IsNumber(j) && j->valueint >= 0 && j->valueint < maxval)
            dest = j->valueint;
    };
    if (str(d, "console") == systemCode() && cJSON_IsNumber(prop(d, "provider")) &&
        selectable(num(d, "provider"))) {
        field("provider", config.provider, COUNT);
        firstChoice = false;
    }
    field("quality", config.quality, size(qualityOptions));
    field("reserve", config.reserve, size(reserveOptions));
    field("hevc", config.hevc, 2);
    field("touch", config.touch, 2);
    field("stats", config.stats, 2);
    config.enUrl = canonicalScUrl(str(d, "scEnUrl"), "en");
    config.itUrl = canonicalScUrl(str(d, "scItUrl"));
    if (config.itUrl.empty()) {
        auto host = str(d, "scItHost");
        if (validScHost(host))
            config.itUrl = "https://" + host + "/";
    }
    cJSON_Delete(d);
}
bool saveConfig() {
    if (!config.itUrl.empty() && canonicalScUrl(config.itUrl) != config.itUrl)
        return false;
    if (!config.enUrl.empty() && canonicalScUrl(config.enUrl, "en") != config.enUrl)
        return false;
    char b[768];
    int size = snprintf(b, sizeof b,
                        "{\"console\":\"%s\",\"provider\":%d,\"quality\":%d,\"reserve\":%d,\"touch\":%d,"
                        "\"stats\":%d,\"hevc\":%d,\"scItUrl\":\"%s\",\"scEnUrl\":\"%s\"}",
                        systemCode().c_str(), config.provider, config.quality, config.reserve, config.touch,
                        config.stats, config.hevc, config.itUrl.c_str(), config.enUrl.c_str());
    if (size <= 0 || size >= int(sizeof b))
        return false;
    // Keep the last complete file recoverable if saving is interrupted.
    const string tmp = optionsPath + ".new", bak = optionsPath + ".bak";
    if (!writeText(tmp, b) || load(tmp) != b)
        return false;
    bool hadFile = false;
    if (auto old = fopen(optionsPath.c_str(), "rb")) {
        fclose(old);
        hadFile = true;
        remove(bak.c_str());
        if (rename(optionsPath.c_str(), bak.c_str()) != 0)
            return false;
    }
    if (rename(tmp.c_str(), optionsPath.c_str()) != 0) {
        if (hadFile)
            rename(bak.c_str(), optionsPath.c_str());
        return false;
    }
    remove(bak.c_str());
    return true;
}
constexpr int optionsTop = 102;
int optionCount() {
    return source <= EN ? 7 : 6;
}
int optionStep() {
    return source <= EN ? 52 : 59;
}
bool urlRow(int row) {
    return source <= EN && row == 1;
}
int optionId(int row) {
    if (row >= optionCount())
        return -1;
    return urlRow(row) ? 6 : row - int(source <= EN && row > 1);
}
void changeOption(int dir) {
    auto cycle = [&](int &n, int count) { n = (n + count + dir) % count; };
    switch (optionId(optionRow)) {
    case 0:

        break;
    case 1:
        cycle(config.quality, size(qualityOptions));
        break;
    case 2:
        cycle(config.reserve, size(reserveOptions));
        break;
    case 3:
        cycle(config.touch, 2);
        break;
    case 4:
        cycle(config.stats, 2);
        break;
    case 5:
        cycle(config.hevc, 2);
        break;
    }
}
void optionsView() {
    image(logo, 30, 17, 54, 54);
    text(98, 24, tr("Impostazioni"), 30, white, 1);
    text(357, 33, "VitaFlix 0.6.6 PT-BR", 16, muted, 1);
    auto loc = tr("Sistema") + "   /   " + localeLabel(uiLanguage);
    text(916 - width(loc, 16, 1), 33, loc, 16, aqua, 1);
    box(35, 86, 890, 1, 0x263645);
    string rows[] = {tr("Provider"),      tr("Qualità preferita"), tr("Buffer iniziale"),
                     tr("Comandi touch"), tr("Statistiche video"), tr("HEVC sperimentale"),
                     source == EN ? "URL StreamingCommunity EN" : "URL StreamingCommunity IT"};
    int i = config.provider;
    const auto &selectedUrl = config.addressFor(source);
    string values[] = {labels[i] + "    /    " + names[i],
                       config.quality == 3 ? tr("Auto") + " (544p)" : to_string(qualityOptions[config.quality]) + "p",
                       to_string(reserveOptions[config.reserve]) + " s",
                       tr(config.touch ? "Attivi" : "Disattivati"),
                       tr(config.stats ? "Attivi" : "Disattivati"),
                       tr(config.hevc ? "Attivi" : "Disattivati"),
                       selectedUrl.empty() ? scAddresses[source == EN ? enMirror.load() : 0] : selectedUrl};
    int h = optionStep() - 8;
    for (int r = 0; r < optionCount(); r++) {
        int id = optionId(r);
        bool on = r == optionRow;
        int y = optionsTop + r * optionStep(), mid = y + h / 2;
        pill(34, y, 892, h, on ? 0x153941 : panel, 8);
        if (on)
            pill(34, y + 8, 5, h - 16, aqua, 2);
        text(56, mid - 12, rows[id], 19, white, 1, 340);
        if (r && !urlRow(r))
            text(403, mid - 14, "<", 22, on ? aqua : muted, 1);
        text(644 - min(410, width(values[id], 18, 1)) / 2, mid - 11, values[id], 18, on ? aqua : white, 1,
             410);
        text(874, mid - 14, ">", 22, on ? aqua : muted, 1);
    }
    text(38, 487, tr("O   Indietro") + "           " + tr("X   Seleziona"), 16, muted, 1);
    pill(612, 471, 314, 51, optionRow == optionCount() ? white : aqua);
    string ok = "START    " + tr("Salva e chiudi");
    text(769 - width(ok, 17, 1) / 2, 486, ok, 17, ink, 1);
}
