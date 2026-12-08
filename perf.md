| Task | CFrames | pandas | polars |
| :--- | :--- | :--- | :--- |
| Read CSV | 3.0 s / 926 MB | 2.8 s / 2,699 MB | 0.7 s / 1,095 MB |
| Read Parquet | 0.9 s / 681 MB | 1.6 s / 1,411 MB | 0.3 s / 940 MB |
| Filter, group, sort | 0.6 s / 258 MB | 0.9 s / 638 MB | 0.3 s / 472 MB |
| Join | 0.3 s / 256 MB | 0.5 s / 405 MB | 0.2 s / 303 MB |
| Sort all rows | 2.5 s / 778 MB | 2.2 s / 2,254 MB | 1.0 s / 2,386 MB |
| Write CSV | 5.0 s / 682 MB | 22.2 s / 1,430 MB | 1.3 s / 945 MB |
