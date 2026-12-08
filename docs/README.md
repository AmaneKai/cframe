# CFrames

CFrames is a dataframe library for the C programming language.
A dataframe is a table of named columns, like a spreadsheet or a pandas `DataFrame`.
We made CFrames for professors who think data cleaning in C is a good idea.

CFrames is a single-header library.
You copy one file, `df.h`, into your project.
The library needs only C11 and the standard library.

## Contents

- [Quick start](#quick-start)
- [How to add CFrames to a project](#how-to-add-cframes-to-a-project)
- [Build and test](#build-and-test)
- [Project layout](#project-layout)
- [License](#license)
- [API reference](api.md)
- [Internals and contributor guide](internals.md)

## Quick start

This program makes a table, prints it, removes some rows, and prints it again.

```c
#define DF_IMPLEMENTATION
#include "df.h"

int main(void)
{
    df_t *df = df_from(
        df_series("name",  char *,  "alice", "bob",   "charlie 東京", "diana"),
        df_series("age",   int64_t, 25,      DF_NULL, 19,             28),
        df_series("score", double,  95.50,   88.00,   91.25,          0.00)
    );

    df_print(df, 10);

    int64_t *age   = df_col(df, "age", int64_t);
    double  *score = df_col(df, "score", double);

    /* Keep the rows that have an age and a score above 90. */
    df_filter(df, i, !df_is_null(age, i) && score[i] > 90.0);

    df_print(df, 10);
    df_free(df);
    return 0;
}
```

The program prints this output:

```text
+--------------+------+-------+
| name         |  age | score |
+--------------+------+-------+
| alice        |   25 | 95.50 |
| bob          | NULL | 88.00 |
| charlie 東京 |   19 | 91.25 |
| diana        |   28 |  0.00 |
+--------------+------+-------+
[4 rows x 3 cols]
+--------------+-----+-------+
| name         | age | score |
+--------------+-----+-------+
| alice        |  25 | 95.50 |
| charlie 東京 |  19 | 91.25 |
+--------------+-----+-------+
[2 rows x 3 cols]
```

A column is a plain C array.
You read a value with normal indexing, for example `score[i]`.
CFrames stores the column length and the null flags in a hidden header before the array.

## How to add CFrames to a project

You need a C11 compiler, for example `gcc` or `clang`.

1. Copy `df.h` into your project.
2. Choose one `.c` file to hold the library code.
3. Add `#define DF_IMPLEMENTATION` to that file, before `#include "df.h"`.
4. Include `df.h` without the define in every other file that uses CFrames.
5. Compile with `-std=c11` or a newer standard.

Warning: define `DF_IMPLEMENTATION` in one file only.
If two files define it, the linker reports duplicate symbols.

### Options

Define these macros before you include `df.h`.

| Macro | Effect |
|---|---|
| `DF_IMPLEMENTATION` | Adds the function bodies to this file. |
| `DF_STATIC` | Makes every public function `static`. Use it when only one file uses CFrames. |
| `DF_ASSERT` | Replaces `assert` for a refused push or `df_col_free`. See [`df_push`](api.md#df_pushcol-val). |
| `DF_MALLOC`, `DF_REALLOC`, `DF_CALLOC`, `DF_FREE` | Replace the memory allocator. Define all four together. |

Example of a custom allocator:

```c
#define DF_MALLOC(sz)      my_alloc(sz)
#define DF_REALLOC(p, sz)  my_realloc((p), (sz))
#define DF_CALLOC(n, sz)   my_calloc((n), (sz))
#define DF_FREE(p)         my_free(p)
#define DF_IMPLEMENTATION
#include "df.h"
```

## Build and test

You need `make`, `python3` and a C compiler.

Warning: do not edit `df.h` by hand.
The build script makes `df.h` from the files in `src/`, and it overwrites your changes.

1. Run `make` to make `df.h` from the files in `src/`.
2. Run `make test` to compile and run `tests/test_main.c`.
3. Run `make clean` to remove the test binary.

To run the example program, run this command from the repository root:

```sh
cc -std=c11 -I. examples/basic.c -o build_basic && ./build_basic
```

The test build uses AddressSanitizer and UndefinedBehaviorSanitizer.
These tools stop the program when it reads bad memory or does undefined arithmetic.
The test passes when the last line is `All tests passed!`.

## Project layout

| Path | Contents |
|---|---|
| `df.h` | The single-header library. The build makes this file. |
| `src/df_api.h` | The public types, functions and macros. |
| `src/df_internal.h` | Private helpers and the allocator macros. |
| `src/df_col.c` | Columns, dataframes, series and row filters. |
| `src/df_print.c` | The table printer. |
| `src/df_ops.c` | Row and column operations, and sorting. |
| `src/df_csv.c` | CSV input and output. |
| `src/df_agg.c` | Statistics, group-by and joins. |
| `tools/amalgamate.py` | The script that joins the `src/` files into `df.h`. |
| `tests/test_main.c` | The test program. |
| `examples/basic.c` | An example program. It shows series, hand-built columns, nulls and filters. |
| `LICENSE` | The MIT license. |

## Status

CFrames is at an early stage.
The API can change between commits.
The library has CSV input and output, column selection, sorting, statistics, group-by and joins.
It has CSV read options and date columns. It has no categorical type yet.
[Internals: known issues](internals.md#known-issues) lists the current bugs and limits.

## License

CFrames uses the MIT license. See [`LICENSE`](../LICENSE).
You can use, change and share the code, also in commercial projects.
Keep the copyright notice and the license text in every copy.
