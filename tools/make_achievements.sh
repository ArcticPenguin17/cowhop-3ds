#!/bin/bash
# Writes Cowhop's achievement list for 3DS Achievements (github.com/LiamTrader43/3ds-Achievements):
#   achievements/games/000400000C0B2100/definitions.txt  (and title.smdh, if an SMDH is given)
# `make cia` runs this. The tracker watches the game's memory, so the definitions point at the
# cowhop_achv block in source/trophies.c, whose address this reads from the build's .elf. Every
# .cia build gets definitions to match; the @version line makes an out-of-date list switch itself
# off instead of reading the wrong memory.
#
#   tools/make_achievements.sh cowhop.elf [icon.smdh]
set -e
ELF="$1"; SMDH="$2"
NM="${NM:-arm-none-eabi-nm}"
TITLE_ID=000400000C0B2100          # cia/cowhop.rsf UniqueId 0xC0B21
OUT="achievements/games/$TITLE_ID"

[ -f "$ELF" ] || { echo "make_achievements: $ELF not found (build first)"; exit 1; }
BASE=$("$NM" "$ELF" | awk '$3 == "cowhop_achv" { print $1 }')
[ -n "$BASE" ] || { echo "make_achievements: cowhop_achv isn't in $ELF"; exit 1; }
BASE=$((16#$BASE))
hex() { printf '0x%08X' "$1"; }

mkdir -p "$OUT"
{
cat <<EOF
# Cowhop (3DS fan port of Cowbelly Studio's mobile game), installed as a .cia
# Made by tools/make_achievements.sh from this build's cowhop.elf: the game keeps a block for the
# tracker at $(hex $BASE) ("CWHP", then one byte per trophy, 1 once earned, then one for all 14,
# then each trophy's count for the app's progress: see the layout in source/trophies.c).
# A rebuilt .cia can move it, so use the definitions made with the .cia you play.
# The .3dsx runs inside the Homebrew Launcher's title, so only the .cia is tracked.
@title Cowhop
@version ${VERSION:-dev} $(hex $BASE) 4 0x50485743
EOF
# id, trophy index (source/trophies.c, in the trophy page's order), points, name | description
while IFS='|' read -r id idx pts name desc; do
    printf '%-18s %s 1 1  %s | %s | %s\n' "$id" "$(hex $((BASE + 5 + idx)))" "$name" "$desc" "$pts"
done <<'EOF'
SPACEFARING|0|25|Spacefaring Species|Reach 10k height on campaign mode.
DEEEEP_SPACE|8|50|Deeeep Space|Reach 20k height on campaign mode.
JUST_VIBIN|2|25|We were just vibin :(|Stomp on 40 Greenbas in 1 run.
BLASTING_OFF|3|50|Blasting off again!|Perform 50 consecutive jump boost combo.
EVIL_CORPORATION|4|25|Evil Corporation|Have 10,000 coins in your possession.
TREASURE_HUNTER|5|25|Treasure Hunter|Open 10 mystery boxes in one run.
COMBO_MASTER|6|25|Combo Master|Stomp on 7 enemies without landing.
SINK_THE_SHIP|7|10|They both could have fit on the door!|Sink the flying ship.
WHAT_THE_HELL|1|10|What the hell?|Die 50 times in one game session.
GANGSTA|9|25|Gangsta|Slay 20 spiked Greenbas in one session.
THE_VERY_BEST|10|25|The very best|Own 5 Pets.
CHILL_FRIEND|11|10|Chill, friend|Get frozen 10 times in 1 run.
ADRENALINE_JUNKIE|12|25|Adrenaline Junkie|Slay 5 enemies while on a rocket.
LOVESTRUCK|13|25|Lovestruck|Collect 6 hearts in one run.
TROPHY_HELMET|14|50|Trophy Helmet|Earn all 14 trophies.
EOF
# Each counted trophy again, as an alternative that shows its count in the app and the in-game list
# ("23/50"). Q: = only while the block is there; M: = the count; and it unlocks only together with the
# game's own trophy byte, so the count can never unlock one the game didn't give.
# id, trophy index, count offset, size (H = 1 byte, blank = 2, X = 4), target, name | description | points
MAGIC="Q:0xX$(printf '%08x' $BASE)=h50485743"
while IFS='|' read -r id idx off sz target text; do
    printf '%-18s rc:%s_M:0x%s%08x>=%s_0xH%08x=1  %s\n' "$id" "$MAGIC" "$sz" $((BASE + off)) "$target" \
        $((BASE + 5 + idx)) "$text"
done <<'EOF'
SPACEFARING|0|24|X|10000|Spacefaring Species | Reach 10k height on campaign mode. | 25
DEEEEP_SPACE|8|24|X|20000|Deeeep Space | Reach 20k height on campaign mode. | 50
JUST_VIBIN|2|32||40|We were just vibin :( | Stomp on 40 Greenbas in 1 run. | 25
BLASTING_OFF|3|40||50|Blasting off again! | Perform 50 consecutive jump boost combo. | 50
EVIL_CORPORATION|4|28|X|10000|Evil Corporation | Have 10,000 coins in your possession. | 25
TREASURE_HUNTER|5|34||10|Treasure Hunter | Open 10 mystery boxes in one run. | 25
COMBO_MASTER|6|42||7|Combo Master | Stomp on 7 enemies without landing. | 25
WHAT_THE_HELL|1|20||50|What the hell? | Die 50 times in one game session. | 10
GANGSTA|9|22||20|Gangsta | Slay 20 spiked Greenbas in one session. | 25
THE_VERY_BEST|10|46|H|5|The very best | Own 5 Pets. | 25
CHILL_FRIEND|11|36||10|Chill, friend | Get frozen 10 times in 1 run. | 10
ADRENALINE_JUNKIE|12|44||5|Adrenaline Junkie | Slay 5 enemies while on a rocket. | 25
LOVESTRUCK|13|38||6|Lovestruck | Collect 6 hearts in one run. | 25
TROPHY_HELMET|14|47|H|14|Trophy Helmet | Earn all 14 trophies. | 50
EOF
} > "$OUT/definitions.txt"
[ -n "$SMDH" ] && [ -f "$SMDH" ] && cp "$SMDH" "$OUT/title.smdh"
echo "achievements: $OUT (block at $(hex $BASE))"
