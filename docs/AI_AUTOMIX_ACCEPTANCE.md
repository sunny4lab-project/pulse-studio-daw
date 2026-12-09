# AI Auto Mix — physical acceptance procedure

Candidate: branch `ai-automix`. Use the installer built from the qualified revision listed in
`AI_AUTOMIX_REPORT.md` (section *Cross-platform CI qualification*) and check its SHA-256 before
installing. Nothing here changes the frozen release candidate.

Two items stay open until this procedure is done on the show PC with real recordings:

1. **64-sample timing with AI on.** On a shared 2-vCPU VM, AI-on runs at 64 samples showed more
   late blocks (11, 14) than AI-off runs (8, 3). The VM cannot separate this from noise. It is
   **not resolved** until the show PC shows it either way.
2. **Listening approval.** Only synthetic stems have been compared. No mix quality is claimed.

## A. AI on / off timing on the show PC

Same build, same machine, mains power, high-performance power plan, other applications closed.
Every run uses the same workload; only `--ai` changes. Run **AI off and AI on alternately**, three
times each, at every buffer size. The benchmark writes `PulseStudio-benchmark.json` to the
current folder; keep each one.

Windows (PowerShell, in an empty folder):

```powershell
$exe = 'C:\Program Files\Pulse Studio\Pulse Studio.exe'   # adjust if installed elsewhere
foreach ($block in 64,128,256,512) { foreach ($run in 1..3) { foreach ($ai in $false,$true) {
  $a = @('--benchmark','--seconds=120','--channels=32','--plugins=1',"--block=$block",'--paced')
  if ($ai) { $a += '--ai' }
  Start-Process -FilePath $exe -ArgumentList $a -Wait -NoNewWindow
  $name = "bench-$block-$(if ($ai) {'ai-on'} else {'ai-off'})-$run.json"
  Move-Item PulseStudio-benchmark.json $name -Force
}}}
```

macOS / Ubuntu:

```bash
exe="/Applications/Pulse Studio.app/Contents/MacOS/Pulse Studio"   # Ubuntu: /opt/pulse-studio/Pulse Studio
for block in 64 128 256 512; do for run in 1 2 3; do for ai in off on; do
  extra=(); [[ $ai == on ]] && extra=(--ai)
  "$exe" --benchmark --seconds=120 --channels=32 --plugins=1 --block=$block --paced "${extra[@]}"
  mv PulseStudio-benchmark.json "bench-$block-ai-$ai-$run.json"
done; done; done
```

Use `--channels=` with the show's real channel count if it differs (the same value in every run).
Record per run: `callbackPercentOfDeadline` (mean, p99, p99_9, max, overDeadline),
`overDeadlineAtSeconds`, `contextSwitches`, `processCpuPercentOfAudioTime`, `residentMemory`,
and for AI-on runs `aiSideThread` (ticks, mean, max µs).

The benchmark exercises the full mixer on the show PC's CPU with a synthetic device. Then confirm
on the **real audio interface** (`SHOW_PC_RUNBOOK.md`, 10-minute stability pass) at the show
buffer size, once with AI Mix off and once with Broadcast Live (and FOH Live if it will be used),
noting any dropouts and the driver's reported xruns.

**Pass criteria (unchanged thresholds):** at each buffer size the show will use, AI-on runs have
no more over-deadline callbacks than AI-off runs beyond run-to-run spread, p99 below 50 % of the
deadline, no memory growth above 8 MB, and no audible dropout on the real device. If 64 samples
fails with AI on but passes with AI off, the result is recorded as a limitation (use 128 samples
with AI Mix, or leave AI Mix off at 64); the threshold is not changed.

## B. Recorded worship multitracks

### Folder layout (one folder per song or service section)

```
Sunday-Song1/
  Lead.wav  Choir1.wav  Choir2.wav  Pastor.wav  Keys.wav  Bass.wav  Drums.wav ...
  roles.txt       Lead=lead
                  Choir1=choir
                  Pastor=speech
                  Keys=keys
                  Bass=bass
                  Drums=drums
  manual.txt      Lead=-4      (the operator's fader positions as mixed on the day, dB)
                  Keys=-8 ...
  reference.txt   Lead=-3      (fader positions of the mix the operator approves, dB)
                  Keys=-10 ...
  settings.txt    profile=0          0 Worship band, 1 Speech and sermon, 2 Choir, 3 Concert
                  strength=balanced  gentle | balanced | strong
                  learn=reference    learn the balance from reference.txt (or none)
```

- Stems: WAV, one per console channel (mono or stereo), same sample rate and length, recorded
  pre-fader, from the same performance. Names in the text files are the file names without `.wav`.
- Keep 2–5 minutes per folder; include a quiet passage, a full-band passage, speech, and choir.
- Choose roles from: lead, speech, choir, backing, drums, bass, keys, guitar, general.

### Run

```
"Pulse Studio" --automix-compare "<folder>" "<output folder>"
```

The output contains `Mix A.wav`, `Mix B.wav`, `Mix C.wav` (manual, AI-balanced and reference in a
random order, all matched to −23 LUFS integrated), `KEY - open after listening.txt`,
`report.md`, `metrics.json` and `LISTENING_SHEET.md`.

### Blind listening

1. Listen on the show monitors at one fixed level, without opening the key.
2. Fill in `LISTENING_SHEET.md` for each mix: vocal intelligibility, instrumental presence, choir
   balance, musical dynamics, stability (no audible pumping or wandering), noise, excessive
   ducking, overall preference — and any moment where a mix went wrong (time in the file).
3. Then open the key and compare with `report.md`.
4. A second listener is recommended. Keep the sheets with the folder.

### Approval

AI Mix is acceptable for a mixer and content type only when, across the recorded folders, the
AI-balanced mix is judged at least as good as the manual mix on vocal intelligibility and has no
stability, noise or ducking complaint. Record the decision, listener names and folders in
`HARDWARE_ACCEPTANCE.md`. Objective numbers do not approve a mix.

## C. Sign-off record

| Item | Machine / folders | Result | Date | By |
| --- | --- | --- | --- | --- |
| Installer SHA-256 matches the qualification record | | | | |
| AI on/off at 64 samples | | | | |
| AI on/off at 128 samples | | | | |
| AI on/off at 256 samples | | | | |
| AI on/off at 512 samples | | | | |
| Real device stability, AI off / Broadcast Live / FOH Live | | | | |
| Recorded multitrack comparisons (folders) | | | | |
| Blind listening approval | | | | |
