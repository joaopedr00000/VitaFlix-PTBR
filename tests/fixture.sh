#!/usr/bin/env bash
set -eu
mkdir -p clips/{hevc,avc}
for fmt in hevc avc;do
 params=(-c:v libx264 -preset veryfast -profile:v high -level:v 3.1 -x264-params scenecut=0:ref=3 -b:v 2200k -maxrate 2900k -bufsize 4500k)
 size=1280x720
 if [ "$fmt" = hevc ];then
 size=854x480
 params=(-c:v libx265 -preset veryfast -x265-params pools=2:frame-threads=2:scenecut=0:log-level=error -b:v 950k)
 fi
 # Keep the clips local. The emulator test driver reads the HLS segments in memory.
 (cd clips/$fmt; ffmpeg -y -hide_banner -loglevel error -f lavfi -i "testsrc2=size=$size:rate=25" -f lavfi -i 'sine=frequency=880:sample_rate=48000' -t 24 -threads 3 -pix_fmt yuv420p "${params[@]}" -g 50 -c:a aac -ac 2 -b:a 128k -hls_time 2 -hls_list_size 0 -f hls check.m3u8)
done
