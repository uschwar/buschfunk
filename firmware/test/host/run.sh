#!/usr/bin/env bash
# Builds and runs the PC tests of the Buschfunk logic (only needs g++).
set -euo pipefail
cd "$(dirname "$0")"
CORE=../../lib/bfcore
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Wno-unused-parameter -g -fsanitize=address,undefined \
    -I "$CORE" test_core.cpp "$CORE"/*.cpp -o build/test_core
./build/test_core
