# Native capture vs Figma render (1672x941)

Figma render: `main-mixer-midnight.png`. Lower is closer for mean, >32, coarse and blocks; higher is closer for edge IoU.

| Capture | Area | Mean diff | Pixels >32 | Coarse 1/8 | Blocks >24 | Edge IoU |
|---|---|---|---|---|---|---|
| before | whole | 11.31 | 8.94% | 8.70 | 11.26% | 48.5% |
| before | header | 22.27 | 17.56% | 15.92 | 19.94% | 57.1% |
| before | master | 13.10 | 11.82% | 10.46 | 13.02% | 46.1% |
| before | rail | 8.73 | 2.99% | 6.07 | 0.65% | 91.9% |
| before | sections | 29.47 | 12.76% | 28.07 | 61.35% | 17.6% |
| before | strips | 14.97 | 14.94% | 10.58 | 13.71% | 51.9% |
| bridge | whole | 1.51 | 1.07% | 1.15 | 0.64% | 96.4% |
| bridge | header | 3.50 | 3.46% | 1.91 | 1.28% | 96.1% |
| bridge | master | 1.35 | 1.05% | 1.06 | 1.04% | 97.2% |
| bridge | rail | 0.86 | 1.06% | 0.29 | 0.00% | 98.3% |
| bridge | sections | 2.99 | 3.36% | 2.27 | 2.17% | 96.1% |
| bridge | strips | 1.57 | 1.40% | 1.12 | 0.79% | 97.1% |
