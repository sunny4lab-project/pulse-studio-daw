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
| bridge | whole | 1.28 | 0.54% | 0.89 | 0.00% | 97.2% |
| bridge | header | 2.42 | 2.54% | 0.53 | 0.00% | 97.1% |
| bridge | master | 0.75 | 0.51% | 0.32 | 0.00% | 98.2% |
| bridge | rail | 0.83 | 1.05% | 0.26 | 0.00% | 98.3% |
| bridge | sections | 1.63 | 1.92% | 0.41 | 0.00% | 98.4% |
| bridge | strips | 0.84 | 0.54% | 0.42 | 0.00% | 97.3% |
