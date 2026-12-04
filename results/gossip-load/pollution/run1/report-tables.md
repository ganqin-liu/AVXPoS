### opt rows (same columns as the blst table)

| ratio | pos | rate/s | items | batches | failed | req p50 | agg p50 | valid batch p50 ms | reject p50/p99 ms | diag wall p50/p99 ms | diag cpu p50 ms | valid lat p50/p95/p99 ms | polluted-valid p50/p99 | inflight p50/p99/max | drain ms | fallback ms/s |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | - | 2400 | 47777 | 4001 | 0 | 12 | 3 | 1.55 | - | - | - | 4.44/7.09/7.52 | - | 11/24/38 | 7 | 0 |
| 0.001 | random | 2400 | 48042 | 4000 | 33 | 12 | 3 | 1.56 | 1.63/2.04 | 5.62/8.55 | 17.2 | 4.53/7.10/7.62 | 7.9/14.2 | 11/25/37 | 1 | 30 |
| 0.001 | clustered | 2400 | 47777 | 3999 | 8 | 12 | 3 | 1.55 | 1.45/2.94 | 4.27/7.23 | 14.7 | 4.43/7.06/7.50 | 9.1/13.4 | 11/24/35 | 3 | 6 |
| 0.01 | random | 2400 | 48042 | 3960 | 467 | 12 | 3 | 1.58 | 1.67/4.71 | 5.69/12.8 | 18.2 | 5.00/9.72/13.1 | 8.4/18.7 | 12/32/53 | 7 | 448 |
| 0.01 | clustered | 2400 | 47777 | 3999 | 81 | 12 | 3 | 1.56 | 1.68/3.80 | 5.32/9.96 | 16.8 | 4.45/7.16/7.85 | 8.1/14.0 | 11/25/41 | 3 | 66 |
| 0.1 | random | 2400 | 48042 | 2571 | 1690 | 13 | 3 | 1.71 | 3.90/23.5 | 10.7/35.0 | 31.5 | 19.4/39.5/51.4 | 20.6/52.0 | 45/103/134 | 16 | 3018 |
| 0.1 | clustered | 2400 | 47777 | 3981 | 847 | 12 | 3 | 1.59 | 1.67/4.40 | 4.66/9.84 | 15.6 | 4.98/9.30/12.1 | 8.3/15.2 | 12/30/51 | 7 | 676 |
| 0 | - | 12000 | 240128 | 3995 | 0 | 60 | 4 | 3.02 | - | - | - | 5.94/8.31/8.99 | - | 71/121/194 | 6 | 0 |
| 0.001 | random | 12000 | 240245 | 639 | 143 | 65 | 4 | 3.12 | 14.1/382 | 371/1511 | 83397 | 11824/29232/30389 | 14593/30443 | 60771/125688/127308 | 30890 | 5.0e5 |
| 0.001 | clustered | 12000 | 240128 | 3863 | 35 | 60 | 4 | 3.02 | 3.60/27.7 | 24.6/37.6 | 83.4 | 6.07/12.0/34.2 | 25.7/53.8 | 72/395/717 | 3 | 143 |
| 0.01 | random | 12000 | 240245 | 377 | 224 | 1000 | 4 | 2.11 | 372/413 | 389/757 | 88533 | 30774/60058/62671 | 30724/62673 | 106594/186731/187736 | 60000 | 8.8e5 |
| 0.01 | clustered | 12000 | 240128 | 1441 | 276 | 62 | 4 | 3.17 | 15.6/406 | 29.0/794 | 93.5 | 1874/26015/28590 | 12409/28751 | 29646/89280/91038 | 28949 | 4.3e5 |
| 0.1 | random | 12000 | 240245 | 403 | 261 | 543 | 4 | 2.46 | 371/423 | 387/787 | 85018 | 30667/60184/62781 | 30684/62781 | 106643/185988/187857 | 60000 | 8.8e5 |
| 0.1 | clustered | 12000 | 240128 | 369 | 234 | 998 | 4 | 1.97 | 390/466 | 395/787 | 90950 | 31535/60527/63121 | 31537/63122 | 108971/186980/188500 | 60001 | 9.1e5 |

### side by side (blst | opt), same cells

| ratio | pos | rate/s | failed batches | diag cpu p50 ms | fallback ms/s | valid lat p50 ms | valid lat p99 ms | inflight max | drain ms | backlog (drain > 1 s) |
|---|---|---|---|---|---|---|---|---|---|---|
| 0 | - | 2400 | 0 / 0 | - / - | 0 / 0 | 5.65 / 4.44 | 8.86 / 7.52 | 40 / 38 | 7 / 7 | no / no |
| 0.001 | random | 2400 | 33 / 33 | 59.5 / 17.2 | 112 / 30 | 5.78 / 4.53 | 12.9 / 7.62 | 68 / 37 | 7 / 1 | no / no |
| 0.001 | clustered | 2400 | 9 / 8 | 44.1 / 14.7 | 20 / 6 | 5.67 / 4.43 | 9.01 / 7.50 | 74 / 35 | 4 / 3 | no / no |
| 0.01 | random | 2400 | 143 / 467 | 146 / 18.2 | 5.3e5 / 448 | 3175 / 5.00 | 9367 / 13.1 | 14213 / 53 | 9255 / 7 | yes / no |
| 0.01 | clustered | 2400 | 84 / 81 | 53.7 / 16.8 | 296 / 66 | 5.83 / 4.45 | 19.6 / 7.85 | 104 / 41 | 7 / 3 | no / no |
| 0.1 | random | 2400 | 72 / 1690 | 319195 / 31.5 | 7.2e5 / 3018 | 6366 / 19.4 | 12532 / 51.4 | 18697 / 134 | 12597 / 16 | yes / no |
| 0.1 | clustered | 2400 | 186 / 847 | 67.5 / 15.6 | 6.0e5 / 676 | 4249 / 4.98 | 10322 / 12.1 | 15486 / 51 | 10421 / 7 | yes / no |
| 0 | - | 12000 | 0 / 0 | - / - | 0 / 0 | 18.8 / 5.94 | 28.9 / 8.99 | 473 / 194 | 12 / 6 | no / no |
| 0.001 | random | 12000 | 117 / 143 | 321803 / 83397 | 1.8e6 / 5.0e5 | 25936 / 11824 | 63149 / 30389 | 186168 / 127308 | 60101 / 30890 | yes / yes |
| 0.001 | clustered | 12000 | 23 / 35 | 6735 / 83.4 | 8378 / 143 | 21.9 / 6.07 | 186 / 34.2 | 3221 / 717 | 10 / 3 | no / no |
| 0.01 | random | 12000 | 132 / 224 | 320995 / 88533 | 1.9e6 / 8.8e5 | 35359 / 30774 | 69686 / 62671 | 211225 / 187736 | 60000 / 60000 | yes / yes |
| 0.01 | clustered | 12000 | 120 / 276 | 322181 / 93.5 | 1.9e6 / 4.3e5 | 33813 / 1874 | 67999 / 28590 | 204130 / 91038 | 60000 / 28949 | yes / yes |
| 0.1 | random | 12000 | 147 / 261 | 320697 / 85018 | 1.8e6 / 8.8e5 | 35876 / 30667 | 70341 / 62781 | 211504 / 187857 | 60001 / 60000 | yes / yes |
| 0.1 | clustered | 12000 | 140 / 234 | 321238 / 90950 | 1.8e6 / 9.1e5 | 35758 / 31535 | 69983 / 63121 | 211611 / 188500 | 60000 / 60001 | yes / yes |

### diagnostics

blst r0_random_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.014 failed_wo_invalid 0 limit 0 busy 0.524 fb_unattr 0 classes 
blst r0.001_random_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.020 failed_wo_invalid 0 limit 0 busy 0.530 fb_unattr 0 classes invalid
blst r0.001_clustered_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.016 failed_wo_invalid 0 limit 0 busy 0.523 fb_unattr 0 classes invalid
blst r0.01_random_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.727 failed_wo_invalid 0 limit 31 busy 1.357 fb_unattr 0 classes invalid
blst r0.01_clustered_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.034 failed_wo_invalid 0 limit 0 busy 0.538 fb_unattr 0 classes invalid
blst r0.1_random_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.975 failed_wo_invalid 0 limit 42 busy 1.601 fb_unattr 0 classes invalid
blst r0.1_clustered_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.787 failed_wo_invalid 0 limit 35 busy 1.434 fb_unattr 0 classes invalid
blst r0_random_rate12000 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.365 failed_wo_invalid 0 limit 0 busy 0.803 fb_unattr 0 classes 
blst r0.001_random_rate12000 pass True inv_acc 0 val_rej 0 unassigned 36204 req-items -36204 disagree 0.840 failed_wo_invalid 1 limit 194 busy 3.999 fb_unattr 0 classes invalid
blst r0.001_clustered_rate12000 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.455 failed_wo_invalid 0 limit 31 busy 0.847 fb_unattr 0 classes invalid
blst r0.01_random_rate12000 pass True inv_acc 0 val_rej 0 unassigned 122413 req-items -122413 disagree 0.483 failed_wo_invalid 0 limit 109 busy 3.988 fb_unattr 0 classes invalid
blst r0.01_clustered_rate12000 pass True inv_acc 0 val_rej 0 unassigned 93745 req-items -93745 disagree 0.603 failed_wo_invalid 0 limit 142 busy 4.002 fb_unattr 0 classes invalid
blst r0.1_random_rate12000 pass True inv_acc 0 val_rej 0 unassigned 121794 req-items -121794 disagree 0.485 failed_wo_invalid 1 limit 108 busy 3.993 fb_unattr 0 classes invalid
blst r0.1_clustered_rate12000 pass True inv_acc 0 val_rej 0 unassigned 122371 req-items -122371 disagree 0.483 failed_wo_invalid 0 limit 110 busy 3.989 fb_unattr 0 classes invalid
opt r0_random_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.013 failed_wo_invalid 0 limit 0 busy 0.305 fb_unattr 0 classes 
opt r0.001_random_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.013 failed_wo_invalid 0 limit 0 busy 0.308 fb_unattr 0 classes invalid
opt r0.001_clustered_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.011 failed_wo_invalid 0 limit 0 busy 0.305 fb_unattr 0 classes invalid
opt r0.01_random_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.018 failed_wo_invalid 1 limit 0 busy 0.332 fb_unattr 0 classes invalid
opt r0.01_clustered_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.013 failed_wo_invalid 0 limit 0 busy 0.308 fb_unattr 0 classes invalid
opt r0.1_random_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.273 failed_wo_invalid 1 limit 0 busy 0.690 fb_unattr 0 classes invalid
opt r0.1_clustered_rate2400 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.019 failed_wo_invalid 0 limit 0 busy 0.338 fb_unattr 0 classes invalid
opt r0_random_rate12000 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.004 failed_wo_invalid 0 limit 0 busy 0.608 fb_unattr 0 classes 
opt r0.001_random_rate12000 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.927 failed_wo_invalid 0 limit 204 busy 2.448 fb_unattr 0 classes invalid
opt r0.001_clustered_rate12000 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.029 failed_wo_invalid 0 limit 0 busy 0.620 fb_unattr 0 classes invalid
opt r0.01_random_rate12000 pass True inv_acc 0 val_rej 0 unassigned 32312 req-items -32312 disagree 0.859 failed_wo_invalid 0 limit 191 busy 3.918 fb_unattr 0 classes invalid
opt r0.01_clustered_rate12000 pass True inv_acc 0 val_rej 0 unassigned 0 req-items 0 disagree 0.642 failed_wo_invalid 0 limit 118 busy 2.309 fb_unattr 0 classes invalid
opt r0.1_random_rate12000 pass True inv_acc 0 val_rej 0 unassigned 34303 req-items -34303 disagree 0.854 failed_wo_invalid 5 limit 195 busy 3.972 fb_unattr 0 classes invalid
opt r0.1_clustered_rate12000 pass True inv_acc 0 val_rej 0 unassigned 37261 req-items -37261 disagree 0.836 failed_wo_invalid 0 limit 184 busy 3.996 fb_unattr 0 classes invalid
