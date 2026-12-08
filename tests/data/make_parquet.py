"""Make the Parquet files that tests/test_main.c reads.

The files are committed, so the tests do not need Python. Run this script only
to change them:  pip install pyarrow polars && python3 tests/data/make_parquet.py
"""
import datetime as dt
import decimal
import pathlib

import polars as pl
import pyarrow as pa
import pyarrow.parquet as pq

HERE = pathlib.Path(__file__).resolve().parent
N = 50


def nth(i, v):
    """Every fifth row is a null."""
    return None if i % 5 == 4 else v


table = pa.table({
    "b":   pa.array([nth(i, i % 3 == 0) for i in range(N)], pa.bool_()),
    "i8":  pa.array([nth(i, i - 25) for i in range(N)], pa.int8()),
    "u16": pa.array([nth(i, 65535 - i) for i in range(N)], pa.uint16()),
    "i32": pa.array([nth(i, i * 1000 - 7) for i in range(N)], pa.int32()),
    "i64": pa.array([nth(i, (i - 25) * 10**15) for i in range(N)], pa.int64()),
    "u64": pa.array([nth(i, 2**64 - 1 - i) for i in range(N)], pa.uint64()),
    "f32": pa.array([nth(i, i / 4) for i in range(N)], pa.float32()),
    "f64": pa.array([nth(i, i / 10) for i in range(N)], pa.float64()),
    "s":   pa.array([nth(i, ["Tokyo", "Osaka", "東京", ""][i % 4]) for i in range(N)], pa.string()),
    "d":   pa.array([nth(i, dt.date(2026, 1, 1) + dt.timedelta(days=i)) for i in range(N)], pa.date32()),
    "ts":  pa.array([nth(i, dt.datetime(2026, 9, 1, 12, 0, 0, 500000) + dt.timedelta(hours=i))
                     for i in range(N)], pa.timestamp("us")),
    "dec": pa.array([nth(i, decimal.Decimal(i * 125 - 1000) / 100) for i in range(N)],
                    pa.decimal128(9, 2)),
})

pq.write_table(table, HERE / "types_snappy.parquet", compression="snappy")
pq.write_table(table, HERE / "types_v2.parquet", compression="none", use_dictionary=False,
               data_page_version="2.0", row_group_size=16, data_page_size=64)
pq.write_table(table.select(["i32", "i64"]), HERE / "delta.parquet", compression="none",
               use_dictionary=False,
               column_encoding={"i32": "DELTA_BINARY_PACKED", "i64": "DELTA_BINARY_PACKED"})
pq.write_table(table.select(["ts"]), HERE / "int96.parquet", compression="none",
               use_deprecated_int96_timestamps=True)
# Wide decimals are stored in 8 or more bytes.
pq.write_table(pa.table({"d": pa.array([decimal.Decimal(v) for v in (-7, -1, 0, 1, -123456)],
                                       pa.decimal128(38, 0))}), HERE / "wide_decimal.parquet")
pl.DataFrame({"x": [1, 2]}).write_parquet(HERE / "zstd.parquet", compression="zstd")
pq.write_table(pa.table({"l": pa.array([[1, 2], None]), "x": [1, 2]}), HERE / "nested.parquet")
