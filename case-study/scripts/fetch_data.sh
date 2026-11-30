#!/usr/bin/env bash
# Download the Low Carbon London data and produce, in the data directory, the two
# files the scripts use:
#   tariffs.xlsx        the 2013 dynamic time-of-use price schedule (as published)
#   lcl_dtou_2013.csv   dToU households' half-hourly readings for 2013
#
# The readings are filtered straight out of the zip (unzip -p | awk), so the
# ~10 GB of extracted CSVs never touch the disk. Downloads resume if interrupted
# and are skipped if already complete. Writes data-manifest.txt with sizes,
# SHA-256 checksums and row/household counts, and checks the checksums
# against the expected ones (it fails on a mismatch).
#
# Usage (from the top of the lcl-billing repository):
#   scripts/fetch_data.sh [--data-dir DIR] [--zip FILE] [--no-download] [--delete-zip] [--no-verify]
#
#   --data-dir DIR   where downloads go                      (default: data)
#   --zip FILE       use an already-downloaded readings zip
#   --no-download    don't download; use files already in --data-dir
#   --delete-zip     delete the readings zip after a successful filter
#   --no-verify      do not fail if the checksums differ from the expected ones (README)
#
# Data: Low Carbon London, UK Power Networks, via the London Datastore (CC-BY).
set -eu

DATA_DIR=data
ZIP=""
DOWNLOAD=1
DELETE_ZIP=0
VERIFY=1

BASE=https://data.london.gov.uk/download/vqm0d
ZIP_URL="$BASE/04feba67-f1a3-4563-98d0-f3071e3d56d1/Partitioned%20LCL%20Data.zip"
TARIFF_URL="$BASE/14855047-44c2-4856-8a48-e5649200e6ce/Tariffs.xlsx"

die() { echo "ERROR: $*" >&2; exit 1; }
step() { echo; echo "==== $* ===="; }

while [ $# -gt 0 ]; do
  case $1 in
    --data-dir) DATA_DIR=$2; shift ;;
    --zip) ZIP=$2; shift ;;
    --no-download) DOWNLOAD=0 ;;
    --delete-zip) DELETE_ZIP=1 ;;
    --no-verify) VERIFY=0 ;;
    -h|--help) sed -n '2,22p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) die "unknown option: $1 (see --help)" ;;
  esac
  shift
done

for t in unzip awk sha256sum; do command -v $t >/dev/null || die "'$t' is required"; done
mkdir -p "$DATA_DIR"
OUT=$DATA_DIR/lcl_dtou_2013.csv
TARIFF=$DATA_DIR/tariffs.xlsx
MANIFEST=$DATA_DIR/data-manifest.txt
[ -n "$ZIP" ] || ZIP=$DATA_DIR/LCL-partitioned.zip

fetch() {   # fetch URL DEST: resumable, with curl or wget
  if command -v curl >/dev/null; then
    curl -fL --retry 3 -C - -o "$2" "$1"
  elif command -v wget >/dev/null; then
    wget -c -O "$2" "$1"
  else
    die "need curl or wget to download"
  fi
}

zip_ok() { [ -s "$1" ] && unzip -tq "$1" >/dev/null 2>&1; }

# ---- 1. downloads -------------------------------------------------------
step "Tariff schedule"
if [ -s "$TARIFF" ]; then
  echo "$TARIFF already present"
elif [ "$DOWNLOAD" = 1 ]; then
  fetch "$TARIFF_URL" "$TARIFF"
else
  die "$TARIFF missing (remove --no-download, or copy it here)"
fi
# An .xlsx is a zip archive: catch an HTML error page saved under that name.
zip_ok "$TARIFF" || die "$TARIFF is not a valid .xlsx (download error page?); delete it and rerun"

step "Readings zip (~760 MB)"
if zip_ok "$ZIP"; then
  echo "$ZIP already complete"
elif [ "$DOWNLOAD" = 1 ]; then
  avail=$(df -Pk "$(dirname "$ZIP")" | awk 'NR == 2 { print int($4 / 1024 / 1024) }')
  [ "${avail:-0}" -ge 2 ] || echo "warning: only ${avail} GB free; the zip plus output need ~2 GB"
  fetch "$ZIP_URL" "$ZIP"
  zip_ok "$ZIP" || die "$ZIP is incomplete or corrupt; rerun to resume the download"
else
  die "$ZIP missing or incomplete (remove --no-download, or pass --zip FILE)"
fi

# ---- 2. filter straight from the zip -------------------------------------
step "Filtering dToU households, 2013"
unzip -Z1 "$ZIP" | grep -i '\.csv$' > "$DATA_DIR/.csv-list" || true
nfiles=$(wc -l < "$DATA_DIR/.csv-list")
[ "$nfiles" -gt 0 ] || die "no CSV files inside $ZIP"
echo "$nfiles CSV file(s) in the zip"

# Check the column layout before trusting field positions.
header=$(unzip -p "$ZIP" "$(head -1 "$DATA_DIR/.csv-list")" | head -1 | tr -d '\r')
case $header in
  LCLid,stdorToU,DateTime,KWH/hh*) ;;
  *) die "unexpected CSV header: '$header' (expected LCLid,stdorToU,DateTime,KWH/hh ...)" ;;
esac

tmp=$OUT.partial
printf '%s\n' "$header" > "$tmp"
# Keep dToU rows in 2013, plus 2014-01-01 00:00 (under end-of-interval stamps,
# that reading closes the last half-hour of 2013). Header lines repeated in each
# file are dropped because their 2nd field is not "ToU".
unzip -C -p "$ZIP" '*.csv' | tr -d '\r' \
  | awk -F, '$2 == "ToU" && ($3 ~ /^2013-/ || $3 ~ /^2014-01-01 00:00:00/)' >> "$tmp"
rm -f "$DATA_DIR/.csv-list"
mv "$tmp" "$OUT"

# ---- 3. verify and record ---------------------------------------------------
step "Verifying"
rows=$(( $(wc -l < "$OUT") - 1 ))
households=$(tail -n +2 "$OUT" | cut -d, -f1 | sort -u | wc -l)
first=$(tail -n +2 "$OUT" | cut -d, -f3 | sort | head -1)
last=$(tail -n +2 "$OUT" | cut -d, -f3 | sort | tail -1)
[ "$rows" -gt 0 ] || die "filter produced no rows; is the group label exactly 'ToU'? Check: unzip -p $ZIP | cut -d, -f2 | sort | uniq -c"
echo "$rows readings from $households dToU households ($first ... $last)"
[ "$households" -ge 500 ] || echo "warning: fewer dToU households than expected (~1,100); check the filter"

{
  echo "Low Carbon London data for lcl-billing ($(date -Is))"
  echo "source: London Datastore, SmartMeter Energy Consumption Data in London Households (CC-BY, UK Power Networks)"
  echo "readings zip: $ZIP_URL"
  echo "tariffs:      $TARIFF_URL"
  echo
  echo "filter: stdorToU == ToU; DateTime in 2013 (+ 2014-01-01 00:00:00 end stamp)"
  echo "result: $rows rows, $households households, $first .. $last"
  echo
  echo "sha256 / bytes:"
  for f in "$ZIP" "$TARIFF" "$OUT"; do
    [ -f "$f" ] && printf '  %s  %s  %s\n' "$(sha256sum "$f" | cut -d' ' -f1)" "$(stat -c %s "$f")" "$f"
  done
} > "$MANIFEST"
echo "checksums and counts written to $MANIFEST"

# ---- 4. check against the expected checksums -------------------------------
# SHA-256 of the files as downloaded in November 2026 (README, "Expected checksums"). The filtered CSV and the
# tariff schedule must match. The zip is only compared: if the London Datastore repackages it, its checksum
# changes but the filtered CSV does not.
step "Checking checksums"
SHA_ZIP=149a6a9c43c622fd0a14b7d11be055665317d3018d9fb7e1043bd51420bfaea5
SHA_TARIFF=8a2eff6dcb737aee96cfa6c357d2947604d7f812896405c2ab5f98433d2cb150
SHA_CSV=d0ca5d4692025b77a0d56990c79506e3047f5a3ce114cc03b2dc60e7cdc81c51
sha_of() { awk -v f="$1" '$3 == f { print $1 }' "$MANIFEST"; }
bad=0
check() {   # check FILE EXPECTED REQUIRED
  local got; got=$(sha_of "$1")
  if [ "$got" = "$2" ]; then echo "  ok        $1"
  elif [ "$3" = required ]; then echo "  MISMATCH  $1: sha256 $got, expected $2" >&2; bad=1
  else echo "  differs   $1 (sha256 $got; the zip may have been repackaged, the filtered CSV decides)"; fi
}
if [ "$VERIFY" = 1 ]; then
  check "$ZIP" "$SHA_ZIP" optional
  check "$TARIFF" "$SHA_TARIFF" required
  check "$OUT" "$SHA_CSV" required
  [ "$bad" = 0 ] || die "the data differ from the paper's (see above; --no-verify skips this check)"
  echo "data match the paper's checksums"
else
  echo "skipped (--no-verify)"
fi

if [ "$DELETE_ZIP" = 1 ]; then
  rm -f "$ZIP"; echo "deleted $ZIP (its checksum is kept in $MANIFEST)"
fi

step "Done"
echo "ready: $OUT and $TARIFF"
echo "next:  make harm security   (see README.md)"