set -eu
top=$PWD
[ -f dl/ff.tar.xz ] || curl -fLsS --retry 2 --max-time 100 'https://ffmpeg.org/releases/ffmpeg-7.1.1.tar.xz' -o dl/ff.tar.xz
[ -d ffmpeg-7.1.1 ] || tar xf dl/ff.tar.xz
cd ffmpeg-7.1.1
sed -i "/^https_protocol_/d" configure
sed -i "/CONFIG_HTTPS_PROTOCOL/d" libavformat/Makefile
grep -q -F 'OBJS-$(CONFIG_H264_DECODER) += aom_film_grain.o' libavcodec/Makefile || echo 'OBJS-$(CONFIG_H264_DECODER) += aom_film_grain.o' >> libavcodec/Makefile
./configure --prefix="$top/ff" --enable-cross-compile --cross-prefix="$VITASDK/bin/arm-vita-eabi-" --disable-shared --disable-runtime-cpudetect --disable-armv5te --disable-programs --disable-doc --disable-network --disable-everything --disable-autodetect --enable-decoder=aac,aac_latm,h264,hevc,ac3,eac3,mp3 --enable-demuxer=hls,mpegts,mov,aac --enable-parser=aac,h264,hevc,ac3,mpegaudio --enable-bsf=aac_adtstoasc,h264_mp4toannexb,hevc_mp4toannexb,extract_extradata --enable-protocol=crypto,https --enable-static --enable-small --disable-debug --arch=armv7-a --cpu=cortex-a9 --disable-armv6t2 --target-os=none --extra-cflags="-std=gnu11 -Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=incompatible-pointer-types -O3 -ftree-vectorize -fomit-frame-pointer -D_BSD_SOURCE -D_DEFAULT_SOURCE -fno-strict-aliasing" --disable-xlib --disable-avdevice --enable-swscale --disable-postproc --disable-avfilter --disable-pthreads --disable-iconv --disable-symver --disable-securetransport
make -j6 >../ffmake 2>&1
make install >../ffinstall 2>&1
