# Questions

Short answers to common questions.

## Do I need to install anything?

No. Copy `df.h` into your project. You need a C11 compiler.

## Can I use it from C++?

No. The library does not support C++.

## Can several threads use it?

Each thread can use its own dataframes. Do not change one dataframe from two threads.

## Is it faster than pandas or polars?

polars is faster. In tests on one large dataset, CFrames used less memory than both. Test with your own data.

## Can it read Excel files?

No. Save the sheet as CSV first.

## Can it read a Zstd Parquet file?

No. Write the file with Snappy compression.

## Where do I report a problem?

Open an issue at [github.com/AmaneKai/cframe](https://github.com/AmaneKai/cframe/issues).

## Which license does it use?

The MIT license. Keep the notice that is at the top of `df.h`.
