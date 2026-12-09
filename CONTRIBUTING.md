# Contributing to CFrames

Pull requests, bug reports and ideas are welcome.

## Before you start

- **Bug:** open an issue with a small program or file that shows it.
- **Small fix:** open a pull request directly.
- **New feature or API change:** open an issue first. We can agree on the design before you write it.

## Goals

These goals decide which changes we accept, in this order.

1. Correct results. A wrong answer without an error is the worst bug.
2. Low memory use.
3. Plain C that is easy to write and read.
4. Speed.

These limits do not change without a discussion first.

- One header for the user, `df.h`.
- C11 and the standard library only. No other dependencies.
- No C++ support.
- One thread by default. Threads need `DF_THREADS`.

## Set up

You need a C compiler, `make` and Python 3. The website also needs [mdBook](https://rust-lang.github.io/mdBook/).

**Edit the files in `src/`, never `df.h`.**
The build makes `df.h` from `src/`. Commit the new `df.h` with your change.
CI fails if `df.h` does not match `src/`.

| Command | What it does |
|---|---|
| `make` | Makes `df.h`. |
| `make test` | Runs the tests with address and undefined-behaviour sanitizers. |
| `make test-threads` | Compares threaded results with single-threaded results. |
| `make fuzz` | Gives damaged input to the file readers. |
| `make docs-check` | Runs every website example and checks sentence length. |
| `make site` | Shows the website on your computer. |

If you add a file to `src/`, add it to `IMPL_FILES` in `tools/amalgamate.py`.

## Coding standards

### Language

- Write C11. The code must build with GCC, Clang and MSVC.
- Do not use variable-length arrays. MSVC does not have them.
- Put compiler or platform extensions behind `#if`, with a fallback.
- Add no new warnings with `-Wall -Wextra -Wpedantic -Wshadow`.

### Names

| Kind | Form | Example |
|---|---|---|
| Public function or macro | `df_` | `df_sort` |
| Public constant or option macro | `DF_` | `DF_NULL`, `DF_THREADS` |
| Public type | `df_..._t` or `df_...` | `df_t`, `df_csv_opts` |
| Private function or type | `df__` (two underscores) | `df__hash_batch` |
| Variable inside a public macro | `_df_` | `_df_new` |

Use lower case with underscores. Do not add names without these prefixes.

### Layout

- Indent with 4 spaces. Do not use tabs.
- Aim for lines of 100 characters or fewer.
- Put the opening brace of a function on its own line.
- Put other opening braces at the end of the line.
- Follow the style of the code around your change.

### Where code goes

- `src/df_api.h` holds the public API, grouped by topic. Private declarations go at its end.
- Mark public functions with `DF_API`.
- Keep a helper `static` if only one file uses it.
- Put each topic in its own file. See the table in [docs/README.md](docs/README.md).

### Memory

- Allocate only with `DF_MALLOC`, `DF_CALLOC`, `DF_REALLOC` and `DF_FREE`. Users can replace them.
- Check every allocation.
- A failure must leak nothing and leave the dataframe usable.
- Check a size for overflow if it comes from a file.
- Do not copy a whole column or file when you can avoid it.

### Errors

- Report a failure to the caller. Do not call `exit` or `abort`.
- `DF_ASSERT` is only for programming mistakes, such as a push of the wrong type.
- Never print from the library, except in the print functions.
- The one exception is `DF_EXIT_ON_ERROR`, which the user turns on.
- Return `false` or `NULL`, and set a message with `df__set_error`.
- A function that changes a dataframe also marks it with `df__fail`.
- Name the column or value in the message.
- Treat all file input as hostile. Damaged input must give an error, not a crash.

### Data rules

- Handle nulls in every operation. Say in the comment what a null does.
- Think about `NaN`, `-0.0`, empty dataframes and integer limits.
- Keep the row order stable unless the function sorts.
- With `DF_THREADS`, the result must equal the single-threaded result.

### Macros

- Evaluate each argument once, where the macro allows it.
- Wrap a statement macro in `do { ... } while (0)`.
- Do not hide a `return` in a macro.

### Comments

- Give each public name a short comment in `src/df_api.h`: result, failure and ownership.
- Explain why, not what. Do not comment obvious code.

## Tests

Every change in behaviour needs a test in `tests/test_main.c`.

- A bug fix needs a test that fails without the fix.
- Test the failure cases, not only the success.
- Code that allocates needs an allocation-failure test. Look for `fail_after` in the tests.
- A change to a file reader must also pass `make fuzz`.
- A speed change needs numbers from before and after, and equal results.

## Documentation

For a new public name:

1. Add a comment in `src/df_api.h`.
2. Add a manual page in `site/src/man/`. Copy the layout of another page.
3. Add an example program in `site/examples/`.
4. Add the page to `site/src/SUMMARY.md`, `site/src/reference.md` and its topic page.
5. Run `python3 site/check_examples.py --write`, then read the output it records.

Add a line to [CHANGELOG.md](CHANGELOG.md) for each change that a user can see.

Write in plain English:

- Use active voice.
- Write 20 words or fewer in a sentence, with one idea in each.
- Use the same word for the same thing.
- Do not use idioms.

## Pull requests

- Keep one topic in each pull request.
- Start from `master`.
- Run `make test`, `make test-threads`, `make fuzz` and `make docs-check` first.
- Say what changed, why, and how you tested it.
- Say clearly if existing programs behave differently.

Start each commit message with `feat:`, `fix:`, `perf:`, `refactor:`, `docs:`, `test:` or `ci:`.

CI must pass on Linux, macOS and Windows.

## License

CFrames uses the [MIT license](LICENSE). Your contribution uses the same license.
