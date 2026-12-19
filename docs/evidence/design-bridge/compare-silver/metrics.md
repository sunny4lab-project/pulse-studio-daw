# Native capture vs Figma render (1672x941)

Figma render: `main-mixer-silver.png`. Lower is closer for mean, >32, coarse and blocks; higher is closer for edge IoU.

| Capture | Area | Mean diff | Pixels >32 | Coarse 1/8 | Blocks >24 | Edge IoU |
|---|---|---|---|---|---|---|
| before | whole | 14.41 | 11.18% | 10.29 | 14.18% | 50.5% |
| before | header | 18.67 | 17.94% | 12.82 | 19.06% | 55.9% |
| before | master | 21.23 | 16.32% | 15.91 | 18.85% | 47.5% |
| before | rail | 6.31 | 4.48% | 3.54 | 1.30% | 87.8% |
| before | sections | 34.16 | 15.17% | 26.69 | 53.73% | 14.9% |
| before | strips | 22.30 | 19.21% | 15.58 | 21.40% | 57.4% |
| bridge | whole | 0.69 | 0.15% | 0.46 | 0.00% | 93.8% |
| bridge | header | 0.64 | 0.42% | 0.28 | 0.00% | 99.2% |
| bridge | master | 0.60 | 0.11% | 0.32 | 0.00% | 92.5% |
| bridge | rail | 0.79 | 1.05% | 0.27 | 0.00% | 98.2% |
| bridge | sections | 0.60 | 0.22% | 0.19 | 0.00% | 99.3% |
| bridge | strips | 0.73 | 0.17% | 0.37 | 0.00% | 93.2% |
