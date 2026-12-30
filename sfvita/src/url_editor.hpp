#pragma once
// Edits remain local until START. L and R move the caret independently of the keyboard.
struct UrlEdit {
    string url, error;
    size_t cursor = 0;
    int key = 0;
    void set(string value) {
        url = move(value);
        cursor = url.size();
        error.clear();
    }
} draft;
const string domainKeys = "1234567890"
                          "qwertyuiop"
                          "asdfghjkl-"
                          "zxcvbnm.:/";
void editUrl() {
    if (source > EN)
        return;
    draft.key = 10;
    draft.set("");
    until = 0;
    mode = EDIT_URL;
}
void applyUrl() {
    if (source > EN)
        return;
    string entered = canonicalScUrl(draft.url, codes[source]);
    if (entered.empty()) {
        draft.error = tr("Inserisci un URL HTTPS valido.");
        return;
    }
    const auto old = config.addressFor(source);
    config.addressFor(source) = entered;
    if (!saveConfig()) {
        config.addressFor(source) = old;
        draft.error = tr("Errore di salvataggio");
        return;
    }
    if (source == EN)
        enMirror = entered == scAddresses[1] ? 1 : 0;
    {
        Guard g(guardUI);
        cancelArt = true;
        photos.clear();
        answers.clear();
    }
    requested.clear();
    show = {};
    openTab(0);
    toast(tr("URL salvato"));
}
void urlInput(unsigned k, int dx, int dy, int lr) {
    auto &d = draft;
    if (k & SCE_CTRL_CIRCLE) {
        mode = SETTINGS;
        until = 0;
        return;
    }
    if (k & SCE_CTRL_START) {
        applyUrl();
        return;
    }
    d.key = ((d.key / 10 + dy + 4) % 4) * 10 + (d.key % 10 + dx + 10) % 10;
    if (lr)
        d.cursor = size_t(clamp(int(d.cursor) + lr, 0, int(d.url.size())));
    const bool type = k & SCE_CTRL_CROSS;
    if (k & SCE_CTRL_TRIANGLE)
        d.set(scAddresses[d.url == scAddresses[0] ? 1 : 0]);
    else if (k & SCE_CTRL_SELECT)
        d.set("");
    else if (k & SCE_CTRL_SQUARE) {
        if (d.cursor)
            d.url.erase(--d.cursor, 1);
        d.error.clear();
    } else if (type && d.key < int(domainKeys.size())) {
        if (d.url.size() == maxUrlSize) {
            d.error = tr("URL troppo lungo");
            return;
        }
        d.url.insert(d.cursor++, 1, domainKeys[d.key]);
        d.error.clear();
    }
}
constexpr int urlX = 36, urlY = 217, keyStep = 90, keyHeight = 55;
constexpr int urlBottom = 446;
size_t visibleStart() {
    // Limit text measurement even for the longest accepted DNS names.
    size_t i = draft.cursor;
    int w = 0;
    while (i > 0) {
        w += width(draft.url.substr(i - 1, 1), 22, 1) + 1;
        if (w > 770)
            break;
        --i;
    }
    return i;
}
void urlTap(int x, int y) {
    if (x >= urlX && x < urlX + 10 * keyStep && y >= urlY && y < urlY + 4 * keyHeight) {
        int col = (x - urlX) / keyStep, row = (y - urlY) / keyHeight;
        draft.key = col + 10 * row;
        urlInput(SCE_CTRL_CROSS, 0, 0, 0);
    } else if (y >= urlBottom && y < urlBottom + 51) {
        if (x >= 36 && x < 226)
            urlInput(SCE_CTRL_CIRCLE, 0, 0, 0);
        else if (x >= 238 && x < 424)
            urlInput(SCE_CTRL_SQUARE, 0, 0, 0);
        else if (x >= 436 && x < 630)
            urlInput(SCE_CTRL_SELECT, 0, 0, 0);
        else if (x >= 642 && x < 924)
            urlInput(SCE_CTRL_START, 0, 0, 0);
    } else if (y >= 155 && y < 204 && x >= 36 && x < 924) {
        if (x < 473)
            draft.set(scAddresses[0]);
        else if (x >= 487)
            draft.set(scAddresses[1]);
    } else if (y >= 71 && y < 127 && x >= 36 && x < 924) {
        size_t start = visibleStart(), at = start;
        int left = 74;
        while (at < draft.url.size()) {
            int advance = width(draft.url.substr(at, 1), 22, 1);
            if (left + advance / 2 > x || left + advance > 892)
                break;
            ++at;
            left = 74 + width(draft.url.substr(start, at - start), 22, 1);
        }
        draft.cursor = x < 66 ? 0 : x >= 890 ? draft.url.size() : at;
    }
}
void urlView() {
    image(logo, 30, 10, 49, 49);
    text(90, 17, "URL StreamingCommunity", 26, white, 1);
    text(838, 24, labels[source], 17, aqua, 1);
    pill(36, 71, 888, 55, 0x153941, 8);
    const auto &d = draft;
    size_t start = visibleStart();
    if (start)
        text(47, 84, "...", 18, muted, 1);
    if (d.url.empty())
        text(84, 85, tr("Scrivi l'URL completo, incluso https://"), 19, muted);
    else
        text(74, 84, d.url.substr(start), 22, white, 1, 820);
    int caret = 74 + width(d.url.substr(start, d.cursor - start), 22, 1);
    box(caret, 83, 2, 30, aqua);
    if (!d.error.empty())
        text(39, 131, d.error, 16, 0xffaa86, 1, 885);
    else
        text(39, 131, tr("Triangolo   Scegli indirizzo       L / R   Cursore"), 15, muted, 1, 884);
    for (int i = 0; i < 2; ++i) {
        int x = 36 + i * 451;
        bool on = d.url == scAddresses[i];
        pill(x, 157, 437, 45, on ? 0x164343 : panel, 7);
        text(x + 17, 169, to_string(i + 1), 16, muted, 1);
        text(x + 48, 169, scAddresses[i], 16, aqua, 1, 382);
    }
    for (int i = 0; i < 40; ++i) {
        int x = urlX + i % 10 * keyStep, y = urlY + i / 10 * keyHeight;
        bool on = i == d.key;
        pill(x, y, 78, 46, on ? aqua : panel, 7);
        string label = domainKeys.substr(i, 1);
        text(x + 39 - width(label, 21, 1) / 2, y + 9, label, 21, on ? ink : white, 1);
    }
    auto action = [](int x, int w, const string &label, bool primary = false) {
        pill(x, urlBottom, w, 50, primary ? aqua : panel, 8);
        text(x + (w - width(label, 16, 1)) / 2, urlBottom + 14, label, 16, primary ? ink : white, 1, w - 10);
    };
    action(36, 190, "O    " + tr("Annulla"));
    action(238, 186, "DEL");
    action(436, 194, tr("Svuota"));
    action(642, 282, "START    " + tr("Salva URL"), true);
    text(38, 510, tr("X   Scrivi       Quadrato   Cancella       SELECT   Svuota"), 14, muted, 1, 880);
}
