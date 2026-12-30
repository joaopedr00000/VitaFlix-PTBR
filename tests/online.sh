#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
dest="${1:-run-logs}"
mkdir -p "$dest"
run() {
    label=$1
    shift
    (rc=0
     timeout 150 .tests-host/feeds "$@" >"$dest/$label.txt" 2>&1 || rc=$?
     echo "exit=$rc" >>"$dest/$label.txt"
     echo "$label $rc") &
}
run en-film 1 1 1 720 "" 12
run en-tv 1 2 1 720 "" 12
run en-home 1 0 -1
run en-search 1 3 -1 720 "" 12 AVATAR
wait
run en-alt-film 1 1 1 720 https://streamingcommunityz.place/en 12
run en-alt-tv 1 2 1 720 https://streamingcommunityz.place/en 12
run en-alt-search 1 3 -1 720 https://streamingcommunityz.place/en 12 AVATAR
wait
run it-film 0 1 1 720 "" 10
run it-tv 0 2 1 720 "" 10
run us-live 12 0 0 720 "" 10
wait
run nasa-film 21 1 0 720 "" 12
run nasa-episode 21 2 0 720 "" 12
run nasa-search 21 3 -1 720 "" 12 MOONBOUND
wait
for i in {0..7};do
    run "us-channel-$i" 20 0 "$i" 720 "" 8
    if [ $((i%4)) = 3 ]; then wait; fi
done
wait
