#pragma once
// Convert a single front-panel gesture to the same actions used by the pad.
void touchAction(int x, int y, int dx, int dy) {
    bool swipe = abs(dx) > 55 || abs(dy) > 52;
    if (mode == CHOOSER) {
        pickerTap(x, y, dx, dy);
        return;
    }
    if (mode == EDIT_URL) {
        if (!swipe)
            urlTap(x, y);
        return;
    }
    if (mode == SETTINGS) {
        if (y >= 468) {
            input(SCE_CTRL_START);
            return;
        }
        int row = (y - optionsTop) / optionStep();
        if (x >= 34 && x < 926 && y >= optionsTop && row < optionCount() &&
            (y - optionsTop) % optionStep() < optionStep() - 8) {
            optionRow = row;
            if (!row || urlRow(row)) {
                if (!swipe)
                    input(SCE_CTRL_CROSS);
                return;
            }
            changeOption(swipe ? (dx > 0 ? 1 : -1) : (x < 500 ? -1 : 1));
        }
        return;
    }
    if (mode == PLAY) {
        if (player.menu != Player::Hidden) {
            if (swipe) {
                if (abs(dy) > abs(dx)) input(dy < 0 ? SCE_CTRL_DOWN : SCE_CTRL_UP);
                return;
            }
            int n = player.menuCount();
            int row = (y - Player::menuY) / Player::rowH;
            if (x < Player::menuX || x >= Player::menuX + Player::menuW ||
                y < Player::menuY - 63 || y >= Player::menuY + clamp(n, 1, Player::rowsShown) * Player::rowH)
                input(SCE_CTRL_CIRCLE);
            else if (y >= Player::menuY && row < Player::rowsShown && player.menuFirst() + row < n) {
                player.menuRow = player.menuFirst() + row;
                input(SCE_CTRL_CROSS);
            }
            return;
        }
        if (player.pendingSource >= 0) return;
        if (swipe) {
            if (abs(dx) > abs(dy))
                player.jump(dx > 0 ? 30000 : -30000);
            return;
        }
        if (player.visible) {
            if (y >= 493) {
                if (x > 756)
                    input(SCE_CTRL_CIRCLE);
                else if (x >= 472)
                    input(SCE_CTRL_SELECT);
                else if (x >= 174)
                    player.jump(x < 319 ? -30000 : 30000);
                else
                    input(SCE_CTRL_CROSS);
                return;
            }
            if (y >= 454 && player.duration > 0) {
                player.jump(int(int64_t(max(0, min(900, x - 30))) * player.duration.load() / 900) -
                            player.clock);
                return;
            }
        }
        if (y >= 160 && y <= 385 && x > 286 && x < 674)
            input(SCE_CTRL_CROSS);
        else
            player.hud = SDL_GetTicks() + 3500;
        return;
    }
    if (mode == EPISODES) {
        if (swipe) {
            if (abs(dx) > abs(dy))
                input(dx < 0 ? SCE_CTRL_RTRIGGER : SCE_CTRL_LTRIGGER);
            else
                which = max(0, min(which - dy / 45, int(show.episodes.size()) - 1));
            return;
        }
        if (y > 476) {
            input(x < 471 ? SCE_CTRL_CIRCLE : SCE_CTRL_CROSS);
            return;
        }
        if (x < 479) {
            if (y < 100)
                input(SCE_CTRL_CIRCLE);
            return;
        }
        if (y < 84) {
            if (x > 730)
                input(x < 833 ? SCE_CTRL_LTRIGGER : SCE_CTRL_RTRIGGER);
            return;
        }
        if (show.episodes.empty()) {
            input(SCE_CTRL_SELECT);
            return;
        }
        if (y < 90)
            return;
        int top = max(0, min(which - 3, int(show.episodes.size()) - 8));
        int i = top + (y - 90) / 49;
        if (i < int(show.episodes.size())) {
            which = i;
            input(SCE_CTRL_CROSS);
        }
        return;
    }
    if (!swipe && y < 65) {
        if (x >= 650 && x < 793) {
            if (mode == SEARCH)
                input(SCE_CTRL_CIRCLE);
            pickProvider();
            return;
        }
        if (x >= 793) {
            if (mode == SEARCH)
                input(SCE_CTRL_CIRCLE);
            input(SCE_CTRL_START);
            return;
        }
        if (x < 188) {
            openTab(0);
            return;
        }
        for (int i = 0; i < 5; i++) {
            auto rect = tabRects[i];
            if (x >= rect.x && x < rect.x + rect.w) {
                if (i == 3) {
                    request("");
                    loading = false;
                    mode = SEARCH;
                } else
                    openTab(i);
                return;
            }
        }
        return;
    }
    if (mode == SEARCH) {
        if (x >= 50 && x < 920 && y >= 226 && y < 454) {
            keypad = (y - 226) / 57 * 10 + (x - 50) / 87;
            input(SCE_CTRL_CROSS);
        } else if (y >= 455)
            input(x >= 690 ? SCE_CTRL_START : x > 375 ? SCE_CTRL_CIRCLE : SCE_CTRL_SQUARE);
        else if (y >= 146 && y < 212)
            input(SCE_CTRL_SQUARE);
        return;
    }
    if (swipe) {
        input(abs(dx) > abs(dy) ? (dx < 0 ? SCE_CTRL_DOWN : SCE_CTRL_UP)
                                : (dy < 0 ? SCE_CTRL_RTRIGGER : SCE_CTRL_LTRIGGER));
        return;
    }
    if (superPaged() && y >= SuperButton::top && y < SuperButton::top + SuperButton::height) {
        superNavigate(superHit(x, y, tab == 2));
        return;
    }
    if (superPaged() && y >= 514) return;
    if (brazilSource(browsing) && tab == 0 && y >= 315 && y < 355) {
        input(SCE_CTRL_SELECT | (x < 350 ? SCE_CTRL_LEFT : SCE_CTRL_RIGHT));
        return;
    }
    if (page.list.empty()) {
        input(tab == 3 ? SCE_CTRL_TRIANGLE : SCE_CTRL_SELECT);
        return;
    }
    if (y >= 355 && y < 514 && x >= 31 && x < 935) {
        int first = max(0, min(pos - 2, int(page.list.size()) - 8));
        int i = first + (x - 31) / 113;
        if (i < int(page.list.size()))
            pos = i;
        return;
    }
    if (y >= 256 && y < 322 && x < 382)
        input(x < 180 ? SCE_CTRL_CROSS : SCE_CTRL_SQUARE);
    else if (y >= 514)
        input(x > 630   ? SCE_CTRL_START
              : x > 375 ? SCE_CTRL_SELECT
              : x > 163 ? SCE_CTRL_TRIANGLE
                        : SCE_CTRL_RTRIGGER);
}
void pollTouch() {
    static bool down = false;
    static int sx, sy, x, y;
    static Mode began;
    SceTouchData now{};
    if (!config.touch && mode != SETTINGS && mode != CHOOSER && mode != EDIT_URL) {
        down = false;
        return;
    }
    if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &now, 1) < 1)
        return;
    if (now.reportNum) {
        x = now.report[0].x / 2;
        y = now.report[0].y / 2;
        if (!down) {
            down = true;
            began = mode;
            sx = x;
            sy = y;
        }
    } else if (down) {
        down = false;
        if (mode == began)
            touchAction(x, y, x - sx, y - sy);
    }
}
