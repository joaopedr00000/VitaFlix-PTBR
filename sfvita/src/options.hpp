#pragma once
#include <psp2/apputil.h>
#include <psp2/system_param.h>
int defaultProvider() {
    return uiLanguage == PT_BR ? BR_ALL : uiLanguage == PL ? EN : uiLanguage;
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

const int qualityOptions[] = {360, 480, 544, 544}, reserveOptions[] = {20, 30, 45, 60};
struct Options {
    int provider = IT, quality = 1, reserve = 1, touch = 1, stats = 0, hevc = 0;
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
void loadConfig() {
    config.provider = defaultProvider();
    J d = cJSON_Parse(load(save + "impostazioni.json").c_str());
    if (!d)
        return;
    auto field = [&](const char *k, int &dest, int maxval) {
        auto j = prop(d, k);
        if (cJSON_IsNumber(j) && j->valueint >= 0 && j->valueint < maxval)
            dest = j->valueint;
    };
    if (str(d, "console") == systemCode() && num(d, "provider") >= 0 && num(d, "provider") < COUNT) {
        field("provider", config.provider, COUNT);
        firstChoice = false;
    }
    field("quality", config.quality, 4);
    field("reserve", config.reserve, 4);
    field("touch", config.touch, 2);
    field("stats", config.stats, 2);
    field("hevc", config.hevc, 2);
    cJSON_Delete(d);
}
bool saveConfig() {
    char b[200];
    snprintf(b, sizeof b,
             "{\"console\":\"%s\",\"provider\":%d,\"quality\":%d,\"reserve\":%d,\"touch\":%d,\"stats\":%d,\"hevc\":%d}",
             systemCode().c_str(), config.provider, config.quality, config.reserve, config.touch,
             config.stats, config.hevc);
    return writeText(save + "impostazioni.json", b);
}
void changeOption(int dir) {
    auto cycle = [&](int &n, int count) { n = (n + count + dir) % count; };
    switch (optionRow) {
    case 0:

        break;
    case 1:
        cycle(config.quality, 4);
        break;
    case 2:
        cycle(config.reserve, 4);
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
    auto loc = tr("Sistema") + "   /   " + localeLabel(uiLanguage);
    text(916 - width(loc, 16, 1), 33, loc, 16, aqua, 1);
    box(35, 86, 890, 1, 0x263645);
    string rows[] = {tr("Provider"), tr("Qualità preferita"), tr("Buffer iniziale"), tr("Comandi touch"),
                     tr("Statistiche video"), tr("HEVC sperimentale")};
    int i = config.provider;
    string values[] = {labels[i] + "    /    " + names[i], config.quality == 3 ? tr("Auto") + " (544p max)" : to_string(qualityOptions[config.quality]) + "p",
                       to_string(reserveOptions[config.reserve]) + " s",
                       tr(config.touch ? "Attivi" : "Disattivati"),
                       tr(config.stats ? "Attivi" : "Disattivati"),
                       tr(config.hevc ? "Attivi" : "Disattivati")};
    for (int r = 0; r < 6; r++) {
        bool on = r == optionRow;
        int y = 101 + r * 59;
        pill(34, y, 892, 52, on ? 0x153941 : panel, 8);
        if (on)
            pill(34, y + 8, 5, 36, aqua, 2);
        text(56, y + 16, rows[r], 19, white, 1);
        if (r)
            text(403, y + 14, "<", 22, on ? aqua : muted, 1);
        text(644 - min(390, width(values[r], 18, 1)) / 2, y + 17, values[r], 18, on ? aqua : white, 1, 390);
        text(874, y + 14, ">", 22, on ? aqua : muted, 1);
    }
    text(38, 487, tr("O   Indietro") + "           " + tr("X   Seleziona"), 16, muted, 1);
    pill(612, 471, 314, 51, optionRow == 6 ? white : aqua);
    string ok = "START    " + tr("Salva e chiudi");
    text(769 - width(ok, 17, 1) / 2, 486, ok, 17, ink, 1);
}
