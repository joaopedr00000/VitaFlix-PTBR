#pragma once
#include "media.hpp"
// 1,024 stereo samples per hardware submission. Only successfully submitted
// PCM advances the playback clock. Seeking invalidates an in-flight block.
struct AudioSink {
    static constexpr int block = 1024, capacity = 48000 * 8;
    Mutex m;
    Thread worker = nullptr;
    vector<int16_t> ring;
    int head = 0, count = 0, base = 0, generation = 0;
    unsigned lastSubmit = 0;
    int64_t played = 0;
    int peak = 0, outputs = 0, errors = 0;
    atomic<int> clock{-1}, available{0}, port{-1};
    atomic<bool> play{false}, eof{false}, quit{false}, failed{false}, starved{false};
    void reset() {
        play = false;
        Guard g(m);
        head = count = 0;
        base = 0;
        generation++;
        played = 0;
        clock = -1;
        available = 0;
        starved = false;
        eof = false;
    }
    void start() {
        m.init();
        ring.resize(capacity * 2);
        reset();
        peak = outputs = errors = 0;
        quit = false;
        failed = false;
        worker = launch(
            [](void *x) {
                ((AudioSink *)x)->loop();
                return 0;
            },
            this, "audio");
        if (!worker)
            failed = true;
    }
    void stop() {
        quit = true;
        join(worker);
        worker = nullptr;
        logmsg("AudioOut blocchi=" + to_string(outputs) + " picco=" + to_string(peak) +
               " errori=" + to_string(errors));
        m.destroy();
    }
    // Do not quantize the picture clock to the 1024-sample output blocks.
    int position(unsigned now) {
        Guard g(m);
        int a = clock.load();
        if (a < 0)
            return a;
        int advance = clamp(int(now - lastSubmit), 0, 1000 * block / 48000);
        return a + advance;
    }
    void put(int16_t *p, int n, int pts) {
        if (n <= 0 || failed)
            return;
        Guard g(m);
        if (!played && !count && clock < 0)
            base = pts;
        int tail = (head + count) % capacity;
        n = min(n, capacity - count);
        int a = min(n, capacity - tail);
        memcpy(ring.data() + tail * 2, p, a * 4);
        if (a < n)
            memcpy(ring.data(), p + 2 * a, (n - a) * 4);
        count += n;
        available = count;
    }
    void loop() {
        alignas(64) int16_t pcm[2][block * 2] = {};
        StereoGain boost;
        int gainGeneration = -1;
        for (int mode = 0; mode < 2 && !quit; mode++) {
            int h = sceAudioOutOpenPort(mode ? SCE_AUDIO_OUT_PORT_TYPE_BGM : SCE_AUDIO_OUT_PORT_TYPE_MAIN,
                                        block, 48000, SCE_AUDIO_OUT_MODE_STEREO);
            if (h < 0) {
                logmsg("Apertura AudioOut " + to_string(h));
                continue;
            }
            port = h;
            logmsg("AudioOut porta=" + to_string(h) + " PCM gain=2x limiter=stereo");
            while (!quit) {
                if (!play) {
                    sleepMS(4);
                    continue;
                }
                int n = 0, seq = 0;
                int16_t *buf = pcm[outputs % 2];
                {
                    Guard g(m);
                    if (play && (count >= block || (count && eof))) {
                        n = min(count, block);
                        seq = generation;
                        int a = min(n, capacity - head);
                        memcpy(buf, ring.data() + 2 * head, a * 4);
                        if (a < n)
                            memcpy(buf + 2 * a, ring.data(), (n - a) * 4);
                        if (n < block)
                            memset(buf + 2 * n, 0, (block - n) * 4);
                        head = (head + n) % capacity;
                        count -= n;
                        available = count;
                    }
                }
                if (!n) {
                    if (play && !eof)
                        starved = true;
                    sleepMS(3);
                    continue;
                }
                if (gainGeneration != seq) {
                    gainGeneration = seq;
                    boost = {};
                }
                boost.apply(buf, n);
                int r = sceAudioOutOutput(h, buf);
                if (r < 0) {
                    errors++;
                    logmsg("Errore AudioOut " + to_string(r));
                    break;
                }
                if (peak < 100 || verify)
                    for (int i = 0; i < 2 * n; i++)
                        peak = max(peak, abs(int(buf[i])));
                outputs++;
                {
                    Guard g(m);
                    if (seq == generation) {
                        lastSubmit = SDL_GetTicks();
                        clock = base + int(played / 48);
                        played += n;
                        starved = false;
                    }
                }
            }
            sceAudioOutOutput(h, nullptr);
            sceAudioOutReleasePort(h);
            port = -1;
        }
        if (!quit)
            failed = true;
    }
};
struct Frame {
    uint8_t *p = nullptr;
    int alloc = 0, w = 0, h = 0, pitch = 0, rows = 0, ms = 0;
    bool nv = true;
    bool prepare(int width, int height, bool packed) {
        w = width;
        h = height;
        nv = packed;
        pitch = packed ? (w + 15) & ~15 : w;
        rows = packed ? (h + 15) & ~15 : h;
        int need = pitch * rows * 3 / 2;
        if (need > alloc) {
            free(p);
            p = (uint8_t *)memalign(4096, need + 4096);
            alloc = p ? need : 0;
        }
        return p != nullptr;
    }
    void release() {
        free(p);
        p = nullptr;
        alloc = 0;
    }
};
#ifdef VITAFLIX_HAVE_AVC_STOP
// Match the public VitaSDK declaration, including its C linkage.
extern "C" int sceAvcdecDecodeStop(const SceAvcdecCtrl *, SceAvcdecArrayPicture *);
#endif
struct HW {
    SceAvcdecCtrl ctrl{};
    bool initialized = false, ready = false;
    SceUID block = -1;
    int w = 0, h = 0;
    void *es = nullptr;
    Frame decodeScratch;
    VideoScaler scaler;
    static constexpr auto type = SCE_VIDEODEC_TYPE_HW_AVCDEC;
    bool init(int width, int height) {
        w = width;
        h = height;
        if (!hardwareVideoSize(w, h))
            return false;
        SceVideodecQueryInitInfoHwAvcdec info = {sizeof(info), unsigned((w + 15) & ~15),
                                                 unsigned((h + 15) & ~15), 4, 1};
        int r = sceVideodecInitLibrary(type, &info);
        if (r < 0) {
            logmsg("AVC init " + to_string(r));
            return false;
        }
        initialized = true;
        SceAvcdecQueryDecoderInfo query = {info.horizontal, info.vertical, info.numOfRefFrames};
        SceAvcdecDecoderInfo size{};
        if (sceAvcdecQueryDecoderMemSize(type, &query, &size) < 0 || !size.frameMemSize ||
            size.frameMemSize > (32 << 20)) {
            close();
            return false;
        }
        ctrl.frameBuf.size = (size.frameMemSize + 1048575) & ~1048575;
        for (auto kind :
             {SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW, SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW}) {
            block = sceKernelAllocMemBlock("VitaFlix AVC", (SceKernelMemBlockType)kind, ctrl.frameBuf.size,
                                           nullptr);
            if (block < 0)
                continue;
            if (sceKernelGetMemBlockBase(block, &ctrl.frameBuf.pBuf) >= 0) {
                r = sceAvcdecCreateDecoder(type, &ctrl, &query);
                if (r >= 0) {
                    ready = true;
                    es = memalign(4096, (2 << 20) + 256);
                    if (es)
                        return true;
                    close();
                    return false;
                }
                logmsg("AVC crea " + to_string(r));
            }
            sceKernelFreeMemBlock(block);
            block = -1;
        }
        close();
        return false;
    }
    void close() {
        if (ready)
            sceAvcdecDeleteDecoder(&ctrl);
        ready = false;
        if (block >= 0)
            sceKernelFreeMemBlock(block);
        block = -1;
        if (initialized)
            sceVideodecTermLibrary(type);
        initialized = false;
        free(es);
        es = nullptr;
        ctrl = {};
        decodeScratch.release();
        scaler.reset();
    }
    ~HW() { close(); }
    int push(AVPacket *p, Frame &out, int ms) {
#ifndef VITAFLIX_HAVE_AVC_STOP
        if (!p)
            return 0;
#endif
        bool downscale = !vitaVideoSize(w,h);
        Frame &decodedFrame = downscale ? decodeScratch : out;
        if (!decodedFrame.prepare(w, h, true))
            return -1;
        SceAvcdecPicture picture{};
        picture.size = sizeof(picture);
        auto &frame = picture.frame;
        frame.pixelType = SCE_AVCDEC_PIXELFORMAT_YUV420_PACKED_RASTER;
        frame.framePitch = frame.frameWidth = frame.horizontalSize = decodedFrame.pitch;
        frame.frameHeight = frame.verticalSize = decodedFrame.rows;
        frame.pPicture[0] = decodedFrame.p;
        frame.pPicture[1] = decodedFrame.p + decodedFrame.pitch * decodedFrame.rows;
        SceAvcdecPicture *ptr = &picture;
        SceAvcdecArrayPicture batch = {0, 1, &ptr};
        // MPEG timestamps use 90 kHz. Zero is reserved here to detect
        // firmware that doesn't report the presentation timestamp.
        uint64_t ticks = (uint64_t(max(0, ms)) + 1) * 90;
        SceAvcdecAu au{};
        au.pts = {uint32_t(ticks >> 32), uint32_t(ticks)};
        au.dts = {0xffffffff, 0xffffffff};
        if (p) {
            if (p->size <= 0 || p->size > (2 << 20))
                return -1;
            memcpy(es, p->data, p->size);
            memset((uint8_t *)es + p->size, 0, 128);
            au.es.pBuf = es;
            au.es.size = p->size;
        }
        int ret;
        if (p)
            ret = sceAvcdecDecode(&ctrl, &au, &batch);
#ifdef VITAFLIX_HAVE_AVC_STOP
        else
            ret = sceAvcdecDecodeStop(&ctrl, &batch);
#else
        else
            return 0;
#endif
        if (ret < 0)
            return ret;
        if (!batch.numOfOutput)
            return 0;
        if (downscale) {
            auto size = fittedVideoSize(w,h);
            if (!out.prepare(size.first,size.second,true)) return -1;
            const uint8_t *src[4] = {decodedFrame.p, decodedFrame.p + decodedFrame.pitch * decodedFrame.rows, nullptr,nullptr};
            int stride[4] = {decodedFrame.pitch,decodedFrame.pitch,0,0};
            uint8_t *dst[4] = {out.p,out.p+out.pitch*out.rows,nullptr,nullptr};
            int pitch[4] = {out.pitch,out.pitch,0,0};
            if (!scaler.scale(src,stride,w,h,AV_PIX_FMT_NV12,dst,pitch,out.w,out.h)) return -1;
        }
        auto pts = picture.info.pts;
        uint64_t decoded = (uint64_t(pts.upper) << 32) | pts.lower;
        out.ms = decoded && decoded <= 0x1FFFFFFFFULL ? int(decoded / 90) - 1 : -1;
        if (p && abs((int64_t)out.ms - ms) > 2500)
            out.ms = -1;
        return 1;
    }
};
