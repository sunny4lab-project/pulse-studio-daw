# Bundled fonts

The app embeds these fonts so it looks the same on Windows, macOS and Linux.

| File | Source | License |
|---|---|---|
| `Inter-Regular.otf`, `Inter-SemiBold.otf` | Inter 3.19 ([rsms/inter release v3.19](https://github.com/rsms/inter/releases/tag/v3.19), `Inter-3.19.zip`, folder `Inter Desktop`), unmodified | SIL Open Font License 1.1 — `Inter-OFL.txt` |
| `JetBrainsMono-Medium-subset.ttf`, `JetBrainsMono-Bold-subset.ttf` | JetBrains Mono 2.304 | SIL Open Font License 1.1 — `JetBrainsMono-OFL.txt` |

Inter 3.19 is the version the Figma design uses: the outlines of 43 glyphs in the Main Mixer's text layers match it to
0.013 px or better (Inter 4.0: up to 0.5 px). Do not update it without checking the design. SHA-256:

| File | SHA-256 |
|---|---|
| `Inter-3.19.zip` (download) | `150ab6230d1762a57bebf35dfc04d606ff91598a31d785f7f100356ecdcc0032` |
| `Inter-Regular.otf` | `a7e791e8f5a0fb02b65663f7fca73e1d1ca9543f772ad480cbd76f4e3fe3f8cc` |
| `Inter-SemiBold.otf` | `8c1990b6012254ea2b487161697d107357dd0ee55811cfd91c8c11227bbef457` |

`Inter-OFL.txt` is the release's own `LICENSE.txt`. The Windows build and installer ship both licence files in
`licenses`. The JetBrains Mono files are subsets (Latin, Latin-1, Latin Extended-A, punctuation and the symbols the UI uses) to keep the binary and memory small; characters outside the subset fall back to the system font. Regenerate with fonttools:

```
pyftsubset <font> --unicodes="U+0020-007E,U+00A0-017F,U+0192,U+02C6,U+02DA,U+02DC,U+2010-2027,U+2030-203A,U+2044,U+20AC,U+2122,U+2190-2199,U+21BA,U+21BB,U+2212,U+2215,U+221E,U+2248,U+2260,U+2264,U+2265,U+2022,U+25A0,U+25B2-25BC,U+25C0,U+25CF,U+2713,U+2715,U+2026,U+00B7" --layout-features='kern,liga,calt,tnum,case,ss01' --name-IDs='*' --notdef-outline --output-file=<out>
```
