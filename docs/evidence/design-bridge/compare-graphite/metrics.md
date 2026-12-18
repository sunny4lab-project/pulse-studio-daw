# Native capture vs Figma render (1672x941)

Figma render: `main-mixer-graphite.png`. Lower is closer for mean, >32, coarse and blocks; higher is closer for edge IoU.

| Capture | Area | Mean diff | Pixels >32 | Coarse 1/8 | Blocks >24 | Edge IoU |
|---|---|---|---|---|---|---|
| before | whole | 10.10 | 7.44% | 7.83 | 9.52% | 48.9% |
| before | header | 18.38 | 12.52% | 12.89 | 19.46% | 57.2% |
| before | master | 11.74 | 10.23% | 9.17 | 12.92% | 46.1% |
| before | rail | 3.95 | 2.67% | 1.56 | 0.65% | 91.9% |
| before | sections | 26.74 | 12.76% | 26.09 | 29.31% | 17.7% |
| before | strips | 13.08 | 12.52% | 9.13 | 13.25% | 50.7% |
| bridge | whole | 3.88 | 2.88% | 3.40 | 3.32% | 89.9% |
| bridge | header | 3.99 | 3.80% | 2.34 | 2.31% | 93.0% |
| bridge | master | 5.43 | 4.30% | 4.91 | 6.77% | 82.3% |
| bridge | rail | 0.86 | 1.05% | 0.29 | 0.00% | 98.3% |
| bridge | sections | 3.03 | 3.36% | 2.22 | 2.35% | 96.5% |
| bridge | strips | 5.98 | 5.20% | 5.34 | 6.42% | 89.5% |
