# From pandas and polars

This page shows the CFrames way to do familiar things.
CFrames changes a dataframe in place. Use `df_clone` first to keep the original.

| pandas | polars | CFrames |
|---|---|---|
| `pd.read_csv(path)` | `pl.read_csv(path)` | `df_read_csv(path)` |
| `pd.read_parquet(path)` | `pl.read_parquet(path)` | `df_read_parquet(path)` |
| `df.to_csv(path)` | `df.write_csv(path)` | `df_write_csv(df, path)` |
| `df.head(5)` | `df.head(5)` | `df_head(df, 5)` |
| `len(df)` | `df.height` | `df_nrows(df)` |
| `df["x"]` | `df["x"]` | `df_col(df, "x", double)` |
| `df[["a", "b"]]` | `df.select("a", "b")` | `df_select(df, "a", "b")` |
| `df[df.x > 0]` | `df.filter(pl.col("x") > 0)` | `df_filter(df, i, x[i] > 0)` |
| `df.sort_values("x")` | `df.sort("x")` | `df_sort(df, "x", DF_ASC)` |
| `df["y"] = df.x * 2` | `df.with_columns(...)` | `df_derive(df, "y", double, i, x[i] * 2)` |
| `df.rename(columns=...)` | `df.rename(...)` | `df_rename(df, "a", "b")` |
| `df.drop(columns=["a"])` | `df.drop("a")` | `df_drop(df, "a")` |
| `df.isna()` | `s.is_null()` | `df_is_null(col, i)` |
| `s.fillna(0)` | `s.fill_null(0)` | `df_fill_null(col, 0)` |
| `df.dropna()` | `df.drop_nulls()` | `df_drop_any_null(df)` |
| `df.groupby("k").agg(...)` | `df.group_by("k").agg(...)` | `df_summarize(df, DF_COLS("k"), ...)` |
| `df.merge(other, on="k")` | `df.join(other, on="k")` | `df_join(df, other, "k", DF_JOIN_INNER)` |
| `df.describe()` | `df.describe()` | `df_describe(df)` |
| `s.median()` | `s.median()` | `df_col_median(col)` |
| `df.copy()` | `df.clone()` | `df_clone(df)` |
| `s.str.lower()` | `s.str.to_lowercase()` | `df_str_lower(col)` |
| `s.dt.month` | `s.dt.month()` | `df_month(col[i])` |

## Differences that surprise people

- A filter keeps nulls if your condition is true for `0`. Test `df_is_null`.
- Groups keep the order of first appearance. pandas sorts them.
- CFrames never guesses that text is a date.
- `df_summarize` returns a new table. `df_groupby` replaces your table.
