#!/usr/bin/env bash
# Build the native game in the installer's private scratch tree.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
media=$(realpath -- "$1")
python3 -m venv .venv
.venv/bin/python -m pip install --disable-pip-version-check --no-index --find-links wheels -r requirements.txt
.venv/bin/python scripts/dev_disc_inputs.py "$media"
.venv/bin/python scripts/prepare.py "$media/GPOLICE.EXE" local/original-v2.gpn
sh scripts/lift.sh "$media/GPOLICE.EXE"
python3 scripts/export_vehicle_shadows.py --source "$media" --output src/render/shadows/vehicle_sources.c --manifest evidence/vehicle-shadow-sources.json
python3 scripts/catalog_bloom.py --data "$media"
python3 scripts/catalog_bloom_gamma.py --data "$media"
python3 scripts/catalog_smoke.py --data "$media" --header src/render/smoke_catalog.h --evidence evidence/smoke-catalog.json
sha256sum --check disc-tables.sha256
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --target gpolice-native --parallel "${GP_BUILD_JOBS:-2}"
