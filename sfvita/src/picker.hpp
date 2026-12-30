#pragma once
const int filters[] = {-1, -2, DE, EN, ES, FR, IT, BR_ALL};
constexpr int filterCount = sizeof(filters) / sizeof(filters[0]);
constexpr int filterY = 93, filterStep = 44;
int filterIdx = 0, picked = 0;
vector<int> choices;
set<int> stars;
Mode pickerReturn = BROWSE;
void loadStars() {
    auto s = load(save + "provider-stars.txt");
    for (int i = 0; i < COUNT; i++)
        if (i < (int)s.size() && s[i] == '1')
            stars.insert(i);
}
string groupName(int index) {
    int l = filters[index];
    return l == -1 ? tr("Tutte le lingue") : l == -2 ? tr("Preferiti") : labels[l];
}
void populate(int sel = -1) {
    choices.clear();
    int language = filters[filterIdx];
    for (int i = 0; i < COUNT; i++) {
        if (!selectable(i))
            continue;
        if (language == -2 && !stars.count(i))
            continue;
        if (language >= 0 && languageOf(i) != language)
            continue;
        choices.push_back(i);
    }
    sort(choices.begin(), choices.end(), [](int a, int b) { return lower(names[a]) < lower(names[b]); });
    auto it = find(choices.begin(), choices.end(), sel);
    picked = it == choices.end() ? 0 : int(it - choices.begin());
}
void pickProvider() {
    pickerReturn = mode;
    for (int i = 2; i < filterCount; i++)
        if (filters[i] == languageOf(source))
            filterIdx = i;
    mode = CHOOSER;
    until = 0;
    populate(source);
}
void setFilter(int index) {
    filterIdx = (index % filterCount + filterCount) % filterCount;
    populate(source);
}
void markProvider() {
    if (choices.empty())
        return;
    int src = choices[picked];
    bool was = stars.erase(src);
    if (!was)
        stars.insert(src);
    string data(COUNT, '0');
    for (int i : stars)
        data[i] = '1';
    if (!writeText(save + "provider-stars.txt", data))
        toast(tr("Salvataggio non riuscito"));
    if (filters[filterIdx] == -2) {
        int old = picked;
        populate();
        picked = max(0, min(old, int(choices.size()) - 1));
    }
}
void selectProvider() {
    if (choices.empty())
        return;
    int i = choices[picked];
    firstChoice = false;
    source = config.provider = i;
    {
        Guard g(guardUI);
        cancelArt = true;
        photos.clear();
        answers.clear();
    }
    requested.clear();
    queryText.clear();
    brCategory = 0;
    show = {};
    superGroup = 0;
    configureTabs();
    openTab(0);
    if (!saveConfig())
        toast(tr("Salvataggio non riuscito"));
}
void pickerInput(unsigned k, int dx, int dy, int lr, bool x, bool o) {
    if (o) {
        mode = pickerReturn;
        return;
    }
    if (lr) {
        setFilter(filterIdx + lr);
        return;
    }
    if (k & SCE_CTRL_SQUARE) {
        markProvider();
        return;
    }
    if (k & SCE_CTRL_TRIANGLE) {
        setFilter(filterIdx == 1 ? 0 : 1);
        return;
    }
    if (!choices.empty())
        picked = max(0, min(picked + dy + dx * 6, int(choices.size()) - 1));
    if (x || k & SCE_CTRL_START)
        selectProvider();
}
int firstRow() {
    return max(0, min(picked - 2, int(choices.size()) - 6));
}
void pickerView() {
    image(logo, 28, 12, 53, 53);
    text(93, 20, tr("Provider"), 28, white, 1);
    string sub = tr("Sistema") + "   /   " + localeLabel(uiLanguage);
    text(916 - min(484, width(sub, 16, 1)), 28, sub, 16, aqua, 1, 484);
    box(33, 76, 893, 1, 0x263645);
    for (int j = 0; j < filterCount; j++) {
        int y = filterY + j * filterStep;
        bool active = j == filterIdx;
        if (active)
            pill(32, y, 229, 42, 0x15413f, 7);
        if (active)
            pill(32, y + 7, 4, 28, aqua, 2);
        text(49, y + 10, groupName(j), 17, active ? aqua : muted, 1, 206);
    }
    if (choices.empty()) {
        text(316, 146, tr("Nessun preferito"), 26, white, 1);
        wrap(317, 205, tr("Usa Quadrato per aggiungere un provider."), 18, 517, 3);
    }
    int top = firstRow();
    for (int j = 0; j < 6 && top + j < int(choices.size()); j++) {
        int i = choices[top + j], y = 93 + j * 65;
        bool on = top + j == picked;
        pill(285, y, 633, 58, on ? aqua : panel, 8);
        Col fg = on ? ink : white, secondary = on ? 0x164844 : muted;
        string lang = codes[i];
        for (auto &c : lang)
            c = toupper((unsigned char)c);
        pill(298, y + 10, 47, 38, on ? 0x194743 : 0x263748, 6);
        text(321 - width(lang, 15, 1) / 2, y + 19, lang, 15, aqua, 1);
        text(360, y + 5, names[i], 18, fg, 1, 348);
        string cat = tr(liveSource(i)     ? "TV in diretta"
                        : support[i] == 1 ? "Film"
                        : support[i] == 2 ? "Serie TV"
                                          : "Film e serie");
        text(360, y + 31, cat, 14, secondary, 0, 320);
        string status = i == source ? tr("In uso") : "";
        text(848 - width(status, 13, 1), y + 20, status, 13, secondary, 1);
        // Highlight saved providers.
        bool fav = stars.count(i);
        int cx = 882, cy = y + 28;
        for (int k = 0; k < 5; k++) {
            int a = k * 2, b = (a + 4) % 10;
            auto px = [&](int n) { return cx + int(13 * sin(n * 0.62831853)); };
            auto py = [&](int n) { return cy - int(13 * cos(n * 0.62831853)); };
            unsigned color = fav ? (on ? 0x95401a : 0xffbd66) : secondary;
            SDL_SetRenderDrawColor(renderer, color >> 16, color >> 8, color, 255);
            for (int r = 0; r < (fav ? 4 : 1); r++)
                SDL_RenderDrawLine(renderer, px(a), py(a) + r, px(b), py(b) + r);
        }
    }
    if (choices.size() > 6) {
        pill(926, 94, 4, 381, panel, 2);
        int h = 381 * 6 / choices.size();
        pill(926, 94 + (381 - h) * top / (int(choices.size()) - 6), 4, h, aqua, 2);
    }
    text(35, 502, tr("O   Indietro"), 15, muted, 1);
    text(195, 502, tr("L / R   Lingua"), 15, muted, 1);
    text(400, 502, tr("QUAD.   Preferiti"), 15, muted, 1);
    text(618, 502, tr("X   Seleziona"), 15, aqua, 1);
    string count = to_string(choices.empty() ? 0 : picked + 1) + " / " + to_string(choices.size());
    text(918 - width(count, 15, 1), 502, count, 15, white, 1);
}
void pickerTap(int x, int y, int dx, int dy) {
    if (abs(dy) > 41) {
        picked = max(0, min(picked - dy / 47, int(choices.size()) - 1));
        return;
    }
    if (abs(dx) > 55) {
        setFilter(filterIdx + (dx > 0 ? -1 : 1));
        return;
    }
    if (y >= 487) {
        if (x < 175)
            pickerInput(0, 0, 0, 0, false, true);
        else if (x < 376)
            setFilter(filterIdx + 1);
        else if (x < 595)
            markProvider();
        else
            selectProvider();
        return;
    }
    if (y < 90)
        return;
    if (x < 275) {
        if (y < filterY || y >= filterY + filterCount * filterStep)
            return;
        setFilter((y - filterY) / filterStep);
        return;
    }
    int index = firstRow() + (y - 90) / 65;
    if (index < int(choices.size())) {
        picked = index;
        if (x >= 853)
            markProvider();
        else
            selectProvider();
    }
}
