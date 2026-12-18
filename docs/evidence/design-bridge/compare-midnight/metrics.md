# Native capture vs Figma render (1672x941)

Figma render: `main-mixer-midnight.png`. Lower is closer for mean, >32, coarse and blocks; higher is closer for edge IoU.

| Capture | Area | Mean diff | Pixels >32 | Coarse 1/8 | Blocks >24 | Edge IoU |
|---|---|---|---|---|---|---|
| before | whole | 11.70 | 9.38% | 9.10 | 11.95% | 49.0% |
| before | header | 22.17 | 17.51% | 15.97 | 19.78% | 57.2% |
| before | master | 14.06 | 12.85% | 11.41 | 14.58% | 46.0% |
| before | rail | 8.73 | 2.99% | 6.07 | 0.65% | 91.9% |
| before | sections | 29.26 | 13.04% | 27.96 | 60.19% | 17.8% |
| before | strips | 15.84 | 15.91% | 11.42 | 15.11% | 51.1% |
| bridge | whole | 3.58 | 2.91% | 3.09 | 3.42% | 90.2% |
| bridge | header | 3.96 | 3.83% | 2.33 | 2.39% | 93.1% |
| bridge | master | 5.47 | 4.41% | 4.99 | 6.77% | 82.5% |
| bridge | rail | 0.86 | 1.06% | 0.29 | 0.00% | 98.3% |
| bridge | sections | 3.06 | 3.36% | 2.24 | 2.66% | 96.6% |
| bridge | strips | 5.83 | 5.25% | 5.18 | 6.52% | 89.9% |
