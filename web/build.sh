#!/bin/sh
# Builds web/flds-engine.js (the DS synth engines compiled to WebAssembly).
# Run inside the emscripten/emsdk container from the repo root.
set -e
emcc -O2 -Iinclude source/synth.c source/samples.c web/api.c -lm \
  -s MODULARIZE=1 -s EXPORT_NAME=FLDSEngine -s SINGLE_FILE=1 -s ALLOW_MEMORY_GROWTH=1 \
  -s ENVIRONMENT=web \
  -s EXPORTED_FUNCTIONS='["_api_plugin_buf","_api_wave_buf","_api_file_buf","_api_plugin_size","_api_file_size","_api_out_buf","_api_loop","_api_rate","_api_tonal","_api_render","_api_to_file","_api_from_file","_api_wave_preset","_api_meta","_malloc","_free"]' \
  -s EXPORTED_RUNTIME_METHODS='["UTF8ToString","HEAPU8","HEAP8","HEAP16"]' \
  -o web/flds-engine.js
echo "built web/flds-engine.js"
