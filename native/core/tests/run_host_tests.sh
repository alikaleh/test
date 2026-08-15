#!/usr/bin/env sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
OUT="$ROOT/tests/audio_core_tests"

c++ -std=c++20 -Wall -Wextra -Werror -pedantic \
  -I"$ROOT/include" \
  "$ROOT/src/output_truth.cpp" \
  "$ROOT/src/engine.cpp" \
  "$ROOT/src/wav_decoder.cpp" \
  "$ROOT/src/pcm_ring_buffer.cpp" \
  "$ROOT/tests/test_main.cpp" \
  "$ROOT/tests/test_wav_decoder.cpp" \
  "$ROOT/tests/test_pcm_ring_buffer.cpp" \
  -o "$OUT"

"$OUT"
