#include "play.hpp"
#include <psp2/touch.h>
extern "C" {
unsigned _newlib_heap_size_user = 134 * 1024 * 1024;
unsigned sceUserMainThreadStackSize = 2 * 1024 * 1024;
}
enum Mode { BROWSE, EPISODES, SEARCH, PLAY, SETTINGS, CHOOSER, EDIT_URL } mode = BROWSE, back = BROWSE;
string tabs[5];
struct TabRect { int x, w; };
TabRect tabRects[5]{};
const string cacheName[] = {"home", "film", "tv"};
int tab = 0, pos = 0, which = 0, keypad = 0, pg = 1, loadingPage = 0;
Page page, show;
vector<Title> favorites;
bool loading = false;
string queryText, notice;
unsigned until = 0;
SDL_Texture *logo;
void toast(string t) {
    notice = t;
    until = SDL_GetTicks() + 3500;
}
int source = IT;
int browsing = IT;
int brCategory = 0;
int superGroup = 0;
bool superPaged() { return browsing == SUPERFLIX && (tab == 1 || tab == 2); }
unsigned lastBrRefresh = 0;
string brQuery() {
    if (browsing == SUPERFLIX && tab == 2)
        return superGroup == 1 ? "@animes" : superGroup == 2 ? "@doramas" : "";
    return tab == 3 ? queryText : brazilSource(browsing) ? brazilCategoryKeys[brCategory] : "";
}
#include "options.hpp"
void requestPage(Feed feed) {
    if (feed.src <= EN)
        feed.scUrl = config.addressFor(feed.src);
    request(feed.address(), feed);
}
bool saved(const Title &item) {
    for (auto &t : favorites)
        if (t.id == item.id && item.tv == t.tv)
            return true;
    return false;
}
void favorite(Title t) {
    bool old = saved(t);
    if (old)
        favorites.erase(remove_if(favorites.begin(), favorites.end(),
                                  [&](Title &k) { return k.id == t.id && k.tv == t.tv; }),
                        favorites.end());
    else
        favorites.insert(favorites.begin(), t);
    if (!writeText(save + prefix(browsing) + "preferiti.json", encodeTitles(favorites)))
        toast(tr("Salvataggio non riuscito"));
    else
        toast(old ? tr("Rimosso dai preferiti") : tr("Aggiunto ai preferiti"));
    if (tab == 4) {
        page.list = favorites;
        pos = min(pos, max(0, int(page.list.size()) - 1));
    }
}
void readFav() {
    favorites = decodeTitles(load(save + prefix(browsing) + "preferiti.json"), browsing).list;
}
bool tabSupported(int t) {
    if (brazilSource(source)) return true;
    return t == 1 ? bool(support[source] & 1) : t == 2 ? bool(support[source] & 2) : true;
}
void configureTabs() {
    browsing = source;
    readFav();
    tabs[0] = tr(brazilSource(source) ? "TV in diretta" : "Home");
    tabs[2] = liveSource(source) && !brazilSource(source) ? tr("TV in diretta") : tr("Serie TV");
    if (uiLanguage == PT_BR && (brazilSource(source) || source == SUPERFLIX)) tabs[2] = "Séries";
    // The same contiguous bounds drive both rendering and touch.
    int x = 189, gap = uiLanguage == PT_BR ? 12 : 20;
    for (int i = 0; i < 5; ++i) {
        int w = tabSupported(i) ? width(tabs[i], 16, 1) + gap : 0;
        tabRects[i] = {x, w};
        x += w;
    }
}
void openTab(int t) {
    tab = (t + 5) % 5;
    int nextProvider = tabProvider(source, tab, browsing);
    if (nextProvider != browsing) {
        browsing = nextProvider;
        queryText.clear();
        readFav();
        requested.clear();
        Guard g(guardUI);
        cancelArt = true;
        photos.clear();
    }
    mode = BROWSE;
    pg = loadingPage = 1;
    pos = 0;
    until = 0;
    page = {};
    loading = false;
    if (tab == 4) {
        page.list = favorites;
        request("");
        return;
    }
    if (tab == 3 && queryText.empty()) {
        mode = SEARCH;
        request("");
        return;
    }
    if (tab < 3 && !(brazilSource(browsing) && brCategory)) {
        string name = browsing == SUPERFLIX && tab == 2 && superGroup
                          ? (superGroup == 1 ? "animes" : "doramas") : cacheName[tab];
        auto data = load(assets + prefix(browsing) + name + ".json");
        page = browsing == IT ? parse(data) : decodeTitles(data, browsing);
        if (brazilSource(browsing))
            for (auto &item : page.list)
                item.plot = tr(item.plot.c_str());
    }
    logmsg("Tab " + to_string(tab) + " provider=" + names[browsing] + " cache=" + to_string(page.list.size()));
    requestPage({browsing, tab, 1, -1, brQuery()});
    if (brazilSource(browsing))
        lastBrRefresh = SDL_GetTicks();
    loading = true;
}
void episodes(int season = -1) {
    mode = EPISODES;
    which = 0;
    auto &t = page.list[pos];
    until = 0;
    Page copy;
    if (t.src == IT && (t.id == 4828 || t.id == 1955 || t.id == 8427))
        copy = parse(load(assets + to_string(t.id) + ".json"));
    if (season < 0 || copy.season == season)
        show = move(copy);
    else {
        show.episodes.clear();
        show.season = season;
    }
    requestPage({t.src, tab, 1, season, "", t});
    loading = true;
}
void receiveAnswers() {
    Result r;
    {
        Guard g(guardUI);
        if (answers.empty())
            return;
        r = move(answers.front());
        answers.pop_front();
    }
    if (!r.job.file.empty()) {
        remember(r.job.file, picture(r.content));
        return;
    }
    if (r.job.serial != serial)
        return;
    loading = false;
    if (r.code < 200 || r.code >= 300) {
        if (mode == CHOOSER)
            return;
        if ((mode == EPISODES && !show.episodes.empty()) ||
            (mode == BROWSE && !page.list.empty() && loadingPage == 1)) {
            toast(tr("Aggiornamento non riuscito. Elenco salvato"));
            return;
        }
        toast((r.code == 403   ? tr("Accesso rifiutato dal provider")
               : r.code == -60 ? tr("Certificato HTTPS non valido")
               : r.code == -6  ? tr("Host non trovato")
               : r.code == -28 ? tr("Connessione scaduta")
                               : tr("Provider non raggiungibile")) +
              string("  (") + to_string(r.code) + ")");
        return;
    }
    if (mode == EPISODES) {
        if (r.page.episodes.empty()) {
            toast(tr("Nessun episodio disponibile"));
            return;
        }
        show = move(r.page);
        which = min(which, int(show.episodes.size()) - 1);
    } else if (mode == BROWSE || mode == CHOOSER) {
        if (r.page.list.empty()) {
            toast(tr("Nessun risultato"));
            return;
        }
        if (superPaged()) {
            int keep = pg == loadingPage && !page.list.empty() ? page.list[pos].id : 0;
            pos = 0;
            pg = loadingPage;
            page = move(r.page);
            for (size_t i = 0; keep && i < page.list.size(); ++i)
                if (page.list[i].id == keep) pos = i;
            requested.clear();
            Guard g(guardUI);
            cancelArt = true;
            photos.clear();
        } else if (loadingPage > pg) {
            int old = page.list.size();
            for (auto &t : r.page.list)
                if (none_of(page.list.begin(), page.list.end(),
                            [&](Title &a) { return a.id == t.id && a.tv == t.tv; }))
                    page.list.push_back(move(t));
            if (int(page.list.size()) > old) {
                pg = loadingPage;
                pos = old;
            } else
                toast(tr("Fine elenco"));
        } else {
            int keep = page.list.empty() ? 0 : page.list[pos].id;
            page = move(r.page);
            pos = 0;
            for (size_t i = 0; i < page.list.size(); i++)
                if (page.list[i].id == keep)
                    pos = i;
        }
    }
}
void play() {
    auto t = page.list[pos];
    int e = 0;
    string title = t.name;
    if (mode == EPISODES) {
        auto &ep = show.episodes[which];
        e = ep.id;
        title += "   /   S" + to_string(show.season) + "  E" + to_string(ep.n);
    }
    back = mode;
    mode = PLAY;
    request("");
    loading = false;
    until = 0;
    {
        Guard g(guardUI);
        cancelArt = true;
        photos.clear();
        answers.clear();
    }
    requested.clear();
    player.item = t;
    player.scUrl = t.src <= EN ? config.addressFor(t.src) : "";
    player.seasonNo = back == EPISODES ? show.season : 0;
    player.episodeItem = back == EPISODES ? show.episodes[which] : Episode{};
    player.quality = qualityOptions[config.quality];
    player.showStats = config.stats;
    experimentalHEVC = config.hevc != 0;
    bufferGoal = reserveOptions[config.reserve] * 1000;
    player.start(t.id, e, title);
}
void navbar() {
    box(0, 0, 960, 62, ink);
    image(logo, 24, 10, 44, 44);
    text(76, 15, "Vita", 25, white, 1);
    text(76 + width("Vita", 25, 1), 15, "Flix", 25, aqua, 1);
    for (int i = 0; i < 5; i++) {
        if (!tabSupported(i))
            continue;
        int w = width(tabs[i], 16, 1);
        auto rect = tabRects[i];
        int x = rect.x + (rect.w - w) / 2;
        text(x, 21, tabs[i], 16, tab == i ? aqua : muted, 1);
        if (tab == i)
            box(x, 49, w, 3, aqua);
    }
    if (loading && !verify)
        box(235, 59, (SDL_GetTicks() / 8) % 470, 2, aqua);
    pill(656, 11, 132, 40, panel);
    text(722 - width(tr("Provider"), 15, 1) / 2, 21, tr("Provider"), 15, aqua, 1, 123);
    pill(796, 11, 146, 40, panel);
    text(869 - width(tr("Impostazioni"), 15, 1) / 2, 21, tr("Impostazioni"), 15, white, 1, 135);
}
int superDestination(SuperAction action) {
    int step = (action == SuperAction::NextPage) - (action == SuperAction::PrevPage);
    int block = (action == SuperAction::NextBlock) - (action == SuperAction::PrevBlock);
    return SuperPages{pg, page.pages}.change(step, block);
}
void superNavigate(SuperAction action) {
    if (action == SuperAction::None) return;
    if (action <= SuperAction::Drama) {
        if (tab != 2 || superGroup == int(action)) return;
        superGroup = int(action);
        openTab(tab);
        return;
    }
    if (loading || page.list.empty()) return;
    loadingPage = superDestination(action);
    if (loadingPage == pg) {
        toast(tr("Fine elenco"));
        return;
    }
    requestPage({browsing, tab, loadingPage, -1, brQuery()});
    loading = true;
}
void superToolbar() {
    SuperPages pages{pg, page.pages};
    auto centered = [](int mid, string s, int size, Col color) {
        text(mid - width(s, size, 1)/2, SuperButton::top + (SuperButton::height-size)/2 - 1,
             s, size, color, 1);
    };
    if (tab == 1)
        text(34, 326, tabs[1] + "    " + to_string(page.list.empty() ? 0 : pos+1) + "/" +
             to_string(page.list.size()), 18, white, 1);
    centered(520, tr("Pagina") + " " + pages.counter(false), 16, white);
    centered(796, tr("Blocco") + " " + pages.counter(true), 16, white);
    for (auto button : superButtons) {
        auto a = button.action;
        bool category = a <= SuperAction::Drama;
        if (category && tab != 2) continue;
        bool selected = category && int(a) == superGroup;
        bool enabled = category || (!loading && !page.list.empty() && superDestination(a) != pg);
        bool previous = a == SuperAction::PrevPage || a == SuperAction::PrevBlock;
        string title = a == SuperAction::Series ? tabs[2] : a == SuperAction::Anime ? "Animes" :
                       a == SuperAction::Drama ? "Doramas" : previous ? "<" : ">";
        pill(button.x, button.top, button.w, button.height, selected ? aqua : panel, 8);
        centered(button.x + button.w/2, title, category ? 15 : 24, selected ? ink : enabled ? aqua : muted);
    }
}
void browse() {
    navbar();
    if (page.list.empty()) {
        text(43, 150,
             tab == 4   ? tr("I tuoi preferiti")
             : tab == 3 ? tr("Cerca un titolo")
                        : tabs[tab],
             35, white, 1);
        text(43, 213,
             loading    ? tr("Caricamento...")
             : tab == 4 ? tr("Premi quadrato su un titolo per salvarlo.")
             : tab == 3 ? tr("Nessun titolo trovato. Premi triangolo per cercare.")
                        : tr("Premi SELECT per riprovare."),
              20, muted);
        if (superPaged()) superToolbar();
        return;
    }
    auto &t = page.list[pos];
    auto bg = poster(t, true);
    if (bg) {
        image(bg, 326, 62, 634, 300);
        fade(326, 62, 320, 300, false, 255, 0);
        fade(326, 257, 634, 105, true, 0, 255);
    } else if (auto p = poster(t)) {
        if (liveSource(browsing))
            image(p, 581, 102, 298, 167, false);
        else
            image(p, 490, 62, 470, 284);
        fade(490, 62, 153, 285, false, 255, 0);
        fade(490, 259, 470, 90, true, 0, 255);
    }
    text(34, 80, names[browsing] + "    /    " + labels[browsing] + "    /    0.6.7", 14, aqua, 1);
    string spec = string(liveSource(browsing) ? tr("TV in diretta")
                         : t.tv             ? tr("Serie TV")
                                            : tr("Film")) +
                  (t.date.empty() ? "" : "   /   " + t.date) + (t.sub ? "   /   SUB ITA" : "");
    if (!t.score.empty() && t.score != "0" && t.score != "0.0")
        spec += "   /   " + t.score + " / 10";
    int fs = 37;
    while (fs > 25 && width(t.name, fs, 1) > 506)
        fs--;
    text(32, 108 + (37 - fs) / 2, t.name, fs, white, 1, 525);
    text(34, 161, spec, 16, 0xc0cde0, 1);
    wrap(34, 192,
         t.plot.empty() ? (liveSource(browsing) ? names[browsing] : tr("Trama non disponibile")) : t.plot, 17,
         438, 3);
    pill(34, 270, 142, 40, aqua);
    text(46, 281, t.tv ? tr("X   Episodi") : tr("X   Guarda"), 16, ink, 1);
    pill(186, 270, 183, 40, panel);
    text(198, 281, saved(t) ? tr("QUAD.   Rimuovi") : tr("QUAD.   Preferiti"), 14, white, 1);
    if (superPaged())
        superToolbar();
    else {
        text(34, 326,
             brazilSource(browsing) && tab == 0
                 ? tr(brazilCategoryLabels[brCategory]) + "     " + tr("SELECT + frecce: categorie")
             : tab == 0 ? tr("In evidenza")
             : tab == 3 ? tr("Risultati") + " / " + queryText
                        : tabs[tab],
             19, white, 1, 740);
        string index = to_string(pos + 1) + "  /  " + to_string(page.list.size());
        text(926 - width(index, 16), 328, index, 16, muted);
    }
    int first = max(0, min(pos - 2, int(page.list.size()) - 8));
    for (int i = first; i < first + 8 && i < int(page.list.size()); i++) {
        auto &a = page.list[i];
        int x = 34 + (i - first) * 113, y = 365, w = 101, h = 143;
        if (i == pos)
            pill(x - 4, y - 4, w + 8, h + 8, aqua, 4);
        auto p = poster(a);
        if (p) {
            if (liveSource(browsing)) {
                box(x, y, w, h, panel);
                image(p, x + 7, y + 14, w - 14, 57, false);
                wrap(x + 6, y + 79, a.name, 13, w - 12, 3, white);
            } else
                image(p, x, y, w, h);
        } else {
            box(x, y, w, h, panel);
            wrap(x + 7, y + 24, a.name, 14, w - 13, 5, white);
        }
        if (i != pos)
            box(x, y, w, h, ink, 34);
    }
    text(34, 519, superPaged() ? tr("SELECT + sin/des   Pagina     SELECT + L/R   Blocco     Triangolo   Cerca") +
         (tab == 2 ? "     " + tr("SELECT + Triangolo: categorie") : "") :
         tr("L / R   Schede     Triangolo   Cerca     SELECT   Aggiorna     START   Impostazioni"),
         14, muted, 1, 908);
}
void episodeView() {
    auto &t = page.list[pos];
    auto bg = poster(t, true);
    if (bg) {
        image(bg, 0, 0, 960, 544);
        box(0, 0, 960, 544, ink, 175);
        fade(0, 0, 640, 544, false, 243, 0);
    }
    text(34, 33, names[browsing] + "    /    " + tr("Serie TV"), 15, aqua, 1);
    text(32, 76, t.name, 30, white, 1, 440);
    image(poster(t), 34, 139, 145, 215);
    if (!show.episodes.empty()) {
        auto &e = show.episodes[which];
        text(202, 144, tr("EPISODIO ") + to_string(e.n), 15, aqua, 1);
        wrap(202, 177, e.name, 20, 233, 3, white);
        wrap(34, 377, e.plot.empty() ? t.plot : e.plot, 16, 401, 4);
    }
    box(474, 0, 486, 544, ink, 237);
    text(501, 35, show.seasons.empty() ? tr("Episodi") : tr("Stagione ") + to_string(show.season), 24, white,
         1);
    if (show.seasons.size() > 1) {
        pill(741, 28, 84, 43, panel);
        pill(837, 28, 84, 43, panel);
        text(761, 39, "<  L", 17, aqua, 1);
        text(857, 39, "R  >", 17, aqua, 1);
    }
    if (show.episodes.empty())
        text(500, 112, loading ? tr("Caricamento episodi...") : tr("SELECT   Riprova"), 18, muted);
    int top = max(0, min(which - 3, int(show.episodes.size()) - 8));
    for (int i = top; i < top + 8 && i < int(show.episodes.size()); i++) {
        int y = 90 + 49 * (i - top);
        auto &e = show.episodes[i];
        bool on = i == which;
        pill(499, y, 430, 43, on ? aqua : panel);
        text(513, y + 11, to_string(e.n), 17, on ? ink : muted, 1);
        text(559, y + 11, e.name.empty() ? tr("Episodio ") + to_string(e.n) : e.name, 17, on ? ink : white, 1,
             354);
    }
    text(34, 494, tr("O   Indietro"), 17, white, 1);
    text(505, 494, tr("X   Riproduci"), 17, aqua, 1);
    if (loading)
        text(736, 494, tr("Aggiornamento..."), 15, muted);
}
const string keys = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -.'";
void keyboard() {
    navbar();
    text(50, 90, tr("Cerca film e serie"), 30, white, 1);
    pill(50, 150, 860, 55, panel);
    text(68, 163, queryText + "_", 22, aqua, 1);
    for (int i = 0; i < 40; i++) {
        int x = 50 + (i % 10) * 87, y = 226 + (i / 10) * 57;
        bool on = i == keypad;
        pill(x, y, 77, 47, on ? aqua : panel);
        text(x + (i == 36 ? 8 : 29), y + 11, i == 36 ? tr("Spazio") : keys.substr(i, 1), i == 36 ? 12 : 20,
             on ? ink : white, 1);
    }
    text(50, 468, tr("X   Scrivi        Quadrato   Cancella        O   Indietro"), 16, muted, 1);
    pill(732, 457, 175, 46, aqua);
    text(745, 468, tr("START   Cerca"), 16, ink, 1);
}
#include "picker.hpp"
#include "url_editor.hpp"
void input(unsigned k) {
    if (!k)
        return;
    bool x = k & SCE_CTRL_CROSS, o = k & SCE_CTRL_CIRCLE;
    int dx = !!(k & SCE_CTRL_RIGHT) - !!(k & SCE_CTRL_LEFT), dy = !!(k & SCE_CTRL_DOWN) - !!(k & SCE_CTRL_UP);
    int lr = !!(k & SCE_CTRL_RTRIGGER) - !!(k & SCE_CTRL_LTRIGGER);
    if (mode == CHOOSER) {
        pickerInput(k, dx, dy, lr, x, o);
        return;
    }
    if (mode == EDIT_URL) {
        urlInput(k, dx, dy, lr);
        return;
    }
    if (mode == SETTINGS) {
        if (o || (k & SCE_CTRL_START) || (optionRow == optionCount() && x)) {
            bool changed = config.provider != source;
            source = config.provider;
            if (!saveConfig())
                toast(tr("Errore di salvataggio"));
            mode = BROWSE;
            if (changed) {
                brCategory = 0;
                {
                    Guard g(guardUI);
                    cancelArt = true;
                    photos.clear();
                    answers.clear();
                }
                requested.clear();
                queryText.clear();
                show = {};
                configureTabs();
                openTab(0);
            } else if (loading)
                openTab(tab);
            return;
        }
        int n = optionCount() + 1;
        optionRow = (optionRow + dy + n) % n;
        if (urlRow(optionRow) && (x || dx))
            editUrl();
        else if (!optionRow && (dx || x))
            pickProvider();
        else if (dx || x)
            changeOption(dx ? dx : 1);
        return;
    }
    if (mode == BROWSE && (k & SCE_CTRL_LTRIGGER) && (k & SCE_CTRL_RTRIGGER)) {
        pickProvider();
        return;
    }
    if (mode == BROWSE && o && tab == 0) {
        pickProvider();
        return;
    }
    if (mode == BROWSE && (k & SCE_CTRL_START)) {
        mode = SETTINGS;
        optionRow = 0;
        until = 0;
        request("");
        return;
    }
    if (mode == PLAY) {
        if (player.pendingSource >= 0 && !o) return;
        if (k & SCE_CTRL_SELECT) {
            player.menu = player.menu == Player::Hidden ? Player::Options : Player::Hidden;
            player.menuRow = 0;
            player.hud = SDL_GetTicks() + 2200;
            return;
        }
        if (player.menu != Player::Hidden) {
            int count = player.menuCount();
            if (o) player.menuBack();
            else if (dy && count) player.menuRow = (player.menuRow + dy + count) % count;
            else if (x) player.menuSelect();
            return;
        }
        if (o) {
            player.end();
            mode = back;
            return;
        }
        if (x || k & SCE_CTRL_START) {
            if (player.finished()) {
                player.end();
                mode = back;
                play();
            } else
                player.toggle();
        }
        if (dx)
            player.jump(dx * 30000);
        if (dy || lr)
            player.hud = SDL_GetTicks() + 2500;
        return;
    }
    if (mode == EPISODES) {
        if (o) {
            request("");
            loading = false;
            mode = BROWSE;
            return;
        }
        if (k & SCE_CTRL_SELECT) {
            episodes(show.seasons.empty() ? -1 : show.season);
            return;
        }
        if ((lr || dx) && !show.seasons.empty()) {
            int i = find(show.seasons.begin(), show.seasons.end(), show.season) - show.seasons.begin();
            i = max(0, min(i + (lr ? lr : dx), int(show.seasons.size()) - 1));
            episodes(show.seasons[i]);
            return;
        }
        if (show.episodes.empty())
            return;
        which = max(0, min(which + dy, int(show.episodes.size()) - 1));
        if (x)
            play();
        return;
    }
    if (mode == BROWSE && superPaged() && (k & SCE_CTRL_SELECT) && (dx || lr || (k & SCE_CTRL_TRIANGLE))) {
        if ((k & SCE_CTRL_TRIANGLE) && tab == 2)
            superNavigate(SuperAction((superGroup + 1) % 3));
        else if (dx || lr)
            superNavigate(lr < 0 ? SuperAction::PrevBlock : lr > 0 ? SuperAction::NextBlock :
                          dx < 0 ? SuperAction::PrevPage : SuperAction::NextPage);
        return;
    }
    if (mode == BROWSE && brazilSource(browsing) && tab == 0 && dx && (k & SCE_CTRL_SELECT)) {
        brCategory = (brCategory + brazilCategoryCount + dx) % brazilCategoryCount;
        openTab(tab);
        return;
    }
    if (lr) {
        int dest = tab + lr;
        while (!tabSupported((dest + 5) % 5))
            dest += lr;
        openTab(dest);
        return;
    }
    if (mode == SEARCH) {
        if (o) {
            openTab(tab == 3 ? 0 : tab);
            return;
        }
        keypad = (keypad + dx + 10 * dy + 40) % 40;
        if (x && queryText.size() < 48)
            queryText += keys[keypad];
        if ((k & SCE_CTRL_SQUARE) && !queryText.empty())
            queryText.pop_back();
        if (k & SCE_CTRL_TRIANGLE)
            queryText.clear();
        if ((k & SCE_CTRL_START) && !queryText.empty())
            openTab(3);
        return;
    }
    if ((k & SCE_CTRL_TRIANGLE) || (o && tab == 3)) {
        mode = SEARCH;
        request("");
        loading = false;
        return;
    }
    if (o && tab) {
        openTab(0);
        return;
    }
    if (k & SCE_CTRL_SELECT) {
        if (superPaged() && !page.list.empty()) return;
        requested.clear();
        openTab(tab);
        return;
    }
    if (page.list.empty())
        return;
    int next = pos + dx + 8 * dy;
    if (browsing != SUPERFLIX && next >= int(page.list.size()) && (tab > 0 || liveSource(browsing)) && tab < 4 && !loading &&
        pg < (liveSource(browsing) ? 120 : 20)) {
        loadingPage = pg + 1;
        requestPage({browsing, tab, loadingPage, -1, brQuery()});
        loading = true;
    }
    pos = max(0, min(next, int(page.list.size()) - 1));
    if (k & SCE_CTRL_SQUARE) {
        favorite(page.list[pos]);
        return;
    }
    if (x) {

        if (page.list[pos].tv)
            episodes();
        else
            play();
    }
}
#include "touch.hpp"
int main(int argc, char **argv) {
    sceIoMkdir("ux0:data", 0777);
    sceIoMkdir("ux0:data/streamflix", 0777);
    if (auto f = fopen((save + "vita.log").c_str(), "w"))
        fclose(f);
    logmsg("Avvio 0.6.7 VitaFlix PT-BR");
    scePowerSetArmClockFrequency(444);
    sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
    SceNetInitParam np{malloc(2 << 20), 2 << 20, 0};
    int net = sceNetInit(&np);
    int ctl = sceNetCtlInit();
    logmsg("Rete " + to_string(net) + " / " + to_string(ctl));
    curl_global_init(CURL_GLOBAL_DEFAULT);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) < 0) {
        logmsg(SDL_GetError());
        return 2;
    }
    auto window = SDL_CreateWindow("VitaFlix", 0, 0, 960, 544, SDL_WINDOW_SHOWN);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        logmsg(SDL_GetError());
        return 3;
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    guardUI.init();
    fonts[0].init("Regular");
    fonts[1].init("Bold");
    logo = picture(load(assets + "icon.png"));
    systemLocale();
    tabs[1] = tr("Film");
    tabs[3] = tr("Cerca");
    tabs[4] = tr("Preferiti");
    hasLocalList = !brParse(brRead(brPath("iptv.m3u")), BR_CUSTOM).empty();
    loadConfig();
    source = config.provider;
    loadStars();
#ifdef UI_TEST
    verify = true;
    source = config.provider = defaultProvider();
#endif
    configureTabs();
    logmsg("Locale " + systemCode() + " provider " + names[source]);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    openTab(0);
    logmsg("Home " + to_string(page.list.size()));
    if (firstChoice)
        pickProvider();
    auto netThread = launch(network, nullptr, "catalogo");
    auto imgThread = launch(network, (void *)1, "copertine");
    unsigned prev = 0, repeat = 0, tick = 0;
    bool selectTap = false;
    while (!exiting) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev))
            if (ev.type == SDL_QUIT)
                exiting = true;
        SceCtrlData pad{};
        sceCtrlPeekBufferPositive(0, &pad, 1);
        unsigned now = SDL_GetTicks(), press = pad.buttons & ~prev;
        prev = pad.buttons;
        if (press)
            repeat = now + 380;
        else if (now >= repeat) {
            press = prev & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT | SCE_CTRL_UP | SCE_CTRL_DOWN);
            repeat = now + 135;
        }
        // Defer a single SELECT until release so PSVshell shortcuts never
        // refresh the catalogue or open the playback menu.
        if (pad.buttons & SCE_CTRL_SELECT) {
            if (press & SCE_CTRL_SELECT) selectTap = true;
            press &= ~SCE_CTRL_SELECT;
            if (pad.buttons & (SCE_CTRL_UP | SCE_CTRL_DOWN)) {
                selectTap = false;
                press = 0;
            } else if (press) {
                selectTap = false;
                press |= SCE_CTRL_SELECT;
            }
        } else if (selectTap) {
            selectTap = false;
            press |= SCE_CTRL_SELECT;
        }
        input(press);
        pollTouch();
        if (mode == PLAY) {
            if (!player.paused && now >= tick) {
                sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
                tick = now + 1000;
            }
            player.pace(player.draw());
            continue;
        }
        receiveAnswers();
        if (mode == BROWSE && brazilSource(browsing) && tab == 0 && !loading && pg == 1 &&
            now >= lastBrRefresh && now - lastBrRefresh >= 15u * 60u * 1000u) {
            lastBrRefresh = now;
            requestPage({browsing, tab, 1, -1, brQuery()});
            loading = true;
        }
        SDL_SetRenderDrawColor(renderer, 9, 13, 20, 255);
        SDL_RenderClear(renderer);
        if (mode == CHOOSER)
            pickerView();
        else if (mode == BROWSE)
            browse();
        else if (mode == EPISODES)
            episodeView();
        else if (mode == SETTINGS)
            optionsView();
        else if (mode == EDIT_URL)
            urlView();
        else
            keyboard();
        if (until > now) {
            int size = width(notice, 16, 1);
            pill(460 - size / 2, 459, size + 40, 43, panel);
            text(480 - size / 2, 470, notice, 16, aqua, 1);
        }
#ifdef UI_TEST
        static int frames = 0;
        if (uiLanguage == PT_BR && frames >= 29 && frames < 43) {
            box(0, 0, 960, 544, ink);
            if (frames < 32) player.drawMenu();
            else {
                player.captionText = player.captions.at(2000);
                if (!player.captionText.empty()) player.drawCaption(false);
            }
        }
#endif
        SDL_RenderPresent(renderer);
        sceGxmDisplayQueueFinish();
#ifdef UI_TEST
        frames++;
        if (frames == 5) {
            if (mode != CHOOSER)
                pickProvider();
        }
        if (frames == 8) {
            shot(1);
            int orig = source;
            input(SCE_CTRL_SQUARE);
            stars.clear();
            loadStars();
            setFilter(1);
            logmsg("Star count " + to_string(choices.size()));
            if (!choices.empty())
                input(SCE_CTRL_SQUARE);
            touchAction(91, 113, 0, 0);
            logmsg("Sources " + to_string(choices.size()));
        }
        if (frames == 12) {
            shot(2);
            input(SCE_CTRL_CROSS);
            int saved = source;
            config.provider = -1;
            loadConfig();
            logmsg("Selected " + names[saved] + " persisted=" + to_string(config.provider == saved));
            loading = false;
        }
        if (frames == 16) {
            shot(3);
            touchAction(857, 27, 0, 0);
        }
#include "ui_checks.inc"
#endif
        sleepMS(8);
    }
    exiting = true;
    cancelPage = true;
    cancelArt = true;
    if (mode == PLAY)
        player.end();
    join(netThread);
    join(imgThread);
    guardUI.destroy();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    if (appUtilOwned)
        sceAppUtilShutdown();
    curl_global_cleanup();
    if (!ctl)
        sceNetCtlTerm();
    if (!net)
        sceNetTerm();
    free(np.memory);
    return 0;
}
