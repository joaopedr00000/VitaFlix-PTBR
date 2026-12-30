#pragma once
#include "common.hpp"
#include <webp/decode.h>
#include "stb_image.h"
SDL_Renderer *renderer;
using Col = unsigned;
const Col ink = 0x090d14, muted = 0x9facbe, white = 0xf5f8fc, aqua = 0x55e3c5, panel = 0x18202d;
void box(int x, int y, int w, int h, Col c, int a = 255) {
    SDL_SetRenderDrawColor(renderer, c >> 16, c >> 8, c, a);
    SDL_Rect r{x, y, w, h};
    SDL_RenderFillRect(renderer, &r);
}
void pill(int x, int y, int w, int h, Col c, int radius = 6) {
    box(x + radius, y, w - radius * 2, h, c);
    for (int i = 0; i < radius; i++) {
        int j = radius - int(sqrt(radius * radius - (radius - 1 - i) * (radius - 1 - i)));
        box(x + i, y + j, 1, h - 2 * j, c);
        box(x + w - 1 - i, y + j, 1, h - 2 * j, c);
    }
}
void image(SDL_Texture *t, int x, int y, int w, int h, bool crop = true) {
    if (!t)
        return;
    SDL_Rect r{x, y, w, h};
    if (!crop) {
        SDL_RenderCopy(renderer, t, nullptr, &r);
        return;
    }
    int a, b;
    SDL_QueryTexture(t, nullptr, nullptr, &a, &b);
    SDL_Rect s{0, 0, a, b};
    if (crop && a * h > b * w) {
        s.w = b * w / h;
        s.x = (a - s.w) / 2;
    }
    if (crop && a * h < b * w) {
        s.h = a * h / w;
        s.y = (b - s.h) / 2;
    }
    SDL_RenderCopy(renderer, t, &s, &r);
}
SDL_Texture *texture(const void *p, int w, int h) {
    auto t = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (t) {
        SDL_UpdateTexture(t, nullptr, p, w * 4);
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    }
    return t;
}
SDL_Texture *picture(const string &s) {
    if (s.empty())
        return nullptr;
    int w, h, n;
    auto p = (const uint8_t *)s.data();
    bool web = WebPGetInfo(p, s.size(), &w, &h);
    if (!web && (!stbi_info_from_memory(p, s.size(), &w, &h, &n) || w > 2048 || h > 2048 || w < 1 || h < 1))
        return nullptr;
    if (web && (w > 3000 || h > 2400 || w < 1 || h < 1))
        return nullptr;
    if (web && (w > 800 || h > 510)) {
        WebPDecoderConfig cfg{};
        if (!WebPInitDecoderConfig(&cfg))
            return nullptr;
        cfg.options.use_scaling = 1;
        cfg.options.no_fancy_upsampling = 1;
        double ratio = w > h ? min(800.0 / w, 510.0 / h) : min(228.0 / w, 340.0 / h);
        cfg.options.scaled_width = max(1, int(w * ratio));
        cfg.options.scaled_height = max(1, int(h * ratio));
        cfg.output.colorspace = MODE_RGBA;
        SDL_Texture *out = nullptr;
        if (WebPDecode(p, s.size(), &cfg) == VP8_STATUS_OK)
            out = texture(cfg.output.u.RGBA.rgba, cfg.output.width, cfg.output.height);
        WebPFreeDecBuffer(&cfg.output);
        return out;
    }
    auto pix = web ? WebPDecodeRGBA(p, s.size(), &w, &h) : stbi_load_from_memory(p, s.size(), &w, &h, &n, 4);
    if (!pix)
        return nullptr;
    auto t = texture(pix, w, h);
    if (web)
        WebPFree(pix);
    else
        stbi_image_free(pix);
    return t;
}
struct Font {
    SDL_Texture *t = nullptr;
    uint8_t width[224];
    void init(string name) {
        auto s = load(assets + name + ".bin");
        if (s.size() != 516320)
            return;
        memcpy(width, s.data(), 224);
        vector<unsigned> pixels(s.size() - 224);
        for (unsigned i = 0; i < pixels.size(); i++)
            pixels[i] = 0x00ffffffu | ((unsigned)(uint8_t)s[i + 224] << 24);
        t = texture(pixels.data(), 768, 672);
    }
} fonts[2];
int glyph(const string &s, size_t &i) {
    unsigned c = (uint8_t)s[i++];
    if (c >= 192 && c <= 197 && i < s.size()) {
        c = ((c & 31) << 6) | ((uint8_t)s[i++] & 63);
        // The bitmap font lacks these letters in Turkish series titles.
        if (c == u'ş' || c == u'Ş') c = c == u'ş' ? 's' : 'S';
        if (c == u'ğ' || c == u'Ğ') c = c == u'ğ' ? 'g' : 'G';
        if (c == u'ı' || c == u'İ') c = c == u'ı' ? 'i' : 'I';
        if (c > 255) {
            const u16string extra = u"ĄąĆćĘęŁłŃńŚśŹźŻżŒœ";
            auto k = extra.find(c);
            c = k == u16string::npos ? ' ' : 127 + k;
        }
    } else if (c >= 128) {
        while (i < s.size() && (s[i] & 192) == 128)
            i++;
        c = ' ';
    }
    return c < 32 ? 0 : c - 32;
}
int width(const string &s, int size, int b = 0) {
    int w = 0;
    for (size_t i = 0; i < s.size();)
        w += fonts[b].width[glyph(s, i)];
    return w * size / 34;
}
void text(int x, int y, const string &s, int size, Col c = white, int b = 0, int limit = 920) {
    auto &f = fonts[b];
    if (!f.t)
        return;
    SDL_SetTextureColorMod(f.t, c >> 16, c >> 8, c);
    int dx = 0;
    bool cut = width(s, size, b) > limit;
    for (size_t i = 0; i < s.size();) {
        int g = glyph(s, i), w = f.width[g];
        if (cut && (dx + w) * size / 34 > limit - size) {
            text(x + dx * size / 34, y, "...", size, c, b, 100);
            break;
        }
        if (g) {
            SDL_Rect a{g % 16 * 48, g / 16 * 48, min(48, w + 6), 48},
                r{x + (dx - 3) * size / 34, y - size * 6 / 34, max(1, (w + 6) * size / 34), 48 * size / 34};
            SDL_RenderCopy(renderer, f.t, &a, &r);
        }
        dx += w;
    }
}
void wrap(int x, int y, string s, int sz, int lim, int lines, Col c = 0xd6dce5) {
    while (lines-- > 0 && !s.empty()) {
        auto i = s.find(' ');
        if (lines == 0 || i == string::npos || width(s, sz) <= lim) {
            text(x, y, s, sz, c, 0, lim);
            break;
        }
        while (true) {
            auto n = s.find(' ', i + 1);
            if (n == string::npos || width(s.substr(0, n), sz) > lim)
                break;
            i = n;
        }
        text(x, y, s.substr(0, i), sz, c, 0, lim);
        s.erase(0, i + 1);
        y += sz + 6;
    }
}
void fade(int x, int y, int w, int h, bool vertical, int from, int to) {
    int n = vertical ? h : w;
    for (int i = 0; i < n; i += 3) {
        int a = from + (to - from) * i / n;
        if (vertical)
            box(x, y + i, w, 3, ink, a);
        else
            box(x + i, y, 3, h, ink, a);
    }
}
struct Job {
    int serial;
    string url, file;
    Feed feed;
};
struct Result {
    Job job;
    Page page;
    string content;
    int code = 0;
};
Mutex guardUI;
atomic<bool> exiting{false}, cancelArt{false}, cancelPage{false};
deque<Job> tasks, photos;
deque<Result> answers;
int serial = 0;
int network(void *ptr) {
    bool art = ptr;
    Client cli;
    deque<Job> &jobs = art ? photos : tasks;
    auto &cancel = art ? cancelArt : cancelPage;
    while (!exiting) {
        Job j{};
        {
            Guard g(guardUI);
            if (jobs.size() && answers.size() < 5) {
                j = move(jobs.front());
                jobs.pop_front();
                cancel = false;
            }
        }
        if (j.url.empty()) {
            sleepMS(40);
            continue;
        }
        Result r{};
        r.job = j;
        if (!art) {
            Client pageClient(codes[j.feed.src]);
            r.page = fetch(pageClient, j.feed, &cancel, r.code);
        } else {
            auto rep = cli.get(j.url, &cancel);
            r.code = rep.err ? -rep.err : rep.status;
            r.content = move(rep.data);
        }
        if (cancel || exiting)
            continue;
        if (!art) {
            logmsg("Catalogo HTTP/curl " + to_string(r.code) + " titoli " + to_string(r.page.list.size()) +
                   " episodi " + to_string(r.page.episodes.size()));
        }
        {
            Guard g(guardUI);
            answers.push_back(move(r));
        }
    }
    return 0;
}
int request(string url, Feed feed = {}) {
    Guard g(guardUI);
    tasks.clear();
    cancelPage = true;
    serial++;
    if (!url.empty() && !verify)
        tasks.push_back({serial, url, {}, move(feed)});
    return serial;
}
struct Tex {
    SDL_Texture *t;
    int stamp;
};
map<string, Tex> cache;
set<string> requested;
int stamp = 0;
void remember(string k, SDL_Texture *t) {
    if (!t)
        return;
    if (cache.count(k)) {
        SDL_DestroyTexture(t);
        return;
    }
    if (cache.size() >= 14) {
        auto it = min_element(cache.begin(), cache.end(),
                              [](auto &a, auto &b) { return a.second.stamp < b.second.stamp; });
        SDL_DestroyTexture(it->second.t);
        requested.erase(it->first);
        cache.erase(it);
    }
    cache[k] = {t, ++stamp};
}
SDL_Texture *poster(const Title &t, bool large = false) {
    auto k =
        (t.src > EN ? prefix(t.src) + (t.tv ? "s" : "f") : string()) + to_string(t.id) + (large ? "b" : "p");
    auto it = cache.find(k);
    if (it != cache.end()) {
        it->second.stamp = ++stamp;
        return it->second.t;
    }
    if (!requested.insert(k).second)
        return nullptr;
    auto local = t.src <= EN ? picture(load(assets + "covers/" + k + ".jpg")) : nullptr;
    if (local) {
        remember(k, local);
        return local;
    }
    string url = large ? t.hero : t.poster;
    if (!verify && url.rfind("https://", 0) == 0) {
        Guard g(guardUI);
        if (photos.size() >= 12) {
            requested.erase(photos.back().file);
            photos.pop_back();
        }
        if (large)
            photos.push_front({0, url, k});
        else
            photos.push_back({0, url, k});
    }
    return nullptr;
}
void shot(int idx) {
    string path = save + "frame-" + to_string(idx) + ".bmp";
    auto p = SDL_CreateRGBSurfaceWithFormat(0, 960, 544, 32, SDL_PIXELFORMAT_ABGR8888);
    if (p && SDL_RenderReadPixels(renderer, nullptr, p->format->format, p->pixels, p->pitch) == 0)
        SDL_SaveBMP(p, path.c_str());
    if (p)
        SDL_FreeSurface(p);
}
