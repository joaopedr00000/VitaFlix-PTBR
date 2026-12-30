#!/usr/bin/env bash
# Offline regression: an otherwise valid, 30-second HLS video with no audio.
set -eu
cd "$(dirname "$0")/.."
mkdir -p .tests-host/notice
cd .tests-host/notice
ffmpeg -loglevel error -y -f lavfi -i color=size=640x360:rate=24 -t 30 \
    -c:v libx264 -preset ultrafast -threads 2 -g 240 -hls_time 10 -hls_list_size 0 -f hls check.m3u8
../feeds --notice-fixture 0 0 544
