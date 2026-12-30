#!/usr/bin/env bash
# Run after build-host.sh. Only synthetic, silent media is read.
set -eu
cd "$(dirname "$0")/.."
mkdir -p .tests-host/hd
cd .tests-host/hd
ffmpeg -loglevel error -y -f lavfi -i testsrc2=size=1920x1080:rate=24 \
    -f lavfi -i anullsrc=r=48000:cl=stereo -t 8 -c:v libx264 -preset ultrafast \
    -threads 3 -g 48 -b:v 3000k -c:a aac -hls_time 2 -hls_list_size 0 -f hls check.m3u8
../feeds --fixture 0 0 544 auto 7
