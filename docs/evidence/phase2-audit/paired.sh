#!/bin/bash
set -eu
mkdir -p paired
cd paired
for rep in 1 2 3; do
 order="before final"
 if test "$rep" = 2; then order="final before"; fi
 for spec in '48 32 0' '48 32 4' '128 16 8' '128 256 4'; do
  read -r channels block mixes <<< "$spec"
  for bin in $order; do
   "../$bin" --benchmark --seconds=5 --broadcast-mix --channels="$channels" --block="$block" --monitors="$mixes" >>console 2>&1
   mv PulseStudio-benchmark.json "$bin-$channels-$block-$mixes-$rep.json"
  done
 done
done
