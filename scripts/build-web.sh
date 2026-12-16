#!/usr/bin/env bash
# Builds the website: compiles the C++ engines to WebAssembly and assembles the static site in ./dist.
# Used by the GitHub Actions workflow; also works on macOS/Linux with the Emscripten SDK activated.
set -euo pipefail
cd "$(dirname "$0")/.."

rm -rf dist
mkdir -p dist/wasm

em++ -std=c++17 -O2 -fexceptions \
  src/wasm_main.cpp src/api.cpp src/api_games.cpp src/card.cpp src/hand.cpp src/strategy.cpp src/game.cpp \
  src/simulator.cpp src/roulette.cpp src/poker_eval.cpp src/poker.cpp \
  -I src -o dist/wasm/royale.js \
  -s MODULARIZE=1 -s EXPORT_ES6=1 -s EXPORT_NAME=createRoyale \
  -s EXPORTED_FUNCTIONS=_bj_request,_bj_status -s EXPORTED_RUNTIME_METHODS=cwrap \
  -s ALLOW_MEMORY_GROWTH=1 -s ENVIRONMENT=web

cp -R web/. dist/
cp -R deploy/. dist/
sed -i 's/name="royale-backend" content="auto"/name="royale-backend" content="wasm"/' dist/index.html
touch dist/.nojekyll
echo "Built dist/ ($(du -sh dist | cut -f1))"
