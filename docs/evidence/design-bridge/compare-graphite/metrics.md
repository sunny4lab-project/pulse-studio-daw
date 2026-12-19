# Native capture vs Figma render (1672x941)

Figma render: `main-mixer-graphite.png`. Lower is closer for mean, >32, coarse and blocks; higher is closer for edge IoU.

| Capture | Area | Mean diff | Pixels >32 | Coarse 1/8 | Blocks >24 | Edge IoU |
|---|---|---|---|---|---|---|
| before | whole | 9.63 | 6.98% | 7.35 | 8.69% | 48.3% |
| before | header | 18.20 | 12.32% | 12.59 | 19.38% | 57.6% |
| before | master | 10.65 | 9.15% | 8.09 | 11.04% | 45.5% |
| before | rail | 3.95 | 2.67% | 1.56 | 0.65% | 91.9% |
| before | sections | 26.58 | 12.20% | 25.95 | 32.80% | 17.6% |
| before | strips | 12.15 | 11.59% | 8.25 | 11.89% | 50.7% |
| bridge | whole | 1.04 | 0.19% | 0.82 | 0.00% | 97.6% |
| bridge | header | 0.64 | 0.40% | 0.24 | 0.00% | 98.5% |
| bridge | master | 0.56 | 0.17% | 0.25 | 0.00% | 98.3% |
| bridge | rail | 0.83 | 1.05% | 0.26 | 0.00% | 98.3% |
| bridge | sections | 0.57 | 0.23% | 0.22 | 0.00% | 99.2% |
| bridge | strips | 0.68 | 0.25% | 0.35 | 0.00% | 97.4% |
