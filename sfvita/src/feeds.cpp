#include "media.hpp"
#include <chrono>
int main(int argc, char **argv) {
    if (argc < 4)
        return 9;
    setbuf(stdout, nullptr);
    curl_global_init(CURL_GLOBAL_DEFAULT);
    bool noticeFixture = string(argv[1]) == "--notice-fixture";
    int src = noticeFixture ? SUPERFLIX : atoi(argv[1]), tab = atoi(argv[2]), n = atoi(argv[3]), target = argc > 4 ? atoi(argv[4]) : 720;
    int seconds = argc > 6 ? atoi(argv[6]) : 10;
    if (src < 0 || src >= COUNT)
        return 9;
    Client c(codes[src]);
    int status = 0;
    Feed f{src, tab};
    if (argc > 5 && src <= EN)
        f.scUrl = argv[5];
    if (tab == 3)
        f.q = (argc > 7 ? argv[7] : "test");
    if (src == SUPERFLIX && tab == 2 && argc > 7) f.q = argv[7];
    if (argc > 8) f.pg = max(1, atoi(argv[8]));
    verify = noticeFixture || string(argv[1]) == "--fixture";
    Page p;
    if (verify) {
        p.list.push_back(Title{1});
        status = 200;
    } else
        p = fetch(c, f, &cancelled, status);
    printf("provider=%d tab=%d status=%d items=%zu\n", src, tab, status, p.list.size());
    if (p.pages) printf("page=%d/%d\n", f.pg, p.pages);
    if (p.list.empty() || n >= int(p.list.size()))
        return 1;
    if (n < 0) {
        if (n == -2) {
            auto cache = encodeTitles(p.list);
            string name = tab == 1 ? "film" : tab == 2 ? (f.q == "@animes" ? "animes" :
                          f.q == "@doramas" ? "doramas" : "tv") : "home";
            auto fp = fopen((prefix(src) + name + ".json").c_str(), "wb");
            if (!fp) return 11;
            bool written = fputs(cache.c_str(), fp) >= 0;
            if (fclose(fp) != 0 || !written) return 11;
        }
        return 0;
    }
    auto t = p.list[n];
    int season = 0;
    Episode e{};
    if (t.tv) {
        f.show = t;
        auto show = fetch(c, f, &cancelled, status);
        printf("season status=%d seasons=%zu episodes=%zu\n", status, show.seasons.size(),
               show.episodes.size());
        if (show.episodes.empty())
            return 2;
        e = show.episodes.front();
        season = show.season;
    }
    printf("id=%d season=%d ep=%d target=%d\n", t.id, season, e.n, target);
    auto stream = verify ? Stream{"https://fixture.invalid/check.m3u8"} :
                           Resolver{c, &cancelled, target, t, e, season, f.scUrl}.run();
    if (stream.url.empty()) {
        logmsg(stream.error);
        return 3;
    }
    if (seconds == 0) {
        puts("HLS playlist resolved (metadata only)");
        return 0;
    }
    Media m;
    if (!m.open(c, stream, liveSource(src), false, src == SUPERFLIX)) {
        if (noticeFixture && m.shortNotice && !m.video && !m.audio) {
            puts("PASS short HLS clip rejected before decoding");
            return 0;
        }
        puts("media open failed");
        return 4;
    }
    if (noticeFixture) return 12;
    if (!m.audio) {
        puts("missing audio");
        return 5;
    }
    int duration = m.f->duration == AV_NOPTS_VALUE ? 0 : m.f->duration / 1000000;
    printf("H264=%dx%d duration=%d\n", m.video->width, m.video->height, duration);
    VideoScaler scaler;
    vector<uint8_t> image(960 * 540 * 3 / 2 + 64);
    auto readSample = [&](int limit, int offset) {
        int frames = 0, pcm = 0, first = -1, last = -1;
        bool eof = false;
        while (frames < max(300, limit * 90)) {
            int r = av_read_frame(m.f, m.pkt);
            if (r < 0) {
                eof = r == AVERROR_EOF;
                break;
            }
            if (m.pkt->stream_index == m.vi)
                m.decode(m.video, m.pkt, [&](AVFrame *fr) {
                    int ms = m.timeMs(m.vi, fr->best_effort_timestamp);
                    if (first < 0)
                        first = ms;
                    last = ms;
                    if (verify) {
                        uint8_t *out[4] = {image.data(), image.data()+960*540, image.data()+960*540*5/4};
                        int pitch[4] = {960,480,480};
                        if (fittedVideoSize(fr->width, fr->height) != make_pair(960,540) ||
                            !scaler.scale(fr->data, fr->linesize, fr->width, fr->height,
                                          AVPixelFormat(fr->format), out, pitch, 960, 540))
                            return;
                    }
                    if (fr->format == AV_PIX_FMT_YUV420P || fr->format == AV_PIX_FMT_YUVJ420P)
                        frames++;
                });
            if (m.pkt->stream_index == m.ai)
                m.decode(m.audio, m.pkt, [&](AVFrame *fr) {
                    int16_t samples[16384];
                    pcm += max(0, m.convert(fr, (uint8_t *)samples, 8192));
                });
            av_packet_unref(m.pkt);
            if (!offset && last - first >= limit * 1000 && pcm >= limit * 42000)
                break;
        }
        printf("sample start_ms=%d end_ms=%d frames=%d PCM=%d EOF=%d ahead_hits=%d\n", first, last, frames,
               pcm, int(eof), m.cache.hits);
        return (last - first >= max(800, limit * 1000 - 1100) && pcm >= max(20000, (limit - 1) * 42000) &&
                frames >= limit * 10 && (!offset || (last >= (duration - 2) * 1000 && eof)));
    };
    if (!readSample(seconds, 0))
        return 6;
    if (verify && !m.cache.hits) return 10;
    if (!liveSource(src) && seconds >= 10 && duration > 60) {
        for (int pos : {duration / 2, duration - 9}) {
            int64_t start = m.f->start_time == AV_NOPTS_VALUE ? 0 : m.f->start_time;
            auto rc = av_seek_frame(m.f, -1, start + int64_t(pos) * 1000000, AVSEEK_FLAG_BACKWARD);
            printf("seek=%d result=%d\n", pos, rc);
            if (rc < 0)
                return 7;
            avcodec_flush_buffers(m.video);
            avcodec_flush_buffers(m.audio);
            swr_free(&m.swr);
            if (!readSample(6, pos == duration - 9 ? pos : 0))
                return 8;
        }
    }
    puts("PASS");
    return 0;
}
