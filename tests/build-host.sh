#!/usr/bin/env bash
# Build the offline checks and opt-in network test on Linux x86-64.
set -eu
cd "$(dirname "$0")/.."
sha256sum -c SHA256SUMS
base="$PWD/.tests-host"
mkdir -p "$base"
ff="$base/ffmpeg-7.1.1"
if [ ! -f "$ff/libavformat/libavformat.a" ]; then
    tar xf dl/ff.tar.xz -C "$base"
    (
        cd "$ff"
        sed -i '/^https_protocol_/d' configure
        sed -i '/CONFIG_HTTPS_PROTOCOL/d' libavformat/Makefile
        echo 'OBJS-$(CONFIG_H264_DECODER) += aom_film_grain.o' >> libavcodec/Makefile
        ./configure --disable-x86asm --disable-doc --disable-programs --disable-network \
          --disable-everything --disable-autodetect \
          --enable-decoder=aac,aac_latm,h264,hevc,ac3,eac3,mp3 --enable-demuxer=hls,mpegts,mov,aac \
          --enable-parser=aac,h264,hevc,ac3,mpegaudio \
          --enable-bsf=aac_adtstoasc,h264_mp4toannexb,hevc_mp4toannexb,extract_extradata --enable-protocol=crypto,https \
          --enable-static --enable-small --disable-debug --disable-avdevice --enable-swscale \
          --disable-postproc --disable-avfilter --disable-pthreads --disable-iconv
        make -j4
    )
fi
cd sfvita
gcc -I"$ff" -c src/https.c -o "$base/http.o"
gcc -c vendor/cJSON.c -o "$base/json.o"
for test in unit feeds;do
    g++ -O2 -std=c++17 -I"$ff" -Ivendor "src/$test.cpp" "$base/http.o" "$base/json.o" \
        "$ff/libavformat/libavformat.a" "$ff/libavcodec/libavcodec.a" "$ff/libswresample/libswresample.a" \
        "$ff/libswscale/libswscale.a" "$ff/libavutil/libavutil.a" -lcurl -lm -pthread -o "$base/$test"
done
"$base/unit"
