auto check = [](bool ok, const string &what) { logmsg(string(ok ? "PASS " : "FAIL ") + what); };
if (frames == 20) {
    input(SCE_CTRL_DOWN);
    check(mode == SETTINGS && optionRow == 1 && optionId(1) == (source <= EN ? 6 : 1), "settings selection");
}
if (frames == 23) {
    shot(4);
    if (source > EN) {
        auto q = config.quality;
        input(SCE_CTRL_CROSS);
        check(mode == SETTINGS && optionCount() == 6 && config.quality != q, "isolated URL control");
        if (uiLanguage == PT_BR) {
            check(source == BR_ALL && tr("Home") == "Início", "Portuguese locale and aggregate");
            input(SCE_CTRL_CIRCLE);
            input(SCE_CTRL_SELECT | SCE_CTRL_RIGHT);
            check(brCategory == 1 && brQuery() == "@movies", "Brazil categories");
            input(SCE_CTRL_SELECT | SCE_CTRL_LEFT);
            check(brCategory == 0, "reset category");
        }
        exiting = true;
    } else {
        input(SCE_CTRL_CROSS);
        check(mode == EDIT_URL && draft.url.empty(), "empty editor via X");
    }
}
auto typeUrl = [](const string &value) {
    for (char c : value) {
        int n = domainKeys.find(c);
        touchAction(urlX + n % 10 * keyStep + 25, urlY + n / 10 * keyHeight + 20, 0, 0);
    }
};
if (frames == 27) {
    shot(5);
    input(SCE_CTRL_CROSS);
    input(SCE_CTRL_CIRCLE);
    check(mode == SETTINGS && config.addressFor(source).empty(), "cancel preserves original");
    touchAction(680, 187, 0, 0);
    check(mode == EDIT_URL && draft.url.empty(), "open via touch");
    typeUrl("https://bad");
    input(SCE_CTRL_START);
    check(mode == EDIT_URL && !draft.error.empty() && config.addressFor(source).empty(), "invalid URL rejected");
    touchAction(520, 465, 0, 0);
    typeUrl(scAddresses[1]);
    input(SCE_CTRL_LTRIGGER);
    input(SCE_CTRL_SQUARE);
    typeUrl("e");
    input(SCE_CTRL_RTRIGGER);
    check(draft.url == scAddresses[1] && draft.cursor == draft.url.size(), "full URL typed and edited");
}
if (frames == 31) {
    shot(6);
    touchAction(762, 470, 0, 0);
    check(mode == BROWSE && config.addressFor(source) == scAddresses[1] && tab == 0 && loading, "save and reload home");
    config.addressFor(source).clear();
    loadConfig();
    check(config.addressFor(source) == scAddresses[1] && !firstChoice, "saved second domain");
    input(SCE_CTRL_START);
    input(SCE_CTRL_DOWN);
}
if (frames == 35) {
    shot(7);
    input(SCE_CTRL_CROSS);
    input(SCE_CTRL_TRIANGLE);
    check(draft.url == scAddresses[0], "first preset via triangle");
    input(SCE_CTRL_TRIANGLE);
    check(draft.url == scAddresses[1], "second preset via triangle");
    touchAction(210, 181, 0, 0);
    check(draft.url == scAddresses[0], "preset via touch");
    input(SCE_CTRL_START);
    loadConfig();
    check(mode == BROWSE && config.addressFor(source) == scAddresses[0], "first saved via START");
    input(SCE_CTRL_START);
    config.quality = 1;
    touchAction(880, 245, 0, 0);
    input(SCE_CTRL_START);
    loadConfig();
    check(config.quality == 2 && config.addressFor(source) == scAddresses[0], "544p and URL persisted");
    if (source == EN) {
        check(config.itUrl.empty() && config.enUrl == scAddresses[0], "independent EN preference");
        config.itUrl = "https://example.org/";
        check(saveConfig(), "save both addresses");
        config = {};
        loadConfig();
        check(config.itUrl == "https://example.org/" && config.enUrl == scAddresses[0] &&
              config.provider == EN, "separate EN and IT addresses restored");
        check(writeText(optionsPath,
                        "{\"provider\":1,\"console\":\"en\",\"quality\":1,\"scItUrl\":\"https://example.org/\"}"),
              "0.2 fixture");
        loadConfig();
        check(config.itUrl == "https://example.org/" && config.enUrl.empty() &&
              config.quality == 1 && config.provider == EN, "0.2 migration");
    } else {
        check(writeText(optionsPath,
                        "{\"provider\":0,\"console\":\"it\",\"quality\":1,\"scItHost\":\"example.org\"}"),
              "legacy fixture");
        loadConfig();
        check(config.itUrl == "https://example.org/" && config.quality == 1, "legacy preferences migrated");
    }
    if (source == EN) {
        pickProvider();
        check(choices.size() == 5 && filters[filterIdx] == EN, "English group contains five providers");
        populate(US_SCREEN);
        selectProvider();
        check(source == US_SCREEN && page.list.size() == 8 && !tabSupported(1) && liveSource(source),
              "US channels loaded");
    } else {
        exiting = true;
    }
}
if (frames == 39) {
    shot(8);
    pickProvider();
    populate(NASA);
    selectProvider();
    check(source == NASA && !page.list.empty() && tabSupported(1) && !liveSource(source),
          "NASA+ home loaded");
    openTab(2);
    check(page.list.size() == 25 && page.list[0].tv && page.list[0].src == NASA, "NASA+ series loaded");
}
if (frames == 43) {
    shot(9);
    openTab(1);
    check(page.list.size() == 59 && !page.list[0].tv, "NASA+ films loaded");
    exiting = true;
}
