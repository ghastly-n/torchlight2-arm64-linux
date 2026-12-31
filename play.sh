#!/bin/bash
# Starts Torchlight II. Steam must be running and signed in; this starts it if it isn't. Log: log.txt beside this file.
D="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"; B="$D/build"; [ -f "$B/tl2" ] || B="$D"
for g in "$TL2_GAME" "$D/game" "$D/../macos-public_beta" "$D/.."; do [ -n "$g" ] && [ -f "$g/Torchlight2.app/Contents/MacOS/Torchlight2" ] && G="$(cd "$g" && pwd)/Torchlight2.app/Contents" && break; done
say() { echo "$1"; [ -t 1 ] || notify-send -a "Torchlight II" "Torchlight II" "$1" 2>/dev/null; }
[ -n "$G" ] || { say "Game files not found. See the README."; exit 1; }
exec 9>"$D/.running"; flock -n 9 || { say "Torchlight II is already running."; exit 1; }
[ -f "$D/log.txt" ] && mv "$D/log.txt" "$D/log.previous.txt"
if ! pgrep -f 'steamrtarm64/steam( |$)' >/dev/null; then say "Starting Steam first..."; command -v steam >/dev/null || { say "Steam is not installed."; exit 1; }; setsid -f steam -silent >/dev/null 2>&1 9>&-; export TL2_STEAMWAIT=${TL2_STEAMWAIT-120}; fi
export SDL_APP_ID=torchlight2-native TL2_STEAMWAIT=${TL2_STEAMWAIT-15} TL2_LIBS="$B" SDL_VIDEO_X11_WMCLASS=torchlight2-native SDL_VIDEO_WAYLAND_WMCLASS=torchlight2-native
[ -n "$WAYLAND_DISPLAY" ] && export SDL_VIDEODRIVER="${SDL_VIDEODRIVER-wayland,x11}"   # straight to the desktop: draws at the screen's real size. SDL_VIDEODRIVER=x11 ./play.sh for the old way
export TL2_SHOTDIR="${TL2_SHOTDIR-/tmp}"
U=""; command -v userpages >/dev/null && U="userpages 4k"   # Steam's connection file expects 4 KiB pages
chmod +x "$B/tl2"; cd "$G/Resources" || exit 1
{ date; uname -r; getconf PAGESIZE; echo "start: ${U:-direct}"; } > "$D/log.txt" 2>&1
r=42; while [ $r = 42 ]; do $U "$B/tl2" ../MacOS/Torchlight2 "$@" >> "$D/log.txt" 2>&1 9>&-; r=$?; done   # 42: the game asked to restart
echo "exit code $r" >> "$D/log.txt"
[ $r = 0 ] || say "The game stopped with an error (code $r). Details: $D/log.txt"
grep -E "^(Steam:|MESSAGE|crash)" "$D/log.txt" | tail -5; exit $r
