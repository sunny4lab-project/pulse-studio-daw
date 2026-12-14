#!/bin/bash
BIN="$1"; OUT="$2"; shift 2; mkdir -p "$OUT"; cd "$OUT"
b(){ name=$1; shift; xvfb-run -a "$BIN" --benchmark --broadcast-mix --seconds=10 "$@" >/dev/null 2>&1; mv PulseStudio-benchmark.json $name.json; }
for ch in 16 32 48 64 128; do b ch$ch-b256 --channels=$ch --block=256; done
for bl in 16 32 64 128 256 512; do b ch48-b$bl --channels=48 --block=$bl; done
for bl in 32 256; do b ai-ch48-b$bl --ai --channels=48 --block=$bl; done
b plug2-ch48-b64 --plugins=2 --channels=48 --block=64
# Phase 2 additions: monitor mixes, small buffers at every channel count, sandboxed plug-ins, paced realtime with probe
for ch in 16 32 48 64 128; do b mon4-ch$ch-b32 --channels=$ch --block=32 --monitors=4; done
for ch in 16 32 48 64 128; do b mon4-ch$ch-b16 --channels=$ch --block=16 --monitors=4; done
b mon8-ai-ch64-b32 --channels=64 --block=32 --monitors=8 --ai
b sandbox1-ch16-b64 --channels=16 --block=64 --plugins=1 --sandbox
b rt-probe-ch48-b32 --channels=48 --block=32 --monitors=4 --realtime --probe
b rt-probe-ch48-b16 --channels=48 --block=16 --monitors=4 --realtime --probe
echo DONE
