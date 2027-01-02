#!/bin/bash
# The desktop's start screen (src/platform/start_screen.c) in the program as a
# player starts it (build/OpenCiv2, no replay), keys from xdotool:
#  1. a fresh account without the original: the start screen, no set-up before
#     it; Enter: HD graphics;
#  2. the original installed in ~/Civ2: Classic Graphics finds it, asks, copies
#     it into GameData and starts with it, Graphics=Classic kept;
#  3. the next start: Classic Graphics chosen already, Enter: no question;
#  4. a fresh account, Classic Graphics with nothing to find and nothing given:
#     the start screen again; Escape ends the program, status 0;
#  5. --graphics=hd, and --graphics=classic with the original's files there: no
#     start screen, CIV.INI's choice left; --graphics=classic without them and
#     none given: asked for at once, then the start screen.
# Runs inside the civ2-dev container:  tools/dk bash tests/start_screen_test.sh
# (make test-start-screen; screenshots and logs in run/start-screen)
cd "$(dirname "$0")/.." || exit 1
root=$PWD; out=$root/run/start-screen; rm -rf "$out"; mkdir -p "$out"
Xvfb :77 -screen 0 1280x800x24 >/dev/null 2>&1 & xvfb=$!
export DISPLAY=:77 SDL_AUDIODRIVER=dummy
unset CIV2_GAME
pid=
trap 'kill $pid $xvfb 2>/dev/null' EXIT
sleep 1
fail() { echo "FAIL $*"; import -window root "$out/failed.png"; tail -5 "$log" "$out"/*.txt 2>/dev/null; exit 1; }
begin() {       # NAME HOME [ARGUMENT]
    log=$out/$1.log; rm -f "$log"
    HOME=$2 XDG_DATA_HOME=$2/.local/share XDG_CONFIG_HOME=$2/.config CIV2_HOOK_LOG=$log \
        "$root/build/OpenCiv2" ${3:+"$3"} > "$out/$1.txt" 2>&1 & pid=$!
}
seen() {        # TEXT SECONDS: in the game's log
    for _ in $(seq $(($2 * 5))); do grep -aq "$1" "$log" 2>/dev/null && return; sleep 0.2; done
    fail "no \"$1\" in $log"
}
shown() { seen 'start screen: shown' 60; sleep 2; }
shot() { import -window root "$out/$1.png"; }
press() { for k; do xdotool key --clearmodifiers "$k"; sleep 0.5; done; }
end() { kill -9 $pid; wait $pid 2>/dev/null; }

home=$(mktemp -d); data=$home/.local/share/OpenCiv2/GameData
begin 1-hd "$home"; shown; shot 1-start
press Return; seen 'start screen: HD graphics' 10; seen 'HD graphics: .*pictures' 30; sleep 12; shot 1-hd; end
[ ! -e "$data/TERRAIN1.GIF" ] || fail "the original's files at an HD start"
echo "PASS a fresh start: HD graphics"

ln -s "${GAME:-/civ2}" "$home/Civ2"
begin 2-classic "$home"; shown
press Down Return; sleep 4; shot 2-found
press Return; seen 'start screen: Classic graphics' 300; sleep 12; shot 2-classic; end
ls "$data" | grep -iq '^terrain1.gif$' || fail "the original's pictures not copied"
grep -aq '^Graphics=Classic' "$data"/[Cc][Ii][Vv].[Ii][Nn][Ii] || fail "Graphics=Classic not kept"
grep -aq 'HD graphics: ' <(sed -n '/start screen: Classic/,$p' "$log") && fail "the art loaded with Classic graphics"
echo "PASS Classic graphics, the installed game copied"

begin 3-again "$home"; shown; shot 3-start
press Return; seen 'start screen: Classic graphics' 10; sleep 8; shot 3-classic; end
echo "PASS Classic graphics again, no question"

home2=$(mktemp -d)
begin 4-none "$home2"; shown
press Down Return; sleep 4; shot 4-asked
press Escape; sleep 2; press Escape; sleep 2; shot 4-again
press Escape
for _ in $(seq 50); do kill -0 $pid 2>/dev/null || break; press Escape; done
wait $pid; st=$?
[ $st = 0 ] || fail "ended with status $st"
grep -aq 'start screen: quit' "$log" || fail "not ended by the start screen"
echo "PASS Classic graphics cancelled, then quit"

begin 5-classic "$home2" --graphics=classic; seen "the original's files asked for" 60; sleep 4; shot 5-asked
for _ in 1 2 3; do      # (the questions, until the start screen)
    grep -aq 'start screen: shown' "$log" || { press Escape; sleep 2; }
done
shown; shot 5-start; kill -0 $pid 2>/dev/null || fail "ended instead of the start screen"; end
begin 5-hd "$home" --graphics=hd; seen 'HD graphics: .*pictures' 60; sleep 12; shot 5-hd; end
grep -aq 'start screen' "$log" && fail "the start screen shown with --graphics=hd"
grep -aq '^Graphics=Classic' "$data"/[Cc][Ii][Vv].[Ii][Nn][Ii] || fail "--graphics=hd changed CIV.INI"
sed -i 's/^Graphics=.*/Graphics=HD/' "$data"/[Cc][Ii][Vv].[Ii][Nn][Ii]
begin 5-classic-kept "$home" --graphics=classic; sleep 20; shot 5-classic-kept; end
grep -aq 'start screen\|HD graphics: ' "$log" && fail "the start screen or the HD art with --graphics=classic"
grep -aq '^Graphics=HD' "$data"/[Cc][Ii][Vv].[Ii][Nn][Ii] || fail "--graphics=classic changed CIV.INI"
echo "PASS --graphics=hd and --graphics=classic"
rm -rf "$home" "$home2"
