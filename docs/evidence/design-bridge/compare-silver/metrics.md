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
| bridge | whole | 0.93 | 0.50% | 0.52 | 0.00% | 93.7% |
| bridge | header | 2.38 | 2.53% | 0.54 | 0.00% | 98.7% |
| bridge | master | 0.79 | 0.45% | 0.39 | 0.00% | 92.2% |
| bridge | rail | 0.79 | 1.05% | 0.27 | 0.00% | 98.2% |
| bridge | sections | 1.73 | 1.91% | 0.40 | 0.00% | 98.9% |
| bridge | strips | 0.89 | 0.46% | 0.44 | 0.00% | 93.1% |
