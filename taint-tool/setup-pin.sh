#!/usr/bin/env bash
# Download Intel Pin 3.14 (build 98223, gcc, Linux) and unpack it into this folder, around the instruction
# tagging tool in source/tools/InsnTagging/. The artifact ships only the tool: the Pin licence (Intel EULA,
# licensing/redist.txt in the kit) allows redistributing source/tools/ and source/launcher/, not the kit.
# Downloading Pin means accepting Intel's licence for it.
#
#   ./setup-pin.sh [KIT.tar.gz]     (default: download the kit from Intel)
#
# Afterwards this folder is a Pin kit root (./pin, intel64/, extras/, source/tools/Config/, ...), which is
# what scripts/paths.sh expects as PIN_DIR.
set -eu
cd "$(dirname "$0")"
KIT=pin-3.14-98223-gb010a12c6-gcc-linux
URL=${PIN_URL:-https://software.intel.com/sites/landingpage/pintool/downloads/$KIT.tar.gz}
VERSION=pin-3.14-98223-b010a12c6        # what `pin -version` prints for this kit

die() { echo "ERROR: $*" >&2; exit 1; }
if [ -x pin ] && ./pin -version 2>/dev/null | grep -q "$VERSION"; then
  echo "Pin is already set up ($VERSION)"; exit 0
fi

tarball=${1:-$KIT.tar.gz}
if [ ! -s "$tarball" ]; then
  echo "downloading $URL"
  if command -v curl > /dev/null; then curl -fL --retry 3 -o "$tarball.part" "$URL"
  elif command -v wget > /dev/null; then wget -O "$tarball.part" "$URL"
  else die "need curl or wget (or download $URL yourself and pass it as an argument)"; fi
  mv "$tarball.part" "$tarball"
fi

# Unpack the kit's top-level folder into this one. Files that are already here (the tool, this script and
# the README) are kept.
tar -xzf "$tarball" --strip-components=1 --skip-old-files || die "could not unpack $tarball"
./pin -version 2>/dev/null | grep -q "$VERSION" || die "unpacked kit is not $VERSION; the tags were made with that version"
echo "Pin set up in $(pwd) ($VERSION). Build the tool with source/tools/InsnTagging/build_tool.sh"
