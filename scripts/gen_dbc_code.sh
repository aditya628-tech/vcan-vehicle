#!/bin/bash
set -e
cd "$(dirname "$0")/.."
if ! command -v cantools >/dev/null 2>&1 && [ -f .venv/bin/activate ]; then
    source .venv/bin/activate
fi
mkdir -p src/generated
cantools generate_c_source dbc/vehicle.dbc -o src/generated