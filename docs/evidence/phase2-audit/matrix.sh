#!/bin/bash
set -eu
bin=$(realpath "$1")
mkdir -p "$2"; cd "$2"
run(){
 name=$1; shift
 "$bin" --benchmark --broadcast-mix --seconds=4 "$@" >>console 2>&1 || echo "$name" >>errors
 mv PulseStudio-benchmark.json "$name.json"
}
for ch in 16 32 48 64 128; do
 for n in 16 32 64 128 256 512; do
  run plain-$ch-$n --channels=$ch --block=$n
  run loaded-$ch-$n --channels=$ch --block=$n --monitors=4 --ai --plugins=1
 done
done
for n in 16 32 64; do
 run paced-$n --channels=48 --block=$n --monitors=8 --ai --plugins=1 --paced --probe
done
run sandbox --channels=16 --block=64 --plugins=1 --sandbox --monitors=2
