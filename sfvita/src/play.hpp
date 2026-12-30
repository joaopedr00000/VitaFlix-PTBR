#pragma once
#include "ui.hpp"
#include "output.hpp"
#include "captions.hpp"
#include <psp2/display.h>
// Single producer and single consumer. Slots stay allocated across frames,
// so the hardware writes straight into the display queue.
struct Player {
    static constexpr int N = 42;
    Frame frames[N];
    int ringSize = N; // Fixed before the first frame is published.
    atomic<unsigned> produced{0}, consumed{0};
    AudioSink sound;
    Thread worker = nullptr;
    SDL_Texture *tex = nullptr;
    SDL_Texture *surfaces[2] = {};
    unsigned surface = 0;
    // Work in display refresh intervals. The audio master only corrects slow
    // drift, instead of advancing the picture on every PCM block boundary.
    double videoMs = 0, period = 1000. / 59.94, drift = 0;
    int lastBlank = -1;
    bool armAudio = false;
    void resetView() {
        sceGxmDisplayQueueFinish();
        for (auto &t : surfaces) {
            if (t)
                SDL_DestroyTexture(t);
            t = nullptr;
        }
        tex = nullptr;
        surface = 0;
    }
    void pace(bool painted) {
        if (painted) {
            SDL_RenderPresent(renderer);
            // The Vita SDL callback already waits for VBlank. Drain it before
            // recycling a surface. A second wait here would halve the refresh.
            sceGxmDisplayQueueFinish();
        } else
            sceDisplayWaitVblankStart();
        if (armAudio && started && !paused && !seeking) {
            armAudio = false;
            lastBlank = sceDisplayGetVcount();
            last = SDL_GetTicks();
            sound.play = true;
            if (!begin) {
                begin = interval = last;
            }
        }
    }
    void advance(unsigned now, int elapsed, int blank, bool useAudio) {
        int delta = lastBlank >= 0 ? blank - lastBlank : 0;
        lastBlank = blank;
        double elapsedMs = delta > 0 && delta < 12 ? delta * period : double(elapsed);
        if (delta == 0 && elapsed < 8)
            elapsedMs = 0;
        videoMs += elapsedMs;
        if (useAudio) {
            int a = sound.position(now);
            if (a >= 0) {
                double e = a - videoMs;
                if (abs(e) > 220) {
                    videoMs = a;
                    drift = 0;
                } else {
                    drift = drift * 0.90 + e * 0.10;
                    if (abs(drift) > 3)
                        videoMs += clamp(drift * 0.040, -0.05 * elapsedMs, 0.05 * elapsedMs);
                }
            }
        }
        clock = max(0, int(videoMs + 0.5));
    }
    int id, ep, w = 0, h = 0, clock = 0, frameTime = -1, presented = 0, dropped = 0, stalls = 0;
    unsigned waitingSince = 0;
    int intervalFrames = 0, prebuffer = 30;
    unsigned last = 0, hud = 0, begin = 0, interval = 0;
    atomic<int> duration{0}, seek{-1}, state{0}, maxFrames{22}, sourceRate{25}, inputWidth{0}, inputHeight{0};
    atomic<bool> done{false}, ack{false}, hasAudio{false}, hardware{false}, hevc{false};
    bool paused = false, started = false, seeking = false, nv = true, stats = false, visible = false;
    string label, error, rateText, scUrl;
    Title item;
    Episode episodeItem{};
    int seasonNo = 0, quality = 480;
    bool showStats = false;
    PlaybackAttempts attempts;
    Captions captions;
    bool captionsReady = false;
    string captionText;
    enum Menu { Hidden, Options, Sources, Subtitles } menu = Hidden;
    int menuRow = 0, pendingSource = -1;
    static constexpr int menuX = 215, menuW = 530, menuY = 147, rowH = 53, rowsShown = 5;
    // The worker publishes the source list when resolution ends. Never read
    // its vectors while the resolver is still collecting candidates.
    bool sourcesReady() const { return state.load() > 0 || done.load(); }
    int menuCount() const {
        if (menu == Options) return 3;
        if (menu == Subtitles)
            return captionsReady && !captions.tracks.empty() ? int(captions.tracks.size()) + 1 : 0;
        return sourcesReady() ? int(attempts.sources.size()) : 0;
    }
    int menuFirst() const { return clamp(menuRow - 2, 0, max(0, menuCount() - rowsShown)); }
    void menuBack() {
        menuRow = menu == Subtitles ? 1 : 0;
        menu = menu == Options ? Hidden : Options;
        hud = SDL_GetTicks() + 2200;
    }
    void menuSelect() {
        if (menu == Options) {
            if (menuRow == 0) {
                menu = Sources;
                return;
            }
            if (menuRow == 1) {
                menu = Subtitles;
                menuRow = captions.requested + 1;
                return;
            }
            stats = !stats;
            menuBack();
            return;
        }
        if (menu == Subtitles && menuRow < menuCount()) {
            captions.position = clock;
            captions.select(menuRow - 1);
            menu = Hidden;
            hud = SDL_GetTicks() + 1500;
            return;
        }
        if (menu != Sources || menuRow >= menuCount()) return;
        if (attempts.sources[menuRow] != attempts.current || finished()) {
            // Request cancellation now. The UI joins only after the worker
            // exits, so network cancellation never blocks menu input.
            pendingSource = menuRow;
            cancelled = true;
            sound.play = false;
        }
        menu = Hidden;
        hud = SDL_GetTicks() + 2200;
    }
    void drawMenu() const {
        int n = menuCount(), first = menuFirst();
        int bottom = menuY + clamp(n, 1, rowsShown) * rowH;
        box(0, 0, 960, 544, ink, 156);
        pill(menuX, menuY - 63, menuW, bottom - menuY + 122, panel, 13);
        text(menuX + 23, menuY - 46, tr(menu == Options ? "Riproduzione" :
             menu == Subtitles ? "Sottotitoli" : "Cambia fonte"), 22, white, 1);
        if (n > rowsShown)
            text(menuX + menuW - 101, menuY - 41, to_string(menuRow+1) + " / " + to_string(n), 16, aqua, 1);
        if (!n) {
            bool ready = menu == Subtitles ? captionsReady || done : sourcesReady();
            text(menuX + 24, menuY + 13, tr(!ready ? "Caricamento..." : menu == Subtitles ?
                 "Nessun sottotitolo disponibile" : "Nessuna fonte alternativa"), 17, muted);
        }
        for (int i = first; i < min(n, first + rowsShown); ++i) {
            int y = menuY + (i - first) * rowH;
            bool selected = i == menuRow;
            string title, value;
            if (menu == Options) {
                title = tr(i == 0 ? "Cambia fonte" : i == 1 ? "Sottotitoli" : "Statistiche video");
                value = i < 2 ? ">" : tr(stats ? "Attivi" : "Disattivati");
            } else if (menu == Subtitles) {
                title = i ? captions.tracks[i-1].label : tr("Disattivati");
                if (i == captions.requested + 1)
                    value = tr(captions.failed ? "Errore" : "Attuale");
            } else {
                title = to_string(i + 1) + ".   " + attempts.sourceName(i);
                if (attempts.sources[i] == attempts.current && !finished())
                    value = tr("Attuale");
            }
            pill(menuX + 12, y, menuW - 24, rowH - 5, selected ? aqua : ink, 7);
            text(menuX + 25, y + 13, title, 17, selected ? ink : white, 1, menuW - 165);
            text(menuX + menuW - 27 - width(value, 16, 1), y + 14, value, 16, selected ? ink : aqua, 1);
        }
        if (n) text(menuX + 24, bottom + 15, tr("X   Seleziona"), 16, white, 1);
        text(menuX + menuW - 150, bottom + 15, tr("O   Indietro"), 16, white, 1);
    }
    void drawCaption(bool overlay) const {
        string lines[3];
        int row = 0;
        for (size_t i = 0; i < captionText.size();) {
            auto end = captionText.find(' ', i);
            auto word = captionText.substr(i, end - i);
            if (!lines[row].empty() && width(lines[row] + " " + word, 24, 1) > 850 && row < 2) ++row;
            if (!lines[row].empty()) lines[row] += ' ';
            lines[row] += word;
            if (end == string::npos) break;
            i = end + 1;
        }
        for (int i = 0; i <= row; ++i) {
            int y = (overlay ? 379 : 486) - 33 * (row - i);
            int w = min(850, width(lines[i], 24, 1));
            box(470 - w/2, y - 3, w + 20, 33, 0, 195);
            text(480 - w/2, y, lines[i], 24, white, 1, 850);
        }
    }
    bool recovering = false;
    bool timedOut = false;
    unsigned emptySince = 0;
    void start(int number, int episode, string title, bool switching = false) {
        if (!switching) attempts = {};
        if (!switching) captions.preference.clear();
        captionsReady = false;
        captionText.clear();
        menu = Hidden;
        pendingSource = -1;
        recovering = switching;
        timedOut = false;
        emptySince = 0;
        label = title;
        id = number;
        ep = episode;
        cancelled = false;
        float refresh = 0;
        if (sceDisplayGetRefreshRate(&refresh) >= 0 && refresh > 50 && refresh < 66)
            period = 1000. / refresh;
        lastBlank = -1;
        armAudio = false;
        videoMs = drift = 0;
        waitingSince = 0;
        aheadMs = -1;
        nextCount = 0;
        availableWindowMs = 0;
        cacheSaturated = false;
        duration = 0;
        inputWidth = inputHeight = 0;
        seek = -1;
        state = 0;
        done = false;
        ack = false;
        hasAudio = false;
        hardware = false;
        hevc = false;
        maxFrames = 22;
        started = paused = seeking = visible = false;
        if (!switching) stats = verify || showStats;
        clock = 0;
        frameTime = -1;
        last = SDL_GetTicks();
        hud = last + 4200;
        error.clear();
        presented = dropped = stalls = intervalFrames = 0;
        begin = interval = 0;
        produced = 0;
        consumed = 0;
        rateText = "...";
        sound.start();
        worker = launch(
            [](void *p) {
                auto q = (Player *)p;
                q->run();
                q->sound.eof = true;
                q->done = true;
                return 0;
            },
            this, "lettore", 2);
        if (!worker) {
            error = tr("Impossibile avviare il lettore");
            done = true;
        }
    }
    void end() {
        cancelled = true;
        sound.play = false;
        join(worker);
        worker = nullptr;
        captions.close();
        sound.stop();
        logmsg("Presentati=" + to_string(presented) + " saltati=" + to_string(dropped) +
               " ricariche=" + to_string(stalls));
        for (auto &f : frames)
            f.release();
        resetView();
    }
    unsigned queued() const { return produced.load() - consumed.load(); }
    bool full() { return queued() >= unsigned(maxFrames.load()); }
    bool finished() const { return done && queued() == 0 && (!started || sound.failed || sound.available == 0); }
    bool reserve() {
        while (full() && !cancelled && seek < 0)
            sleepMS(4);
        return !cancelled && seek < 0;
    }
    void run() {
        Client c(codes[item.src]);
        Stream s;
        if (verify)
            s.url = "https://fixture.invalid/check.m3u8";
        else {
            Resolver resolver{c, &cancelled, quality, item, episodeItem, seasonNo, scUrl};
            resolver.attempted = &attempts.tried;
            resolver.session = &attempts;
            s = resolver.run();
        }
        if (s.url.empty()) {
            error = s.error;
            logmsg(error);
            return;
        }
        state = 1;
        Media m;
        if (!m.open(c, s, liveSource(item.src), attempts.switches > 0, item.src == SUPERFLIX)) {
            if (m.shortNotice) {
                attempts.skippedNotice = true;
                error = tr("Solo clip breve. Nessun altro server disponibile");
                return;
            }
            error = tr(m.resolutionRejected ? "Risoluzione sorgente non supportata" : m.hevcRejected ? "HEVC disattivato o non compatibile" :
                       "Flusso non disponibile o formato non supportato");
            logmsg(error);
            return;
        }
        duration = int(max<int64_t>(0, m.f->duration / 1000));
        int resume = attempts.resumeMs;
        if (resume > 0 && duration > resume) {
            int64_t base = m.f->start_time == AV_NOPTS_VALUE ? 0 : m.f->start_time;
            if (av_seek_frame(m.f, -1, base + int64_t(resume) * 1000, AVSEEK_FLAG_BACKWARD) < 0)
                resume = 0;
            logmsg("Fallback resume ms=" + to_string(resume));
        } else
            resume = 0;
        captions.configure(s, m.f->start_time == AV_NOPTS_VALUE ? 0 : m.f->start_time / 1000);
        logmsg("Subtitle tracks=" + to_string(captions.tracks.size()));
        state = 2;
        hasAudio = m.audio != nullptr;
        int width = m.video->width, height = m.video->height;
        auto rate = av_guess_frame_rate(m.f, m.f->streams[m.vi], nullptr);
        sourceRate = rate.den && rate.num > 0 ? min(60, max(10, int(av_q2d(rate) + 0.5))) : 25;
        hevc = m.video->codec_id == AV_CODEC_ID_HEVC;
        inputWidth = width;
        inputHeight = height;
        ringSize = hevc || !hardwareVideoSize(width,height) ? 16 : vitaVideoSize(width,height) ? 40 : 18;
        maxFrames = ringSize;
        auto fitted = fittedVideoSize(width,height);
        logmsg("Output " + to_string(fitted.first) + "x" + to_string(fitted.second) + (vitaVideoSize(width,height) ? " native" : " downscale"));
        logmsg("Video " + to_string(width) + "x" + to_string(height) +
               " fps=" + to_string(sourceRate.load()));
        HW hw;
        hardware = m.video->codec_id == AV_CODEC_ID_H264 && hw.init(width, height);
        logmsg(hardware ? "AVC Vita" : string("Software: ") + avcodec_get_name(m.video->codec_id));
        int count = 0, target = resume ? resume - 1 : -1, previous = -1, hardwareFrames = 0;
        double step = rate.num > 0 && rate.den > 0 ? 1000. * rate.den / rate.num : 40.;
        if (step < 12 || step > 120)
            step = 40.;
        // Keep the five most recent hardware pictures private to the producer.
        // B pictures can follow their future reference. Never substitute the time
        // of the current input packet for that of a delayed picture.
        struct Staging {
            Frame f[5];
            int n = 0;
            ~Staging() {
                for (auto &slot : f)
                    slot.release();
            }
        } re;
        double predicted = -1;
        auto commit = [&](Frame &slot) {
            if (slot.ms < target || seek >= 0)
                return;
            if (previous >= 0 && slot.ms <= previous)
                slot.ms = previous + int(step + .5);
            previous = slot.ms;
            produced++;
        };
        auto publish = [&]() {
            if (!re.n || !reserve())
                return false;
            int i = 0;
            for (int j = 1; j < re.n; j++)
                if (re.f[j].ms < re.f[i].ms)
                    i = j;
            auto &slot = frames[produced % ringSize];
            swap(slot, re.f[i]);
            --re.n;
            if (i != re.n)
                swap(re.f[i], re.f[re.n]);
            commit(slot);
            return true;
        };
        auto stage = [&]() {
            Frame &slot = re.f[re.n++];
            if (slot.ms < 0)
                slot.ms = max(0, int(predicted + .5));
            if (predicted < 0 || abs(slot.ms - predicted) > 500)
                predicted = slot.ms;
            predicted += step;
            if (re.n == 5 && !publish())
                re.n = 0;
        };
        VideoScaler softwareScaler;
        auto video = [&](AVFrame *f) {
            int w = f->width, h = f->height;
            if ((f->format != AV_PIX_FMT_YUV420P && f->format != AV_PIX_FMT_YUVJ420P) || !sourceVideoSize(w, h) || (w & 1) || (h & 1) || !reserve())
                return;
            inputWidth = w;
            inputHeight = h;
            auto fitted = fittedVideoSize(w,h);
            auto &slot = frames[produced % ringSize];
            if (!slot.prepare(fitted.first, fitted.second, false))
                return;
            slot.ms = m.timeMs(m.vi, f->best_effort_timestamp);
            if (slot.ms < target)
                return;
            if (!vitaVideoSize(w,h)) {
                const uint8_t *src[4] = {f->data[0], f->data[1], f->data[2], nullptr};
                size_t y = size_t(slot.w)*slot.h;
                uint8_t *dst[4] = {slot.p,slot.p+y,slot.p+y+y/4,nullptr};
                int pitch[4] = {slot.w,slot.w/2,slot.w/2,0};
                if (!softwareScaler.scale(src,f->linesize,w,h,AVPixelFormat(f->format),dst,pitch,slot.w,slot.h))
                    return;
                commit(slot);
                return;
            }
            auto dst = slot.p;
            for (int a = 0; a < 3; a++) {
                const int n = a ? w / 2 : w, rows = a ? h / 2 : h;
                if (f->linesize[a] == n) {
                    const size_t bytes = size_t(n) * rows;
                    memcpy(dst, f->data[a], bytes);
                    dst += bytes;
                } else {
                    for (int y = 0; y < rows; y++) {
                        memcpy(dst, f->data[a] + y * f->linesize[a], n);
                        dst += n;
                    }
                }
            }
            commit(slot);
        };
        auto audio = [&](AVFrame *f) {
            if (sound.failed || seek >= 0)
                return;
            int t = m.timeMs(m.ai, f->best_effort_timestamp);
            if (t < target - 100)
                return;
            alignas(64) int16_t pcm[16384];
            int n = m.convert(f, (uint8_t *)pcm, 8192);
            if (n < 0) {
                sound.failed = true;
                logmsg("Conversione audio non riuscita");
                return;
            }
            int skip = min(n, max(0, target - t) * 48);
            if (n > skip)
                sound.put(pcm + 2 * skip, n - skip, t + skip / 48);
        };
        while (!cancelled) {
            int jump = seek.exchange(-1);
            if (jump >= 0) {
                int64_t start = m.f->start_time == AV_NOPTS_VALUE ? 0 : m.f->start_time;
                int res = av_seek_frame(m.f, -1, start + int64_t(jump) * 1000, AVSEEK_FLAG_BACKWARD);
                if (res >= 0) {
                    avcodec_flush_buffers(m.video);
                    if (m.audio)
                        avcodec_flush_buffers(m.audio);
                    swr_free(&m.swr);
                    if (hardware) {
                        hw.close();
                        hardware = hw.init(width, height);
                    }
                    target = max(0, jump - 20);
                    count = hardwareFrames = 0;
                    previous = -1;
                    predicted = -1;
                    re.n = 0;
                }
                consumed = produced.load();
                sound.reset();
                ack = true;
                logmsg("Seek " + to_string(jump) + " risultato=" + to_string(res));
            }
            if (!produced && !sound.failed && sound.available > AudioSink::capacity - 9000) {
                error = tr("Nessun fotogramma decodificato");
                sound.reset();
                return;
            }
            if (full() || (!sound.failed && sound.available > AudioSink::capacity - 9000)) {
                sleepMS(4);
                continue;
            }
            int readResult = av_read_frame(m.f, m.pkt);
            if (readResult < 0) {
                // Recover transient read errors without spinning on permanent EOF.
                for (int attempt = 0; !cancelled && duration == 0 && readResult != AVERROR_EOF &&
                     (readResult == AVERROR(EAGAIN) || readResult == AVERROR(EIO) || readResult == AVERROR(ETIMEDOUT)) &&
                     attempt < 3; ++attempt) {
                    sleepMS(200 * (attempt + 1));
                    if (m.f->pb) { m.f->pb->error = 0; m.f->pb->eof_reached = 0; }
                    readResult = av_read_frame(m.f, m.pkt);
                }
                if (readResult < 0) {
                    if (readResult != AVERROR_EOF) error = tr("Flusso interrotto. Premi X per riaprire");
                    break;
                }
            }
            auto p = m.pkt;
            if (p->stream_index == m.vi) {
                if (hardware) {
                    auto &slot = re.f[re.n];
                    int ms = m.timeMs(m.vi, p->pts);
                    if (predicted < 0)
                        predicted = max(0, ms);
                    int result = hw.push(p, slot, ms);
                    count++;
                    if (result < 0 || (count > 30 && !hardwareFrames)) {
                        while (re.n && publish()) {
                        }
                        re.n = 0;
                        hardware = false;
                        hw.close();
                        logmsg("Passaggio al decoder software " + to_string(result));
                    } else if (result > 0) {
                        hardwareFrames++;
                        stage();
                    }
                }
                if (!hardware) {
                    m.video->skip_frame = sound.play && m.timeMs(m.vi, p->pts) < sound.clock - 90
                                              ? AVDISCARD_NONREF
                                              : AVDISCARD_DEFAULT;
                    m.decode(m.video, p, video);
                }
            } else if (p->stream_index == m.ai)
                m.decode(m.audio, p, audio);
            av_packet_unref(p);
        }
        logmsg("Segmenti anticipati=" + to_string(m.cache.hits) + " sincroni=" + to_string(m.cache.misses));
        if (cancelled)
            return;
        if (!hardware)
            m.decode(m.video, nullptr, video);
        else {
            for (int i = 0; i < 8 && reserve() && re.n < 5; i++) {
                auto &slot = re.f[re.n];
                if (hw.push(nullptr, slot, previous + int(step)) != 1)
                    break;
                stage();
            }
            while (re.n && publish()) {
            }
        }
        m.decode(m.audio, nullptr, audio);
        if (!produced) {
            error = tr("Nessun fotogramma decodificato");
            sound.reset();
        }
    }
    void jump(int delta) {
        if (done || !started || seeking || duration < 1000)
            return;
        clock = max(0, min(duration - 1000, clock + delta));
        seeking = true;
        recovering = true;
        started = false;
        waitingSince = 0;
        armAudio = false;
        ack = false;
        sound.play = false;
        seek = clock;
        hud = SDL_GetTicks() + 2500;
    }
    void toggle() {
        paused = !paused;
        armAudio = started && !paused;
        sound.play = false;
        lastBlank = -1;
        hud = SDL_GetTicks() + 2300;
    }
    string stamp(int ms) {
        int s = max(0, ms / 1000);
        char t[30];
        snprintf(t, sizeof t, "%02d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
        return t;
    }
    void update(Frame &f) {
        if (w != f.w || h != f.h || nv != f.nv) {
            resetView();
            w = f.w;
            h = f.h;
            nv = f.nv;
        }
        auto &target = surfaces[surface];
        if (!target) {
            target = SDL_CreateTexture(renderer, nv ? SDL_PIXELFORMAT_NV12 : SDL_PIXELFORMAT_IYUV,
                                       SDL_TEXTUREACCESS_STREAMING, w, h);
            if (!target) {
                logmsg(SDL_GetError());
                return;
            }
            SDL_SetTextureScaleMode(target, SDL_ScaleModeLinear);
        }
        tex = target;
        surface ^= 1;
        int result = nv ? SDL_UpdateNVTexture(tex, nullptr, f.p, f.pitch, f.p + f.pitch * f.rows, f.pitch)
                        : SDL_UpdateYUVTexture(tex, nullptr, f.p, w, f.p + w * h, w / 2,
                                               f.p + w * h + w * h / 4, w / 2);
        if (result < 0) {
            logmsg(SDL_GetError());
            return;
        }
        frameTime = f.ms;
        presented++;
        intervalFrames++;
    }
    bool draw() {
        unsigned now = SDL_GetTicks();
        int blank = sceDisplayGetVcount();
        int elapsed = now - last;
        last = now;
        if (seeking && ack)
            seeking = false;
        if (pendingSource >= 0) {
            if (done) {
                int position = finished() && duration > 0 && clock + 5000 >= duration ? 0 :
                               clock > 0 ? clock : attempts.resumeMs;
                end();
                attempts.choose(pendingSource, item.src, position);
                logmsg("Manual source switch, resume_ms=" + to_string(attempts.resumeMs));
                start(id, ep, label, true);
                return false;
            }
            box(0, 0, 960, 544, ink);
            auto msg = tr("Cambio server...");
            text(480 - width(msg, 21, 1)/2, 254, msg, 21, aqua, 1);
            return true;
        }
        // Reconnect only after buffered pictures drain. Join before resetting
        // decoder, audio, textures and cursors; the UI owns this transition.
        if (!paused && !seeking && !done && state == 2 && (!queued() || (!started && recovering && !full()))) {
            if (!emptySince) emptySince = now;
            unsigned timeout = liveSource(item.src) && (begin || recovering) ? 8500 : 25000;
            if (now - emptySince > timeout) timedOut = cancelled = true;
        } else
            emptySince = 0;
        if (!paused && done && (timedOut || finished()) && state > 0 && !verify &&
            attempts.retry(item.src, clock, duration, timedOut || !error.empty())) {
            logmsg("Fallback #" + to_string(attempts.switches) + " ms=" + to_string(clock));
            end();
            start(id, ep, label, true);
            return false;
        }
        bool dirty = false;
        if (!captionsReady && state == 2) {
            captionsReady = true;
            int index = captions.preferred();
            if (index >= 0) {
                captions.position = attempts.resumeMs;
                captions.select(index);
            }
        }
        if (!seeking) {
            unsigned n = queued();
            bool audioClock = hasAudio && !sound.failed;
            if (!started && n && !waitingSince)
                waitingSince = now;
            int reserveMs = aheadMs.load();
            // Short live windows cannot provide the configured full reserve.
            // Require all available future segments up to the target, or a bounded
            // memory/timeout fallback to avoid indefinite startup.
            int goal = reserveTarget(recovering);
            unsigned waited = waitingSince ? now - waitingSince : 0;
            if (!started && n && (done || bufferReady(recovering, reserveMs, goal, waited, full(), n,
                                                       sound.available, audioClock, min(prebuffer, maxFrames.load())))) {
                started = true;
                waitingSince = 0;
                logmsg(string(recovering ? "Resume" : "Start") + " wait_ms=" + to_string(waited) +
                       " buffer_ms=" + to_string(reserveMs) + " target=" + to_string(goal) +
                       " segments=" + to_string(nextCount.load()));
                recovering = false;
                clock = max(0, frames[consumed % ringSize].ms);
                hud = now + 2400;
                elapsed = 0;
                sound.starved = false;
                armAudio = !paused;
                videoMs = clock;
                lastBlank = blank;
                drift = 0;
                dirty = true;
            }
            if (started && !paused) {
                bool hungry = audioClock && sound.starved && sound.available < 1024 && !full();
                if (!done && ((hungry && n < 3) || (!n && clock > frameTime + 95))) {
                    stalls++;
                    recovering = true;
                    waitingSince = now;
                    started = false;
                    armAudio = false;
                    sound.play = false;
                    dirty = true;
                } else {
                    if (!armAudio)
                        advance(now, elapsed, blank, audioClock && (sound.available > 0 || !done));
                    if (n && abs((int64_t)frames[consumed % ringSize].ms - clock) > 5000)
                        videoMs = clock = frames[consumed % ringSize].ms;
                    unsigned r = consumed.load();
                    if (n && frames[r % ringSize].ms <= clock + period * 0.5) {
                        while (n > 1 && frames[(r + 1) % ringSize].ms < clock - period) {
                            r++;
                            n--;
                            dropped++;
                        }
                        update(frames[r % ringSize]);
                        consumed = r + 1;
                        dirty = true;
                    }
                }
            }
        }
        bool end = finished() && !paused;
        if (begin && now - interval >= 2000) {
            char str[48];
            snprintf(str, sizeof str, "%.1f fps", intervalFrames * 1000. / (now - interval));
            rateText = str;
            if (verify)
                logmsg(rateText + " clock=" + to_string(clock) + " video=" + to_string(frameTime) +
                       " audio=" + to_string(sound.clock.load()) + " q=" + to_string(queued()));
            intervalFrames = 0;
            interval = now;
        }
        bool overlay = menu != Hidden || !tex || now < hud || paused || end || seeking || !started;
        string line = captionsReady && started && !seeking && !end ? captions.at(clock) : "";
        if (line != captionText) {
            captionText = move(line);
            dirty = true;
        }
        if (!dirty && overlay == visible && now >= hud && !overlay)
            return false;
        visible = overlay;
        box(0, 0, 960, 544, 0);
        if (tex) {
            int dw = min(960, (544 * w + h / 2) / h) & ~1, dh = min(544, (960 * h + w / 2) / w) & ~1;
            image(tex, (960 - dw) / 2, (544 - dh) / 2, dw, dh, false);
        }
        if (overlay) {
            box(0, 425, 960, 119, ink, 220);
            text(30, 443, label, 21, white, 1, 650);
            text(739, 445, stamp(clock) + " / " + stamp(duration), 16);
            box(30, 481, 900, 4, 0x405266);
            if (duration > 0)
                box(30, 481, min(900, int(int64_t(clock) * 900 / duration)), 4, aqua);
            text(30, 499,
                 end      ? tr("X   Riprova")
                 : paused ? tr("X   Riprendi")
                          : tr("X   Pausa"),
                 16, aqua, 1);
            text(200, 499, "-30 s     /     +30 s", 16);
            text(510, 499, tr("SELECT   Opzioni"), 16);
            text(816, 499, tr("O   Esci"), 16);
            string status;
            if (end)
                status = !error.empty()            ? error
                         : duration > clock + 5000 ? tr("Flusso interrotto. Premi X per riaprire")
                                                   : tr("Riproduzione terminata");
            else if (paused)
                status = tr("In pausa");
            else if (!tex || seeking || !started)
                status = state == 0   ? tr(recovering ? "Cambio server..." : "Apertura del player...")
                         : state == 1 ? tr("Caricamento video...")
                                      : tr("Buffering...");
            if (!paused && !end && !started && aheadMs >= 0 && aheadMs < 1000000 && state == 2)
                status = tr("Preparazione video   ") +
                         to_string(clamp(int(100LL * aheadMs.load() / reserveTarget(recovering)), 0, 100)) + "%";
            if (!status.empty()) {
                int size = width(status, 21, 1);
                pill(460 - size / 2, 237, size + 40, 57, panel);
                text(480 - size / 2, 252, status, 21, white, 1);
            }
        }
        if (stats || ((sound.failed || !hasAudio) && state == 2 && overlay)) {
            string s = tr(hardware ? "AVC Vita" : hevc ? "HEVC software" : "Software") + "    " + rateText + "    " +
                       (sound.failed ? tr("Errore audio")
                        : !hasAudio  ? tr("Traccia assente")
                                     : tr("Stereo 48 kHz"));
            if (aheadMs >= 0 && aheadMs < 1000000)
                s += "    " + tr("Buffer") + " " + to_string(aheadMs.load() / 1000) + " s";
            if (w > 0 && h > 0 && (inputWidth > w || inputHeight > h))
                s += "    " + to_string(inputHeight.load()) + "p > " + to_string(h) + "p";
            int size = width(s, 16, 1);
            pill(932 - size - 22, 18, size + 26, 37, ink);
            text(945 - size - 22, 26, s, 16, aqua, 1);
        }
        if (menu != Hidden) drawMenu();
        else if (!captionText.empty()) drawCaption(overlay);
        return true;
    }
} player;
