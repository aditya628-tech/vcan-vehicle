#!/bin/bash
set -e
cd "$(dirname "$0")/.."
source .venv/bin/activate
mkdir -p src/generated
cantools generate_c_source dbc/vehicle.dbc -o src/generated