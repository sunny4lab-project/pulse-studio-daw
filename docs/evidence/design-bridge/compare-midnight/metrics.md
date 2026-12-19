# Native capture vs Figma render (1672x941)

Figma render: `main-mixer-midnight.png`. Lower is closer for mean, >32, coarse and blocks; higher is closer for edge IoU.

| Capture | Area | Mean diff | Pixels >32 | Coarse 1/8 | Blocks >24 | Edge IoU |
|---|---|---|---|---|---|---|
| before | whole | 11.25 | 8.90% | 8.67 | 11.27% | 48.4% |
| before | header | 22.01 | 17.28% | 15.64 | 19.62% | 57.6% |
| before | master | 13.03 | 11.76% | 10.39 | 12.50% | 45.4% |
| before | rail | 8.73 | 2.99% | 6.07 | 0.65% | 91.9% |
| before | sections | 29.02 | 12.45% | 27.62 | 61.19% | 17.6% |
| before | strips | 14.95 | 14.94% | 10.60 | 13.87% | 51.0% |
| bridge | whole | 0.79 | 0.18% | 0.58 | 0.00% | 98.2% |
| bridge | header | 0.62 | 0.40% | 0.23 | 0.00% | 98.6% |
| bridge | master | 0.54 | 0.15% | 0.32 | 0.00% | 98.8% |
| bridge | rail | 0.79 | 1.06% | 0.26 | 0.00% | 98.3% |
| bridge | sections | 0.56 | 0.23% | 0.20 | 0.00% | 99.2% |
| bridge | strips | 0.68 | 0.23% | 0.37 | 0.00% | 98.4% |
