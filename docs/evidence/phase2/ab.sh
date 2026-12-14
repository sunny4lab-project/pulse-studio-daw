#!/bin/bash
OUT=/tmp/p2/ab; mkdir -p $OUT; cd $OUT
for rep in 1 2 3; do
 for cfg in "48 32" "48 64" "48 256" "128 256" "128 32"; do set -- $cfg
  for bin in base p2; do xvfb-run -a /tmp/p2/PulseStudio-$bin --benchmark --broadcast-mix --seconds=6 --channels=$1 --block=$2 >/dev/null 2>&1; mv PulseStudio-benchmark.json $bin-ch$1-b$2-r$rep.json; done
 done
done
echo DONE
