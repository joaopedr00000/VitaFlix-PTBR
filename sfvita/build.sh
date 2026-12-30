#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
export PATH="$VITASDK/bin:$PATH"
mkdir -p build
lib="$VITADEPS"
flags="-O3 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -ffunction-sections -fdata-sections -Ivendor -I../ff/include -I../ffmpeg-7.1.1 -I$lib/include"
# Some VitaSDK snapshots ship the DecodeStop import but omit its declaration.
# Probe the actual SDK linker, not merely the header version.
cat > build/check-avc-stop.cpp <<'EOF'
#include <psp2/videodec.h>
extern "C" int sceAvcdecDecodeStop(const SceAvcdecCtrl *, SceAvcdecArrayPicture *);
int main() {
    SceAvcdecCtrl ctrl{};
    SceAvcdecArrayPicture pictures{};
    return sceAvcdecDecodeStop(&ctrl, &pictures);
}
EOF
if arm-vita-eabi-g++ -std=gnu++17 $flags build/check-avc-stop.cpp -lSceVideodec_stub -o build/check-avc-stop.elf >build/check-avc-stop.log 2>&1; then
    flags="$flags -DVITAFLIX_HAVE_AVC_STOP=1"
    echo "AVC end-of-stream drain: supported"
else
    echo "AVC end-of-stream drain: unavailable in installed SDK (final delayed frames may be omitted)"
    cat build/check-avc-stop.log
fi
for n in src/https.c src/images.c vendor/cJSON.c; do
 out=build/$(basename "$n").o
 if [ "$n" -nt "$out" ]; then arm-vita-eabi-gcc $flags -c "$n" -o "$out"; fi
done
arm-vita-eabi-g++ -std=gnu++17 $flags -L"$lib/lib" -Wl,--gc-sections -Wl,-q,-T,vita.ld -o build/app.elf src/main.cpp build/https.c.o build/images.c.o build/cJSON.c.o -Wl,--start-group -L../ff/lib -lavformat -lavcodec -lswresample -lswscale -lavutil -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -leverest -lp256m -lzstd -lz -lwebpdecoder -lsharpyuv -lpthread -lSceProcessmgr_stub -lSceSysmem_stub -lSceVideodec_stub -lScePower_stub -lSceAudio_stub -lSceSysmodule_stub -lSceAppUtil_stub -lSceTouch_stub -lSceDisplay_stub -lSceGxm_stub -lm -lSceNet_stub -lSceNetCtl_stub -lSceRtc_stub -lSceLibKernel_stub $(arm-vita-eabi-pkg-config --libs sdl2) -Wl,--end-group
vita-elf-create build/app.elf build/app.velf
vita-make-fself -s -c build/app.velf build/eboot.bin
vita-mksfoex -s TITLE_ID=STRFLX001 -s APP_VER=00.67 'VitaFlix PT-BR' build/param.sfo
vita-pack-vpk -s build/param.sfo -b build/eboot.bin -a assets/data=data -a assets/icon0.png=sce_sys/icon0.png -a assets/livearea=sce_sys/livearea VitaFlix-0.6.7-PTBR.vpk
