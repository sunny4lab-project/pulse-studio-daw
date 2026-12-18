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
| bridge | whole | 1.03 | 0.53% | 0.64 | 0.01% | 97.8% |
| bridge | header | 2.38 | 2.53% | 0.51 | 0.00% | 97.2% |
| bridge | master | 0.72 | 0.47% | 0.38 | 0.00% | 98.7% |
| bridge | rail | 0.79 | 1.06% | 0.26 | 0.00% | 98.3% |
| bridge | sections | 1.59 | 1.92% | 0.37 | 0.00% | 98.6% |
| bridge | strips | 0.83 | 0.51% | 0.44 | 0.00% | 98.3% |
