# Bundled fonts

The app embeds these fonts so it looks the same on Windows, macOS and Linux.

| File | Source | License |
|---|---|---|
| `Inter-Regular-subset.otf`, `Inter-SemiBold-subset.otf` | Inter 4.0 (rsms/inter) | SIL Open Font License 1.1 — `Inter-OFL.txt` |
| `JetBrainsMono-Medium-subset.ttf`, `JetBrainsMono-Bold-subset.ttf` | JetBrains Mono 2.304 | SIL Open Font License 1.1 — `JetBrainsMono-OFL.txt` |

The files are subsets (Latin, Latin-1, Latin Extended-A, punctuation and the symbols the UI uses) to keep the binary and memory small; characters outside the subset fall back to the system font. Regenerate with fonttools:

```
pyftsubset <font> --unicodes="U+0020-007E,U+00A0-017F,U+0192,U+02C6,U+02DA,U+02DC,U+2010-2027,U+2030-203A,U+2044,U+20AC,U+2122,U+2190-2199,U+21BA,U+21BB,U+2212,U+2215,U+221E,U+2248,U+2260,U+2264,U+2265,U+2022,U+25A0,U+25B2-25BC,U+25C0,U+25CF,U+2713,U+2715,U+2026,U+00B7" --layout-features='kern,liga,calt,tnum,case,ss01' --name-IDs='*' --notdef-outline --output-file=<out>
```
