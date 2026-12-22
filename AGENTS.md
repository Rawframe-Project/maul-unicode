# Maul Unicode

A C library of Unicode algorithms and character properties: UTF-8 validation and conversion, segmentation, line breaking, bidi, script runs, normalization, case, identifiers and confusables. [overview.md](docs/internals/overview.md) explains how the parts fit, and [maul-conventions.md](docs/internals/maul-conventions.md) has the Maul family's rules. Tests, documentation and pull requests follow the [repository standard](https://github.com/Rawframe-Project/.github/blob/main/docs/repository-standard.md).

It never compromises on:

1. **Conformance.** Every official Unicode conformance file for what it implements passes completely, all from one Unicode version.
2. **Hostile input.** Every byte is refused with a status and an offset, in every build. No input makes it allocate, overrun or work longer than linearly.
3. **Caller memory.** Nothing allocates and there is no global state.
4. **Same bits everywhere.** No floating point.
5. **Size.** Each component's tables stay under their ceiling in `tools/table-budget.txt`.

## Commands

```sh
tools/check.sh quick            # what the pre-push hook runs; builds nothing
tools/check.sh changed          # adds tidy, a Debug build and the affected tests
tools/check.sh pr               # what the pull request check runs; full goes further
cmake --preset linux-clang-20-asan && cmake --build --preset linux-clang-20-asan
ctest --preset linux-clang-20-asan -L segment   # one suite: test/test_<label>.c
cmake --build out/linux-gcc-14 --target munigen && ./out/linux-gcc-14/munigen tools/ucd src/generated   # regenerate tables
```

CI is the full check: before a push, run the tests the change reaches, not a whole tier.

## What to know before a change

- **Generated and external files.** `src/generated/` is written by `tools/munigen` from `tools/ucd/`, the Unicode files exactly as published. [development.md](docs/operations/development.md#a-new-unicode-version) says how to replace them; a new Unicode version is a minor release.
- **Results version.** `MUNI_RESULTS_VERSION` moves up by one with every change to what normalization, case conversion, skeletons or the identifier checks answer, since callers store them. `test/test_results.c` gains a line; no line there is ever removed or edited.
- **1.x only grows.** Nothing public is removed or renamed, a field is added only at the end of its struct, and a property value never changes its number; new ones go after the last ([overview.md](docs/internals/overview.md#what-100-promises)).
- **Opaque iterators** are `uint64_t` arrays whose size is ABI.
- **Components.** Normalization, case and security are optional. Core code never calls into one; security needs normalization, and NFKC_Casefold needs both.
- **Counting a property's values** names the last value, and moves with it when Unicode adds one.
- **Shared family files.** A file that also exists under `maul/files/` in the organization's `.github` repository, or that `maul/libraries.txt` there names for this library, is synced from it. Change it there first.

## Testing

- Conformance comes from the Unicode files, not hand-written cases. A table is checked against its source file for every code point, through `test/ucd.h`; the generator's hash cannot catch a misread file.
- Input that could be read past its end goes in a heap allocation of exactly its length, so AddressSanitizer sees an overread.

## Pull requests

Scopes: `encoding`, `properties`, `segment`, `line`, `bidi`, `script`, `normalize`, `case`, `identifier`, `security`, `harfbuzz`, `generator`, `tables`, `build`, `bench`, `family`.

A change to `src/generated/` names the generator change or data behind it. A change of results names who sees it.
