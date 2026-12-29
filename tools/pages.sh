#!/usr/bin/env bash
set -euo pipefail
python -m venv .pages-venv
source .pages-venv/bin/activate
python -m pip install -q platformio==6.1.19 esptool==4.11.0
pio run -d firmware
python tools/release.py
npm run build
test -s site/app.js
test -s site/firmware/spe-i-v11.bin
