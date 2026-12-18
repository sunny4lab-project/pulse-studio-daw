# Native capture vs Figma render (1672x941)

Figma render: `main-mixer-silver.png`. Lower is closer for mean, >32, coarse and blocks; higher is closer for edge IoU.

| Capture | Area | Mean diff | Pixels >32 | Coarse 1/8 | Blocks >24 | Edge IoU |
|---|---|---|---|---|---|---|
| before | whole | 14.64 | 11.29% | 10.46 | 14.61% | 51.4% |
| before | header | 18.80 | 18.16% | 13.07 | 19.46% | 55.7% |
| before | master | 21.49 | 16.43% | 16.14 | 19.58% | 47.6% |
| before | rail | 6.31 | 4.48% | 3.54 | 1.30% | 87.8% |
| before | sections | 34.30 | 14.72% | 27.63 | 50.63% | 16.2% |
| before | strips | 22.79 | 19.45% | 15.87 | 22.32% | 57.6% |
| bridge | whole | 3.60 | 3.93% | 2.69 | 3.46% | 86.0% |
| bridge | header | 3.74 | 3.79% | 1.72 | 1.44% | 94.9% |
| bridge | master | 8.79 | 9.85% | 7.72 | 9.38% | 76.2% |
| bridge | rail | 0.85 | 1.04% | 0.26 | 0.00% | 98.2% |
| bridge | sections | 3.82 | 4.17% | 2.32 | 1.65% | 96.1% |
| bridge | strips | 5.81 | 7.00% | 4.26 | 6.25% | 83.4% |
