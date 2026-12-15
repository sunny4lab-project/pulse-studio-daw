#!/bin/bash
# Interleaved A/B benchmark: dc3f2a7 vs audit build. Usage: ab.sh OUTDIR
out=$1; mkdir -p "$out"; cd "$out"
A="/home/user/build-dc3/PulseStudio_artefacts/Release/Pulse Studio"
B="/home/user/build-base/PulseStudio_artefacts/Release/Pulse Studio"
declare -A S
S[s1]="--channels=48 --block=32"
S[s2]="--channels=48 --block=64 --plugins=1 --broadcast-mix --monitors=4"
S[s3]="--channels=128 --block=256 --broadcast-mix"
S[s4]="--channels=16 --block=64 --plugins=1 --sandbox"
S[s5]="--channels=32 --block=128 --ai --broadcast-mix"
for run in 1 2 3; do
 for s in s1 s2 s3 s4 s5; do
  for b in A B; do
   exe=$A; [ $b = B ] && exe=$B
   d="$s-$b-$run"; mkdir -p $d; (cd $d && timeout 120 xvfb-run -a "$exe" --benchmark --seconds=8 ${S[$s]} > summary.txt 2>/dev/null)
  done
 done
done
