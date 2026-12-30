#!/usr/bin/env bash
# Inject a transport failure only in a temporary Linux build, keeping the
# normal requests to the secondary site, the player and the CDN.
set -euo pipefail
cd "$(dirname "$0")/.."
dest="${1:-run-logs}"
mkdir -p "$dest"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
cp -r sfvita/src "$temp/src"
sed -i '/^        r.cap = cap;/a\        if (url.rfind("https://streamingunity.day/en", 0) == 0 \&\& (getenv("SIMULATE_ALL") || url.find("/iframe/") != string::npos)) { r.err = CURLE_COULDNT_CONNECT; return r; }' "$temp/src/provider.hpp"
base=.tests-host
ff="$base/ffmpeg-7.1.1"
g++ -O2 -std=c++17 -I"$ff" -Isfvita/vendor "$temp/src/feeds.cpp" "$base/http.o" "$base/json.o" \
 "$ff"/{libavformat/libavformat,libavcodec/libavcodec,libswresample/libswresample,libavutil/libavutil}.a \
 -lcurl -lm -pthread -o "$temp/feeds"
run() {
  local name=$1
  shift
  local code=0
  timeout 155 "$temp/feeds" "$@" >"$dest/$name.txt" 2>&1 || code=$?
  echo "exit=$code" >> "$dest/$name.txt"
  echo "$name $code"
}
run en-fail-frame 1 1 1 720 "" 12 &
SIMULATE_ALL=1 run en-fail-all 1 2 1 720 "" 12 &
wait
