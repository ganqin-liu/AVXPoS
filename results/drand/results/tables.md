# drand classic chain, Intel i3-1005G1 (turbo on, powersave), ABBA mean of 2 rounds per backend; max round-to-round spread 55.8%

## threads = 1: microseconds per beacon (median call time / n)

| n | blst single | blst batch | blst samekey | opt single | opt batch | opt samekey | opt batch vs blst single | opt batch vs blst batch | opt batch vs blst samekey | opt samekey vs blst samekey |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1430 | 1458 | 1516 | 657 | 769 | 1406 | 1.86x | 1.90x | 1.97x | 1.08x |
| 2 | 1423 | 1052 | 951 | 657 | 471 | 787 | 3.02x | 2.24x | 2.02x | 1.21x |
| 4 | 1420 | 849 | 669 | 657 | 324 | 463 | 4.38x | 2.62x | 2.06x | 1.45x |
| 8 | 1421 | 749 | 528 | 657 | 247 | 305 | 5.75x | 3.03x | 2.14x | 1.73x |
| 16 | 1420 | 704 | 452 | 656 | 214 | 224 | 6.65x | 3.30x | 2.12x | 2.02x |
| 32 | 1417 | 682 | 398 | 656 | 193 | 168 | 7.33x | 3.53x | 2.06x | 2.37x |
| 64 | 1418 | 671 | 371 | 656 | 183 | 140 | 7.73x | 3.66x | 2.02x | 2.65x |
| 128 | 1417 | 666 | 355 | 656 | 180 | 124 | 7.86x | 3.69x | 1.97x | 2.86x |
| 256 | 1419 | 664 | 347 | 657 | 179 | 116 | 7.93x | 3.71x | 1.94x | 3.00x |
| 512 | 1419 | 662 | 339 | 657 | 178 | 108 | 7.97x | 3.72x | 1.91x | 3.13x |
| 1024 | 1421 | 660 | 335 | 657 | 178 | 104 | 8.00x | 3.72x | 1.89x | 3.23x |
| 2880 | 1418 | 660 | 331 | 657 | 177 | 100 | 8.00x | 3.72x | 1.87x | 3.32x |
| 4096 | 1425 | 661 | 330 | 657 | 177 | 98 | 8.03x | 3.72x | 1.86x | 3.36x |

## threads = 4: microseconds per beacon (median call time / n)

| n | blst single | blst batch | blst samekey | opt single | opt batch | opt samekey | opt batch vs blst single | opt batch vs blst batch | opt batch vs blst samekey | opt samekey vs blst samekey |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1430 | 1457 | 1516 | 657 | 769 | 1406 | 1.86x | 1.89x | 1.97x | 1.08x |
| 2 | 721 | 761 | 802 | 466 | 424 | 743 | 1.70x | 1.80x | 1.89x | 1.08x |
| 4 | 634 | 526 | 500 | 300 | 295 | 460 | 2.15x | 1.78x | 1.70x | 1.09x |
| 8 | 632 | 405 | 335 | 298 | 183 | 257 | 3.44x | 2.21x | 1.83x | 1.30x |
| 16 | 630 | 345 | 252 | 297 | 134 | 162 | 4.71x | 2.58x | 1.88x | 1.56x |
| 32 | 630 | 314 | 211 | 297 | 108 | 115 | 5.84x | 2.91x | 1.95x | 1.83x |
| 64 | 629 | 301 | 187 | 296 | 96 | 90 | 6.53x | 3.12x | 1.94x | 2.07x |
| 128 | 628 | 295 | 167 | 297 | 89 | 71 | 7.08x | 3.32x | 1.89x | 2.37x |
| 256 | 625 | 291 | 158 | 302 | 85 | 61 | 7.36x | 3.43x | 1.86x | 2.59x |
| 512 | 623 | 289 | 152 | 306 | 84 | 55 | 7.43x | 3.45x | 1.82x | 2.75x |
| 1024 | 624 | 288 | 149 | 310 | 83 | 52 | 7.49x | 3.46x | 1.79x | 2.86x |
| 2880 | 622 | 287 | 146 | 309 | 83 | 49 | 7.50x | 3.46x | 1.76x | 2.99x |
| 4096 | 622 | 286 | 144 | 310 | 83 | 48 | 7.53x | 3.46x | 1.74x | 3.02x |

## Extrapolated verification time of the whole chain (6,623,425 rounds, at the n=4096 per-beacon cost)

| configuration | per beacon (us) | whole chain | one day of beacons (2,880) |
|---|---:|---:|---:|
| blst per-beacon, 1 thread (drand status quo shape, faster library) | 1425 | 157.3 min | 4084 ms |
| blst per-beacon, 4 threads | 622 | 68.7 min | 1791 ms |
| blst RLC batch, 4 threads | 286 | 31.6 min | 825 ms |
| blst same-key MSM, 4 threads | 144 | 15.9 min | 419 ms |
| AVXPoS per-beacon, 4 threads | 310 | 34.2 min | 891 ms |
| AVXPoS RLC batch, 1 thread | 177 | 19.6 min | 511 ms |
| AVXPoS RLC batch, 4 threads | 83 | 9.1 min | 239 ms |
| AVXPoS same-key, 4 threads | 48 | 5.3 min | 140 ms |
