#!/usr/bin/env bash
set -euo pipefail

# Assemble an installable Wii U WUP directory from a prepared CCM tree.
# The tree must contain code/, content/ and meta/. No game data or console
# encryption keys are stored in this repository.

usage() {
  cat <<'EOF'
Usage:
  NUSPACKER_JAR=/path/NUSPacker.jar \
  WIIU_ENCRYPTION_KEY=<32-hex-title-key> \
  WIIU_COMMON_KEY=<32-hex-common-key> \
  tools/package_wup.sh <prepared-ccm-directory> [output.wup]

The input directory must contain:
  code/       built Castlevania RPX and a valid app.xml
  content/    the user's own prepared game/ directory
  meta/       title metadata and artwork

The output is a WUP install directory (title.tik/title.tmd/title.cert
and encrypted .app/.h3 content), not a standalone RPX.
EOF
}

fail() { echo "package_wup: $*" >&2; exit 1; }

[[ $# -ge 1 && $# -le 2 ]] || { usage >&2; exit 2; }
input=$(cd "$1" && pwd)
output=${2:-"$(pwd)/dist/CastlevaniaReBirth-WiiU.wup"}
output=$(realpath -m "$output")
jar=${NUSPACKER_JAR:-}
title_key=${WIIU_ENCRYPTION_KEY:-}
common_key=${WIIU_COMMON_KEY:-}

[[ -n "$jar" && -f "$jar" ]] || fail "set NUSPACKER_JAR to an existing NUSPacker.jar"
[[ "$title_key" =~ ^[[:xdigit:]]{32}$ ]] || fail "WIIU_ENCRYPTION_KEY must be 32 hexadecimal characters"
[[ "$common_key" =~ ^[[:xdigit:]]{32}$ ]] || fail "WIIU_COMMON_KEY must be 32 hexadecimal characters"

for dir in code content meta; do
  [[ -d "$input/$dir" ]] || fail "missing required directory: $input/$dir"
done
[[ -f "$input/code/app.xml" ]] || fail "missing code/app.xml"
[[ -f "$input/meta/meta.xml" ]] || fail "missing meta/meta.xml"
find "$input/code" -maxdepth 1 -type f \( -name '*.rpx' -o -name '*.elf' \) -print -quit | grep -q . \
  || fail "code/ must contain the built Wii U executable (.rpx)"
[[ -d "$input/content/game" ]] || fail "content/game is missing; prepare it from your own legally obtained WiiWare WAD"

# Never let the final destination or temporary build directory damage the input tree.
case "$output/" in "$input/"*) fail "output must be outside the prepared input directory" ;; esac
[[ "$output" != "/" ]] || fail "refusing to replace filesystem root"

# NUSPacker writes a directory of installable NUS files. Use a temporary
# sibling so a failed run never leaves a half-written final package.
parent=$(dirname "$output")
mkdir -p "$parent"
tmp=$(mktemp -d "$parent/.wup-build.XXXXXX")
cleanup() { rm -rf "$tmp"; }
trap cleanup EXIT

java -jar "$jar" \
  -in "$input" \
  -out "$tmp/package" \
  -encryptionKey "$title_key" \
  -encryptKeyWith "$common_key"

pkg="$tmp/package"
[[ -d "$pkg" ]] || fail "NUSPacker did not create its output directory"
[[ -f "$pkg/title.tmd" ]] || fail "WUP is missing title.tmd"
[[ -f "$pkg/title.tik" ]] || fail "WUP is missing title.tik"
[[ -f "$pkg/title.cert" ]] || fail "WUP is missing title.cert"
find "$pkg" -maxdepth 1 -type f -name '*.app' -print -quit | grep -q . \
  || fail "WUP contains no encrypted .app content"

# Replace only after NUSPacker completed and basic structure checks passed.
rm -rf "$output"
mv "$pkg" "$output"
echo "WUP package created: $output"
echo "Copy this directory into SD:/install/ for a compatible WUP installer."
