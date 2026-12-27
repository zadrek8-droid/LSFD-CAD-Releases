#!/bin/sh
set -eu
revision=91cad51170dc346986eccefdc2dd33a9da36ead9
file=qwen2.5-1.5b-instruct-q4_k_m.gguf
sha=6a1a2eb6d15622bf3c96857206351ba97e1af16c30d7a74ee38970e434e9407e
cd /models
valid() { printf '%s  %s\n' "$sha" "$1" | sha256sum --check --status; }
if [ -f "$file" ] && valid "$file"; then exit 0; fi
# Create the downloaded file on the volume so the final rename is atomic.
tmp=$(mktemp "./$file.XXXXXXXX")
trap 'rm -f "$tmp"' EXIT
curl --fail --location --retry 3 --max-time 1200 --output "$tmp" \
  "https://huggingface.co/Qwen/Qwen2.5-1.5B-Instruct-GGUF/resolve/$revision/$file"
valid "$tmp"
mv -f "$tmp" "$file"
