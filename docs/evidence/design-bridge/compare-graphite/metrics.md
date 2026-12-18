# Native capture vs Figma render (1672x941)

Figma render: `main-mixer-graphite.png`. Lower is closer for mean, >32, coarse and blocks; higher is closer for edge IoU.

| Capture | Area | Mean diff | Pixels >32 | Coarse 1/8 | Blocks >24 | Edge IoU |
|---|---|---|---|---|---|---|
| before | whole | 9.69 | 7.00% | 7.41 | 8.80% | 48.3% |
| before | header | 18.49 | 12.58% | 12.86 | 19.54% | 57.0% |
| before | master | 10.73 | 9.20% | 8.17 | 11.35% | 46.2% |
| before | rail | 3.95 | 2.67% | 1.56 | 0.65% | 91.9% |
| before | sections | 27.05 | 12.51% | 26.43 | 33.28% | 17.5% |
| before | strips | 12.19 | 11.56% | 8.28 | 11.89% | 51.6% |
| bridge | whole | 1.76 | 1.08% | 1.39 | 0.62% | 96.2% |
| bridge | header | 3.51 | 3.44% | 1.90 | 1.28% | 96.0% |
| bridge | master | 1.30 | 1.08% | 0.94 | 1.25% | 96.6% |
| bridge | rail | 0.86 | 1.05% | 0.29 | 0.00% | 98.3% |
| bridge | sections | 3.00 | 3.39% | 2.27 | 1.60% | 96.1% |
| bridge | strips | 1.57 | 1.42% | 1.10 | 0.79% | 96.8% |
