#!/usr/bin/env bash
set -euo pipefail
python tools/release.py
npm run build
node tools/site-url.mjs
test -s site/app.js
test -s site/firmware/spf-i-v19.bin
test -s site/firmware/SPFI.UPD
