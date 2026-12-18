# Native capture vs Figma render (1672x941)

Figma render: `main-mixer-silver.png`. Lower is closer for mean, >32, coarse and blocks; higher is closer for edge IoU.

| Capture | Area | Mean diff | Pixels >32 | Coarse 1/8 | Blocks >24 | Edge IoU |
|---|---|---|---|---|---|---|
| before | whole | 14.47 | 11.22% | 10.34 | 14.31% | 51.4% |
| before | header | 18.88 | 18.21% | 13.02 | 19.38% | 55.8% |
| before | master | 21.30 | 16.35% | 15.96 | 18.85% | 47.6% |
| before | rail | 6.31 | 4.48% | 3.54 | 1.30% | 87.8% |
| before | sections | 34.60 | 15.42% | 27.13 | 53.81% | 14.9% |
| before | strips | 22.33 | 19.21% | 15.60 | 21.51% | 57.6% |
| bridge | whole | 1.76 | 1.77% | 1.22 | 0.61% | 90.8% |
| bridge | header | 3.27 | 3.43% | 1.25 | 0.32% | 98.3% |
| bridge | master | 2.55 | 3.36% | 1.99 | 1.98% | 88.2% |
| bridge | rail | 0.85 | 1.04% | 0.26 | 0.00% | 98.2% |
| bridge | sections | 3.54 | 3.63% | 2.27 | 1.44% | 95.8% |
| bridge | strips | 2.30 | 2.75% | 1.55 | 0.85% | 88.9% |
