#!/bin/bash
# A fwupd rogzitett verzioju masolata egy projektbe (rtum_io D-010, D-001).
#
#   bash tools/fwupd_copy.sh [--rev v0.2.0] --transport mqtt [--port mysc] [--relay] [--force] <cel-konyvtar>
#
# --rev: egy tag vagy commit tartalma (ajanlott: a kiadott tag); nelkule a
# munkakonyvtare.
#
# Masolja: src/core, a megadott szallitas es port konyvtarat a <cel-konyvtar>
# ala (core/, transport/<t>/, port/<p>/; --relay: relay/ es a
# transport/mqtt/fwupd_mqtt_port.h, D-005), es megirja az
# info.txt-t (verzio, commit, fajlok sha256-a). Ha a celban mar van info.txt,
# elobb ellenorzi, hogy a fajlok azonosak-e az ott feljegyzettel: kezi
# eltereskor megall (--force: felulirja).
set -euo pipefail
SRC="$(cd "$(dirname "$0")/.." && pwd)"
PORT=""; TRANSPORT=""; FORCE=0; DST=""; REV=""; RELAY=0
while [ $# -gt 0 ]; do
  case "$1" in
    --port) PORT="$2"; shift 2 ;;
    --transport) TRANSPORT="$2"; shift 2 ;;
    --force) FORCE=1; shift ;;
    --relay) RELAY=1; shift ;;
    --rev) REV="$2"; shift 2 ;;
    -*) echo "ismeretlen kapcsolo: $1" >&2; exit 2 ;;
    *) DST="$1"; shift ;;
  esac
done
USAGE="hasznalat: $0 [--rev <tag>] --transport mqtt|serial|udp [--port mysc] [--relay] [--force] <cel>"
[ -n "$DST" ] || { echo "$USAGE" >&2; exit 2; }
[ -n "$TRANSPORT" ] || { echo "$USAGE" >&2; exit 2; }
TREE="$SRC"
if [ -n "$REV" ]; then
  TREE="$(mktemp -d)"
  trap 'rm -rf "$TREE"' EXIT
  git -C "$SRC" archive "$REV" src | tar -x -C "$TREE"
fi
DIRS="core"
[ -d "$TREE/src/transport/$TRANSPORT" ] || { echo "nincs ilyen szallitas: $TRANSPORT" >&2; exit 2; }
DIRS="$DIRS transport/$TRANSPORT"
if [ $RELAY -eq 1 ]; then
  [ -d "$TREE/src/relay" ] || { echo "ebben a valtozatban nincs kozvetito" >&2; exit 2; }
  [ "$TRANSPORT" = mqtt ] || { echo "a kozvetito a gazda MQTT-portjat hasznalja: --transport mqtt" >&2; exit 2; }
  DIRS="$DIRS relay"
fi
[ -n "$PORT" ] && { [ -d "$TREE/src/port/$PORT" ] || { echo "nincs ilyen port: $PORT" >&2; exit 2; }; DIRS="$DIRS port/$PORT"; }

# kezi elteres a korabbi masolathoz kepest
if [ -f "$DST/info.txt" ]; then
  BAD=0
  while read -r SUM FILE; do
    if [ ! -f "$DST/$FILE" ]; then echo "hianyzik: $FILE"; BAD=1
    elif [ "$(sha256sum "$DST/$FILE" | cut -d' ' -f1)" != "$SUM" ]; then echo "kezzel modositva: $FILE"; BAD=1; fi
  done < <(sed -n 's/^sha256 //p' "$DST/info.txt")
  if [ $BAD -ne 0 ] && [ $FORCE -ne 1 ]; then
    echo "A masolat kezzel modositott; a valtozast vidd vissza a fwupd-be, vagy --force." >&2; exit 1
  fi
fi

VER=$(sed -n 's/^#define fwupdVERSION *"\(.*\)".*/\1/p' "$TREE/src/core/fwupd_version.h")
if [ -n "$REV" ]; then COMMIT=$(git -C "$SRC" describe --always --tags "$REV")
else COMMIT=$(git -C "$SRC" describe --always --dirty --tags 2>/dev/null || echo "ismeretlen"); fi
# a korabbi masolat reszei (ha azota mas a szerkezet, ne maradjon regi konyvtar)
if [ -f "$DST/info.txt" ]; then
  for D in $(sed -n 's/^reszek: //p' "$DST/info.txt"); do
    case "$D" in *..*|/*) ;; *) rm -rf "${DST:?}/$D" ;; esac
    rmdir -p "$DST/$(dirname "$D")" 2>/dev/null || true
  done
fi
for D in $DIRS; do
  rm -rf "${DST:?}/$D"
  mkdir -p "$DST/$D"
  cp "$TREE/src/$D/"*.[ch] "$DST/$D/"
done
{
  echo "fwupd $VER"
  echo "forras: $SRC ($COMMIT)"
  echo "masolva: $(date '+%Y-%m-%d %H:%M')"
  echo "reszek: $DIRS"
  echo "A fajlok kezzel nem modosithatok: a valtozas a fwupd-ben keszul (tools/fwupd_copy.sh)."
  (cd "$DST" && for D in $DIRS; do for f in "$D"/*; do echo "sha256 $(sha256sum "$f" | cut -d' ' -f1) $f"; done; done)
} > "$DST/info.txt"
echo "kesz: fwupd $VER ($COMMIT) -> $DST [$DIRS]"
case "$COMMIT" in *dirty*) echo "FIGYELEM: a fwupd munkakonyvtara commitolatlan valtozast tartalmaz" >&2 ;; esac
