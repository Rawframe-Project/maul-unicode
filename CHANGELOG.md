# Changelog

All notable changes to this project are recorded here, grouped as
Added, Changed, Fixed, Removed and Security. The project uses
[Semantic Versioning](https://semver.org/). From 1.0.0, releases are
minor and patch only: the API only grows, and a change of results moves
`MUNI_RESULTS_VERSION` and is named here. Before 1.0.0, any release
could change the API, the ABI and every data format.

## [1.3.9](https://github.com/Rawframe-Project/maul-unicode/compare/v1.3.8...v1.3.9) (2026-12-27)

### Fixed

The package now carries the license texts it owes. No function gives a
different answer, `MUNI_RESULTS_VERSION` stays where it was, and in the
code only comments and the version number changed since 1.3.8.

- Every table is made from Unicode's data files, and Greek uppercasing
  and the bracket stack of script runs follow code of ICU4C. That puts
  them under the Unicode License v3, and the ICU code, part of it IBM's,
  under the older ICU License too. Earlier releases did not include
  either text. Both are now in `LICENSES/`, `cmake --install` puts them
  with `LICENSE` in `share/licenses/maul-unicode/`, and each file that
  follows their work names them
  ([#377](https://github.com/Rawframe-Project/maul-unicode/pull/377)).
- **If you ship a program with Maul Unicode inside, pass on the three
  texts with it**, in its documentation or beside it: `LICENSE`,
  `LICENSES/Unicode-3.0.txt` and `LICENSES/ICU.txt`. This holds for every
  earlier release too, from 0.0.1 on: its archive lacks the two texts, so
  take them from this one.

## [1.3.8](https://github.com/Rawframe-Project/maul-unicode/compare/v1.3.7...v1.3.8) (2026-12-05)

### Changed

Faster case conversion, with the same results: no function gives a
different answer, and `MUNI_RESULTS_VERSION` stays where it was. The
figures are the instructions per byte, counted with cachegrind against
1.3.7, on the three texts of the benchmark in `tools/oracle/bench/`,
built with GCC 14.

- `muniConvertCase` has a loop of its own for each operation, which
  keeps only that operation's branches. Lowercasing takes 14% fewer
  instructions on Latin, 17% fewer on the text with Russian, Greek,
  Arabic, Hebrew and Hindi, and 8% fewer on Chinese, Japanese and
  Korean. Uppercasing takes 17% and 4% fewer, and the same on Chinese,
  Japanese and Korean. Case folding takes 16%, 7% and 4% fewer. Built
  with Clang 20, every one of these takes 7% to 19% fewer
  ([#363](https://github.com/Rawframe-Project/maul-unicode/pull/363)).
- The case code grows: by 6.8 KB of machine code with GCC, 3.1 KB with
  Clang and 4,174 bytes in WebAssembly. The tables do not change.

## [1.3.7](https://github.com/Rawframe-Project/maul-unicode/compare/v1.3.6...v1.3.7) (2026-12-05)

### Changed

Faster script runs, with the same results: no function gives a
different answer, and `MUNI_RESULTS_VERSION` stays where it was. The
figures are the instructions per byte, counted with cachegrind against
1.3.6, on the three texts of the benchmark in `tools/oracle/bench/`.

- Script runs read the script of a whole block of 64 code points from a
  table of blocks when every code point in it has that one script and no
  Script_Extensions, as ideographs and Hangul syllables do. They take
  30% fewer instructions on Chinese, Japanese and Korean text, now below
  ICU4C there, 10% fewer on the text with Russian, Greek, Arabic, Hebrew
  and Hindi, and 2% fewer on Latin
  ([#361](https://github.com/Rawframe-Project/maul-unicode/pull/361)).
- The generated tables grow by 1,024 bytes, within their ceilings: one
  byte per block below U+10000.

## [1.3.6](https://github.com/Rawframe-Project/maul-unicode/compare/v1.3.5...v1.3.6) (2026-12-05)

### Changed

Faster script runs, with the same results: no function gives a
different answer, and `MUNI_RESULTS_VERSION` stays where it was. The
figures are the instructions per byte, counted with cachegrind against
1.3.5, on the three texts of the benchmark in `tools/oracle/bench/`.

- Script runs read the Script and Script_Extensions of every code point
  below U+0800 from an array, without the tables' levels. They take 24%
  fewer instructions on Latin text and 27% fewer on the text with
  Russian, Greek, Arabic, Hebrew and Hindi, now below ICU4C there. On
  Chinese, Japanese and Korean text they take 2% more, for the extra
  test
  ([#359](https://github.com/Rawframe-Project/maul-unicode/pull/359)).
- The generated tables grow by 4,096 bytes, all within their ceilings:
  2,048 each for the Script and Script_Extensions values below U+0800.

## [1.3.5](https://github.com/Rawframe-Project/maul-unicode/compare/v1.3.4...v1.3.5) (2026-12-05)

### Changed

Faster segmentation and normalization, with the same results: no
function gives a different answer, and `MUNI_RESULTS_VERSION` stays
where it was. The figures are the instructions per byte, counted with
cachegrind against 1.3.4, on the three texts of the benchmark in
`tools/oracle/bench/`.

- Word, sentence and line boundaries read the classes of every code
  point below U+0800 from an array, without the table's levels. On the
  text with Russian, Greek, Arabic, Hebrew and Hindi, sentence boundaries
  take 29% fewer instructions, word boundaries 19% and line breaks 12%
  fewer. Word boundaries there match ICU4X, and sentences are below it.
  Latin takes 1 to 5% fewer, and CJK is unchanged
  ([#351](https://github.com/Rawframe-Project/maul-unicode/pull/351)).
- Normalization:
  - Chinese, Japanese and Korean text: NFC takes 19% fewer instructions,
    now below ICU4C, and NFKC 13% fewer. Runs of ideographs and Hangul
    are read in a loop of their own.
  - Latin and the ru el ar he hi text: NFD takes 9% fewer. A
    decomposition takes its two-byte parts, mostly the marks of accented
    letters, from the flat array of quick checks. NFC and NFKC on the ru
    el ar he hi text take 3 to 4% fewer.
  ([#355](https://github.com/Rawframe-Project/maul-unicode/pull/355),
  [#356](https://github.com/Rawframe-Project/maul-unicode/pull/356)).
- The generated tables grow by 5,760 bytes, all within their ceilings:
  1,920 each for the Word_Break, Sentence_Break and Line_Break values of
  the two-byte code points.

## [1.3.4](https://github.com/Rawframe-Project/maul-unicode/compare/v1.3.3...v1.3.4) (2026-12-04)

### Fixed

- A segment iterator whose bytes a caller changed by hand to show a hold
  open, on a grapheme iterator or a line iterator at the anywhere level,
  tripped an assertion at the end of its text in builds that keep
  assertions. Neither rule set ever holds, and such an iterator is now
  refused with `muni_errorInvalid`. Release builds read nothing outside
  the state either way, and an iterator an init call set up is not
  affected
  ([#341](https://github.com/Rawframe-Project/maul-unicode/issues/341),
  [#342](https://github.com/Rawframe-Project/maul-unicode/pull/342)).

### Changed

Faster normalization and case mapping, with the same results: no
function gives a different answer, and `MUNI_RESULTS_VERSION` stays
where it was. The figures are the instructions per byte, counted with
cachegrind against 1.3.3, on the three texts of the benchmark in
`tools/oracle/bench/`.

- Normalization takes fewer instructions on all three texts:
  - Latin: NFC and NFKC 51 to 52% fewer, NFD 16% fewer. Runs of ASCII
    are scanned eight bytes at a time.
  - Chinese, Japanese and Korean: NFD 43% fewer, NFC 27% and NFKC 23%
    fewer. Hangul syllables decompose by arithmetic, and runs of code
    points in blocks that are inert in the form are copied without
    decoding them or the table.
  - Russian, Greek, Arabic, Hebrew and Hindi: NFC and NFKC 22% fewer,
    NFD 14% fewer. The quick check of a two-byte code point comes from a
    flat array.
  ([#343](https://github.com/Rawframe-Project/maul-unicode/pull/343),
  [#344](https://github.com/Rawframe-Project/maul-unicode/pull/344),
  [#345](https://github.com/Rawframe-Project/maul-unicode/pull/345),
  [#347](https://github.com/Rawframe-Project/maul-unicode/pull/347)).
- Case mapping and folding take about half the instructions on Chinese,
  Japanese and Korean text, and 15 to 27% fewer on the other alphabets.
  Text in blocks where nothing changes case is copied without decoding
  it or the table, and a two-byte code point takes its case record from
  a flat array. On Latin text lowercasing and folding take 7 and 12%
  fewer, and uppercasing the same as before
  ([#339](https://github.com/Rawframe-Project/maul-unicode/pull/339),
  [#348](https://github.com/Rawframe-Project/maul-unicode/pull/348)).
- The generated tables grow by 9,880 bytes, all within their ceilings:
  - 5,400 for the case table, which takes three levels instead of five;
  - 128 for the blocks of case-less code points;
  - 1,920 for the case records of the two-byte code points;
  - 512 for the blocks of inert code points, a bit per block and form;
  - 1,920 for the quick checks of the two-byte code points.

## [1.3.3](https://github.com/Rawframe-Project/maul-unicode/compare/v1.3.2...v1.3.3) (2026-11-29)

### Changed

Faster word and sentence boundaries, with the same results: no function
gives a different answer, and `MUNI_RESULTS_VERSION` stays where it was.
The figures are the instructions per byte, counted with cachegrind
against 1.3.2, on the three texts of the benchmark in
`tools/oracle/bench/`.

- `muniFindWordBreaks` takes 25 to 33% fewer instructions. It now
  collects many boundaries per step, reading most text in a loop over
  the table of word class pairs. On Latin text it matches ICU4X, and on
  Chinese and Japanese it takes 0.71 times ICU4X's instructions. Word
  iterators take about the same as before
  ([#335](https://github.com/Rawframe-Project/maul-unicode/pull/335)).
- Sentence boundaries take 20 to 44% fewer instructions, through
  `muniFindSentenceBreaks` and through an iterator alike. Between the
  ends of sentences they read only each code point's class, since a
  sentence can break only after a terminator or a paragraph separator.
  On Latin, Chinese and Japanese text they take 0.70 to 0.74 times
  ICU4X's instructions
  ([#337](https://github.com/Rawframe-Project/maul-unicode/pull/337)).

## [1.3.2](https://github.com/Rawframe-Project/maul-unicode/compare/v1.3.1...v1.3.2) (2026-11-29)

### Fixed

- An out-of-bounds read in word iterators, which 1.3.1 brought in. A
  word or sentence iterator keeps its caller's break class override
  table and checks its classes only when the table is set; the caller
  must leave it unchanged. A caller that changed a class there to one
  outside the rule set's classes made a word iterator read outside an
  internal table, with wrong boundaries. Such a class now reads as
  Other, and nothing is read outside a table. A table left unchanged
  gives the same boundaries as before, and no result changes
  ([#333](https://github.com/Rawframe-Project/maul-unicode/issues/333),
  [#332](https://github.com/Rawframe-Project/maul-unicode/pull/332)).

### Changed

- NFC and NFKC take 7 to 18% fewer instructions, and NFD 4 to 14%
  fewer, with the same results. The table of the normalization quick
  checks takes three levels instead of five, 2,802 bytes more
  ([#329](https://github.com/Rawframe-Project/maul-unicode/pull/329)).

## [1.3.1](https://github.com/Rawframe-Project/maul-unicode/compare/v1.3.0...v1.3.1) (2026-11-29)

### Changed

Faster almost everywhere, with the same results: no function gives a
different answer, and `MUNI_RESULTS_VERSION` stays where it was. The
figures are the instructions per byte, counted with cachegrind, against
1.3.0 on 64 KiB of three texts: Latin; Russian, Greek, Arabic, Hebrew and
Hindi mixed; and Chinese and Japanese. They come from the benchmark in
`tools/oracle/bench/`, which runs the same work through ICU4C and ICU4X.

- Normalization to NFC and NFKC copies text that is already normalized
  instead of rebuilding it: 80 to 88% fewer instructions on all three
  texts. NFD takes 19 to 59% fewer
  ([#314](https://github.com/Rawframe-Project/maul-unicode/pull/314)).
- Case mapping and folding look up each code point once and copy what
  does not change: 40 to 75% fewer instructions
  ([#316](https://github.com/Rawframe-Project/maul-unicode/pull/316)).
- Bidi resolves and orders left-to-right text, most UI strings, without
  reading it twice and without the table for most scripts: 83 to 94%
  fewer instructions on left-to-right text, and 52% fewer on the text
  with Arabic and Hebrew paragraphs
  ([#317](https://github.com/Rawframe-Project/maul-unicode/pull/317),
  [#328](https://github.com/Rawframe-Project/maul-unicode/pull/328)).
- Line breaking decides most breaks from a table of class pairs: 28 to
  40% fewer instructions through `muniFindLineBreaks`, and 23 to 36%
  fewer through an iterator
  ([#320](https://github.com/Rawframe-Project/maul-unicode/pull/320),
  [#326](https://github.com/Rawframe-Project/maul-unicode/pull/326)).
- Grapheme clusters: `muniFindGraphemeBreaks` takes 57 to 69% fewer
  instructions, and an iterator 31 to 36% fewer. One table now holds the
  properties the rules read, and `muniFindGraphemeBreaks` collects many
  boundaries per step
  ([#319](https://github.com/Rawframe-Project/maul-unicode/pull/319),
  [#321](https://github.com/Rawframe-Project/maul-unicode/pull/321),
  [#322](https://github.com/Rawframe-Project/maul-unicode/pull/322),
  [#324](https://github.com/Rawframe-Project/maul-unicode/pull/324)).
- Word boundaries take 16 to 32% fewer instructions through
  `muniFindWordBreaks` and 12 to 25% fewer through an iterator; sentence
  boundaries 6 to 29% fewer, and script runs 10 to 40% fewer
  ([#318](https://github.com/Rawframe-Project/maul-unicode/pull/318),
  [#320](https://github.com/Rawframe-Project/maul-unicode/pull/320),
  [#325](https://github.com/Rawframe-Project/maul-unicode/pull/325)).
- UTF-8 decoding, which every call above does, handles two- and
  three-byte sequences inline
  ([#327](https://github.com/Rawframe-Project/maul-unicode/pull/327)).
- The generated tables grow by 4,918 bytes, all within their ceilings:
  - 4,451 for a new table of the normalization quick checks, which lets
    NFC and NFKC find text they can copy;
  - 128 each for the word, sentence and line break tables, which now
    read ASCII from an array;
  - 83 for the merged grapheme table.

A program that calls `muniFind*Breaks` or `muniFindScriptRuns` twice,
once with no room to count and once to fill, does the work twice. With
a first guess at the capacity, a second call is needed only on
`muni_errorCapacity`, which gives the exact count. Every boundary lies
after at least one byte, so a capacity of the text's length always
suffices.

## [1.3.0](https://github.com/Rawframe-Project/maul-unicode/compare/v1.2.0...v1.3.0) (2026-11-28)

### Added

- `muniRepairUtf8` repairs ill-formed UTF-8 in the caller's buffer:
  each maximal ill-formed subpart becomes U+FFFD, the bytes a replacing
  conversion to UTF-32 and back would give, so text that must stay
  UTF-8 needs no second buffer. The repaired text can grow to three
  times its length into the buffer after it; when it does not fit, the
  call leaves the text as it was and reports the length it needs. Valid
  text is only validated, never written
  ([#294](https://github.com/Rawframe-Project/maul-unicode/pull/294)).
- `muniMeasureUtf8` counts columns of a fixed-cell font with the new
  units `muni_unitColumn` and `muni_unitColumnWide`, for a developer
  console, a terminal or a table in a monospace font: the columns a
  text takes, a text cut to a number of columns, and a byte offset as a
  column and back. Each grapheme cluster takes 0, 1 or 2 columns: two
  for wide and fullwidth characters, emoji in emoji presentation and
  flags, none for controls, default ignorables and marks with no base.
  The two units differ only for East Asian Ambiguous characters, one
  column or two. No new tables
  ([#299](https://github.com/Rawframe-Project/maul-unicode/pull/299)).
- `muniGetBaseDirection` finds the base direction of a text's first
  paragraph from its first strong character, as `dir="auto"` does,
  without resolving the paragraph or a workspace: for aligning each
  chat line or player name by its own direction. It reports no
  direction for a text with no strong character, where a program keeps
  its own default
  ([#300](https://github.com/Rawframe-Project/maul-unicode/pull/300)).
- `muniCompareCaseless` compares two texts ignoring case without folding
  them into buffers, for a typed command or a name matched once: by
  full case folding, by canonical caseless matching (canonically
  equivalent texts match too) or by identifier caseless matching
  (NFKC_Casefold). It stops at the first difference and gives the code
  point order of the folded forms, so it sorts too. It needs the case
  and normalization components
  ([#301](https://github.com/Rawframe-Project/maul-unicode/pull/301)).
- `muniGetEmojiKind` tells whether a grapheme cluster is one emoji of
  the set UTS #51 recommends for general interchange (RGI) and of which
  kind: basic, keycap, flag, skin tone, tag or ZWJ sequence. A chat can
  show a message of emoji alone larger, and font fallback can send a
  cluster to the color emoji font. It adds 2,026 bytes of tables to the
  core library, from Unicode 18.0.0's `emoji-sequences.txt` and
  `emoji-zwj-sequences.txt`
  ([#302](https://github.com/Rawframe-Project/maul-unicode/pull/302)).

No results change: the Unicode data is still 18.0.0 and
`MUNI_RESULTS_VERSION` stays 2, so stored normalized keys, skeletons
and verdicts from 1.2.0 stay valid.

## [1.2.0](https://github.com/Rawframe-Project/maul-unicode/compare/v1.1.2...v1.2.0) (2026-11-05)

### Added

- `muniSegmentIterator_FindBreaksAround` gives the boundaries around a
  byte offset, the last at or before it and the first after it, without
  reading the text from its start: what Backspace, the arrow keys and a
  click on a word need. It answers as the iterator would, for grapheme
  clusters, words, sentences and lines at every setting, class
  overrides and a word segmenter included, and leaves the iterator as
  it was. In ordinary text it reads a few code points, so on a long
  paragraph of English prose it takes under half a microsecond for
  clusters, words and lines, where stepping a fresh iterator from the
  start takes milliseconds; sentences back up to the last terminator.
  It needs an iterator given its whole text at init
  ([#278](https://github.com/Rawframe-Project/maul-unicode/pull/278)).

No results change: the Unicode data is still 18.0.0 and
`MUNI_RESULTS_VERSION` stays 2, so stored normalized keys, skeletons
and verdicts from 1.1.2 stay valid.

## [1.1.2](https://github.com/Rawframe-Project/maul-unicode/compare/v1.1.1...v1.1.2) (2026-11-05)

### Fixed

- Every internal function that returns `bool` now carries
  `MUNI_NODISCARD`, so a compiler warns where the library would drop
  one of their answers, and `tools/check_nodiscard.py` keeps new ones
  marked. No call dropped one, so nothing a caller sees changes: same
  API, same behavior. The header tests now also check that
  `MUNI_NODISCARD` is not empty in C23
  ([#276](https://github.com/Rawframe-Project/maul-unicode/pull/276)).

No results change: the Unicode data is still 18.0.0 and
`MUNI_RESULTS_VERSION` stays 2, so stored normalized keys, skeletons
and verdicts from 1.1.1 stay valid.

## [1.1.1](https://github.com/Rawframe-Project/maul-unicode/compare/v1.1.0...v1.1.1) (2026-11-04)

### Fixed

- `MUNI_NODISCARD` was empty under GCC 14 in C23, since GCC 14 reports
  its C23 as `__STDC_VERSION__` 202000L and the macro waited for
  202311L, so a program built with GCC 14 could drop any status the
  library returns without a warning. In C the macro now takes
  `[[nodiscard]]` in any dialect after C17 whose compiler has the
  attribute. A program that drops a status now gets
  `-Wunused-result` from GCC 14 too, which `-Werror` makes an error
  ([#271](https://github.com/Rawframe-Project/maul-unicode/pull/271)).

No results change: the Unicode data is still 18.0.0 and
`MUNI_RESULTS_VERSION` stays 2, so stored normalized keys, skeletons
and verdicts from 1.1.0 stay valid.

## [1.1.0](https://github.com/Rawframe-Project/maul-unicode/compare/v1.0.0...v1.1.0) (2026-11-04)

### Added

- Every call that takes a `muniSegmentIterator` or a
  `muniScriptIterator` back now checks it first, and refuses one no
  init call set up with `muni_errorInvalid`, leaving it as it was: a
  zeroed iterator, one of stray bytes, or one whose counts, flags or
  states are out of range. Such an iterator was undefined behavior
  before, and a forged script iterator could overflow a buffer on the
  stack. `muniSegmentIterator_GetLineBreakStrictness` and
  `muniSegmentIterator_GetWritingSystem` give their defaults for it, as
  for NULL. A copy of an initialized iterator is accepted. The
  pointers an iterator keeps (the text, the overrides, the breaker)
  cannot be checked, so an iterator changed there by hand stays outside
  the contract
  ([#264](https://github.com/Rawframe-Project/maul-unicode/pull/264),
  [#267](https://github.com/Rawframe-Project/maul-unicode/pull/267)).

### Changed

- The check costs each iterator call a few nanoseconds: line breaking
  over English prose takes 1 to 2% longer, and up to 20% where every
  call reports a boundary two code points after the last. Neither
  iterator changes size
  ([#264](https://github.com/Rawframe-Project/maul-unicode/pull/264)).

No results change: the Unicode data is still 18.0.0 and
`MUNI_RESULTS_VERSION` stays 2, so stored normalized keys, skeletons
and verdicts from 1.0.0 stay valid.

## [1.0.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.13.0...v1.0.0) (2026-11-03)

The API is settled. 1.0.0 has the API and the results of 0.13.0; what
changes is what a caller may rely on from here. The promise is in
[What 1.0.0 promises](https://github.com/Rawframe-Project/maul-unicode/blob/v1.0.0/docs/internals/overview.md#what-100-promises).

### Changed

- Within 1.x no function, type, enum value, field or macro of the
  eleven public headers, `harfbuzz.h` included, is removed or renamed,
  and no release is breaking: a change that would break 1.x is made
  additive or does not ship. There will be no 2.0.0
  ([#257](https://github.com/Rawframe-Project/maul-unicode/pull/257)).
- The numbers of the property enumerations in `properties.h` are part
  of the API, so data may store them; a value a new Unicode version
  adds goes after the last
  ([#257](https://github.com/Rawframe-Project/maul-unicode/pull/257)).
- The CMake packages `maul-unicode` and `maul-unicode-harfbuzz` accept
  a request for any earlier 1.y, where 0.x accepted only its own
  version; the shared library's `SOVERSION` is `1.0`, so a program
  built against 1.0 loads any 1.0.z and is built again for 1.1
  ([#248](https://github.com/Rawframe-Project/maul-unicode/pull/248)).

No results change: the Unicode data is still 18.0.0 and
`MUNI_RESULTS_VERSION` stays 2, so stored normalized keys, skeletons
and verdicts from 0.13.0 stay valid.

## [0.13.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.12.0...v0.13.0) (2026-11-02)

### Added

- `muniMeasureUtf8` finds the longest prefix of UTF-8 text that ends at
  a boundary of a `muniTextUnit` and holds at most `maxBytes` bytes and
  at most `maxUnits` units, and gives its length in bytes and in units;
  either output may be NULL. It turns a byte offset into a count of
  units, turns a count of units into a byte offset, cuts text to fit a
  buffer, and counts the grapheme clusters of a whole text or finds
  where a count of them ends. A limit that falls inside a code point or
  a cluster ends the prefix at the boundary before it, and a count of
  UTF-16 units that falls inside a surrogate pair ends it before the
  pair. A call that fits whole and asks for no count does not walk the
  text
  ([#243](https://github.com/Rawframe-Project/maul-unicode/pull/243)).
- `muni_unitUtf16`, a new `muniTextUnit`, counts UTF-16 units: one for
  a code point up to U+FFFF, two for one past it, and one for a maximal
  ill-formed subpart, as its U+FFFD. With `muniMeasureUtf8` it maps
  UTF-8 byte offsets to the UTF-16 offsets that AppKit, UIKit and
  Android take, and back
  ([#243](https://github.com/Rawframe-Project/maul-unicode/pull/243)).

### Changed

- **Breaking:** on `muni_errorCapacity`, `muniConvertUtf8ToUtf16`,
  `muniConvertUtf16ToUtf8`, `muniConvertUtf8ToUtf32` and
  `muniConvertUtf32ToUtf8` give the input offset of the first code
  point not written, instead of the input length. The output holds the
  conversion of the input before that offset, always whole code points,
  and `neededOut` still counts the whole conversion. A caller can keep
  what was written, or convert the rest from the offset, instead of
  converting again with less input until it fits. A strict-mode error
  after the output filled up still returns that error and its offset.
  Code that read the input length from the offset on
  `muni_errorCapacity` uses its own `length`
  ([#241](https://github.com/Rawframe-Project/maul-unicode/pull/241)).

### Removed

- **Breaking:** `muniCutUtf8` is removed. `muniMeasureUtf8` with
  `maxUnits` set to `SIZE_MAX` gives the same cut; the unit now comes
  before the byte limit. No consumer called it
  ([#243](https://github.com/Rawframe-Project/maul-unicode/pull/243)).

  | 0.12.0 | 0.13.0 |
  |---|---|
  | `muniCutUtf8(text, length, budget, unit, &cut)` | `muniMeasureUtf8(text, length, unit, budget, SIZE_MAX, &cut, NULL)` |

## [0.12.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.11.0...v0.12.0) (2026-11-02)

### Added

- `muniSegmentIterator_GetWordKind` tells what the segment ending at the
  boundary a word iterator last reported holds, as a `muniWordKind`: no
  word (spaces, punctuation, symbols), a number, letters, kana or
  ideographs, the highest kind among its code points. Word movement and
  double-click selection skip segments of kind `muni_wordNone`. Letters
  with digits are letters, and a superscript digit such as "²" makes no
  number. ICU's word rule statuses agree on segments of letters or
  digits alone; on a mixed segment ICU reports the last rule it matched,
  so it calls "ab12" a number
  ([#231](https://github.com/Rawframe-Project/maul-unicode/pull/231)).

### Changed

- Word breaking executes 4.5% to 6.7% more instructions, to keep the
  kind of each segment
  ([#231](https://github.com/Rawframe-Project/maul-unicode/pull/231)).

## [0.11.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.10.0...v0.11.0) (2026-11-02)

### Added

- `muniGetDecomposition` writes the full decomposition of one code
  point, canonical (`muni_nfd`) or compatibility (`muni_nfkd`), every
  mapping applied, in canonical order; Hangul syllables give their jamo
  and a code point that does not decompose gives itself. It reports the
  count it needs, with `muni_errorCapacity` when the output is too
  small. `MUNI_MAX_DECOMPOSITION` (18, for U+FDFA in NFKD), now public
  in `normalize.h`, always suffices for this Unicode version; a release
  with a new Unicode version may raise it
  ([#227](https://github.com/Rawframe-Project/maul-unicode/pull/227)).
- `muniDecodeUtf16`, the counterpart of `muniDecodeUtf8`, decodes the
  code point at the start of UTF-16 units: a surrogate pair takes two
  units, anything else one. An unpaired surrogate gives
  `muni_errorUtf16Surrogate` with U+FFFD and one unit, as
  `muniConvertUtf16ToUtf8` replaces it, so a decoding loop always makes
  progress
  ([#228](https://github.com/Rawframe-Project/maul-unicode/pull/228)).
- `muniCutUtf8` gives the length of the longest prefix of UTF-8 text
  within a byte budget that ends at a boundary of a unit:
  `muni_unitCodePoint`, where each maximal ill-formed subpart counts as
  one, or `muni_unitGraphemeCluster`, which keeps a letter with its
  accents, an emoji ZWJ sequence or a flag whole, for text fields and
  preedit strings. The unit is an enumeration so that a later release
  can add words
  ([#230](https://github.com/Rawframe-Project/maul-unicode/pull/230)).

## [0.10.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.9.1...v0.10.0) (2026-11-02)

### ⚠ BREAKING CHANGES

- Line iterators take a strictness level and a writing system in place
  of the CJ switch. `muniSegmentIterator_EnableCjAsIdeographic(iterator,
  true)` becomes `muniSegmentIterator_SetLineBreakStrictness(iterator,
  muni_lineBreakLoose)`, which also adds loose's other breaks.
  `muniSegmentIterator_IsCjAsIdeographicEnabled` is removed;
  `muniSegmentIterator_GetLineBreakStrictness` reports the level. A new
  iterator breaks as before
  ([#221](https://github.com/Rawframe-Project/maul-unicode/pull/221)).

### Added

- Line iterators break at the levels of CSS's `line-break` property:
  strict, normal (the default), loose and anywhere, set with
  `muniSegmentIterator_SetLineBreakStrictness` before the first break.
  `muniSegmentIterator_SetWritingSystem` with
  `muni_writingChineseJapanese` turns on the rules CSS keeps for Chinese
  and Japanese. Loose breaks before small kana and the prolonged sound
  mark (Line_Break=CJ), before iteration marks and between characters
  such as two ellipses; anywhere breaks between any two grapheme
  clusters. Normal and strict keep CJ with what precedes it, as the CSS
  Text 3 Candidate Recommendation Draft of 14 August 2026 says; ICU4C's
  normal rules and earlier CSS drafts break before CJ in normal. The
  default level breaks as before, at nearly the same cost (0.15% more
  instructions on the bench)
  ([#221](https://github.com/Rawframe-Project/maul-unicode/pull/221)).
- `muniConvertCase` takes two more languages. `muni_caseGreek`
  uppercases Greek as it is written in capitals: accents and breathings
  go, a dialytika stays and appears where a dropped accent kept two
  vowels apart ("Μάιος" to "ΜΑΪΟΣ"), the disjunctive eta "ή" keeps its
  tonos when it stands alone, and an iota subscript becomes a capital
  iota; it follows ICU's Greek rules. `muni_caseArmenian` uppercases
  the ligature "և" to "ԵՎ" and titlecases it to "Եվ". Lowercasing,
  titlecasing (but the ligature) and folding follow the default rules
  ([#223](https://github.com/Rawframe-Project/maul-unicode/pull/223)).

### Changed

- The results version is 2: calls to `muniConvertCase` with
  `muni_caseGreek` or `muni_caseArmenian`, which were refused, now give
  results. No result of the earlier languages changes, so stored keys
  and skeletons stay valid; a caller that stores the results version
  sees it move once
  ([#223](https://github.com/Rawframe-Project/maul-unicode/pull/223)).

## [0.9.1](https://github.com/Rawframe-Project/maul-unicode/compare/v0.9.0...v0.9.1) (2026-11-01)

### Changed

- The headers now say what two more refusals leave.
  `muniReorderBidiLine` leaves `runsOut` and `countOut` as they were on
  `muni_errorInvalid`, and `muniGetResolvedScripts` leaves `scriptsOut`
  and `countOut` as they were on `muni_errorInvalid` and on a UTF-8
  error. Both calls always behaved this way
  ([#204](https://github.com/Rawframe-Project/maul-unicode/pull/204)).
- `base.h` now says what the results version tracks: the status and
  offset of the calls it covers, and their output on success, but not
  the bytes and counts a refusal leaves. This is why the change to
  refused skeletons below keeps it at 1
  ([#206](https://github.com/Rawframe-Project/maul-unicode/pull/206)).

### Fixed

- `muniGetBidiClass` returns Left_To_Right for every value past
  U+10FFFF, as `properties.h` says. It returned Boundary_Neutral, the
  class of the noncharacters U+10FFFE and U+10FFFF, which the table
  carried past them. Only a caller that passes a value that is no code
  point sees the change: bidi and skeletons read the class only of
  code points decoded from valid text, so their results and the results
  version are unchanged
  ([#209](https://github.com/Rawframe-Project/maul-unicode/pull/209)).
- `muniGetSkeleton` now stops at the segment that hit the limit when it
  refuses text with `muni_errorLimit` (a run of combining marks past
  `MUNI_MAX_NORMALIZATION_SEGMENT`). It writes the skeleton of the text
  shown before that segment, as far as `textOut` holds it, and
  `neededOut` gives its length in bytes; nothing from that segment on is
  written. Before, it went on past the run, dropped the marks that did
  not fit, wrote the skeleton of the rest of the text and set
  `neededOut` to 0. `muniNormalize` and `muniGetNfkcCasefold` already
  stopped this way. A skeleton that succeeds is unchanged, and so is
  the results version
  ([#203](https://github.com/Rawframe-Project/maul-unicode/pull/203)).

## [0.9.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.8.0...v0.9.0) (2026-10-31)

### Changed

- **Breaking:** the enumerations of kinds, modes and choices are
  `int32_t` instead of `uint8_t`, as the Maul family's rule for
  enumerations asks, and `muniBreakClassOverride.value` is an
  `int32_t`. Their values and numbers are unchanged. This changes the
  binary interface, so a program built against 0.8.0 is built again;
  code that stores these values in a `uint8_t` keeps working, since
  every value fits. A negative value, such as -1, is refused with
  `muni_errorInvalid`, as a value past the last one is. The 16 types
  are `muniBidiDirection`, `muniConvertMode`, `muniNormalForm`,
  `muniQuickCheck`, the nine property kinds (`muniGeneralCategory` to
  `muniBracketType`), `muniRestrictionLevel`, `muniCaseOperation` and
  `muniCaseLanguage`. `muniScript` stays a `uint32_t`, since it is a
  packed script tag, and bidi levels stay `uint8_t`
  ([#196](https://github.com/Rawframe-Project/maul-unicode/pull/196)).

  | 0.8.0 | 0.9.0 |
  |---|---|
  | `typedef uint8_t muniBidiDirection` (and the 15 other kinds) | `typedef int32_t muniBidiDirection` |
  | `muniBreakClassOverride.value`: `uint8_t` | `int32_t` |

- **Breaking:** `MUNI_SCRIPT` is renamed `MUNI_MAKE_SCRIPT`, as the
  family names a helper that makes a value:
  `MUNI_SCRIPT('L', 'a', 't', 'n')` becomes
  `MUNI_MAKE_SCRIPT('L', 'a', 't', 'n')`. It is still a macro, so it
  works in constant expressions. `MUNI_SCRIPT_COMMON`,
  `MUNI_SCRIPT_INHERITED` and `MUNI_SCRIPT_UNKNOWN` keep their names
  ([#196](https://github.com/Rawframe-Project/maul-unicode/pull/196)).

### Fixed

- `muniNormalize`, `muniConvertCase`, `muniGetNfkcCasefold`,
  `muniGetSkeleton` and `muniInvertBidiMap` refuse an output that
  overlaps their input with `muni_errorInvalid`, before they write
  anything. Before, transforming text in place returned
  `muni_success` with a corrupted result, and inverting a map in place
  destroyed the map. Text cannot be transformed in place: write the
  result to another buffer. A call that kept its input and output
  apart behaves as before, and results are unchanged
  ([#191](https://github.com/Rawframe-Project/maul-unicode/pull/191)).
- `muniInvertBidiMap` clears `inverseOut` over its whole count when it
  refuses a map with an entry out of range or a repeated entry. It used
  to leave a mix of its working marks and partial entries, which the
  header called unspecified. A NULL argument or an `inverseOut` that
  overlaps the map still leaves it as it was
  ([#192](https://github.com/Rawframe-Project/maul-unicode/pull/192)).
- The header of `muniSegmentIterator_NextLineBreak` said a
  `muni_errorBusy` refusal sets `mandatoryOut` to false. The call
  leaves it as it was, as it always did, and the header now says so
  ([#179](https://github.com/Rawframe-Project/maul-unicode/pull/179)).
- A change to the version in `include/maul-unicode/base.h` now
  configures an existing build directory again, so the CMake project
  version, the package version file and the pkg-config file follow it.
  Before, they kept the version of the first configure
  ([#200](https://github.com/Rawframe-Project/maul-unicode/pull/200)).

## [0.8.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.7.0...v0.8.0) (2026-10-29)

### Changed

- **Breaking:** the case mappings are named `muniGet...`, as the Maul
  family's naming rule asks of functions that act on no object. Their
  parameters, results and the results version are unchanged: code that
  calls them changes the name and nothing else. The engine and
  maul-locale each rename these calls once, with their next pin of
  maul-unicode
  ([#161](https://github.com/Rawframe-Project/maul-unicode/pull/161)).

  | 0.7.0 | 0.8.0 |
  |---|---|
  | `muniToLower` | `muniGetLowercase` |
  | `muniToUpper` | `muniGetUppercase` |
  | `muniToTitle` | `muniGetTitlecase` |
  | `muniToNfkcCasefold` | `muniGetNfkcCasefold` |

## [0.7.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.6.0...v0.7.0) (2026-10-29)

### Changed

- **Breaking:** the calls that act on a segment or script iterator are
  named after the iterator, and `muniResultName` is now
  `muniGetResultName`, as the Maul family's naming rule asks. Their
  parameters and behavior are unchanged: code that calls them changes
  the name and nothing else. maul-locale moves to the new names with
  its next pin of maul-unicode
  ([#150](https://github.com/Rawframe-Project/maul-unicode/pull/150)).

  | 0.6.0 | 0.7.0 |
  |---|---|
  | `muniResultName` | `muniGetResultName` |
  | `muniFeedSegmentIterator` | `muniSegmentIterator_Feed` |
  | `muniNextSegmentBreak` | `muniSegmentIterator_NextBreak` |
  | `muniNextLineBreak` | `muniSegmentIterator_NextLineBreak` |
  | `muniSetComplexBreaker` | `muniSegmentIterator_SetComplexBreaker` |
  | `muniSetBreakClassOverrides` | `muniSegmentIterator_SetBreakClassOverrides` |
  | `muniSetLineOptions(iterator, muni_lineCjAsIdeographic)` | `muniSegmentIterator_EnableCjAsIdeographic(iterator, true)` |
  | `muniFeedScriptIterator` | `muniScriptIterator_Feed` |
  | `muniNextScriptRun` | `muniScriptIterator_NextRun` |

  The initializers (`muniInitLineIterator` and the others), the
  `muniFind*` calls, `muniEncodeUtf8` and every other text and code
  point function keep their names.
- **Breaking:** whether a line iterator breaks before Line_Break=CJ
  characters, such as the small kana and the prolonged sound mark, is
  now a switch, which `muniSegmentIterator_EnableCjAsIdeographic` turns
  on with `true` and off with `false`. It is off in a new line iterator, which
  then follows the default rules of UAX #14, as an iterator without
  options did before. As the option was, it is set before the first
  break and refused for any iterator that is not a line iterator
  ([#150](https://github.com/Rawframe-Project/maul-unicode/pull/150)).

### Added

- `muniSegmentIterator_IsCjAsIdeographicEnabled` tells whether a line
  iterator resolves CJ as ID. It gives false for a NULL iterator and
  for one that is not a line iterator
  ([#150](https://github.com/Rawframe-Project/maul-unicode/pull/150)).

### Removed

- **Breaking:** `muniSetLineOptions` and `muni_lineCjAsIdeographic`.
  Use the switch above: `muniSegmentIterator_EnableCjAsIdeographic`
  with `true` in place of the option, and with `false` in place of 0
  ([#150](https://github.com/Rawframe-Project/maul-unicode/pull/150)).

## [0.6.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.5.0...v0.6.0) (2026-10-28)

### Changed

- **Breaking:** the word segmenter callback type `muniComplexBreakFn`
  is renamed `muniComplexBreakFunction`, the name the Maul family gives
  its callback types. Its parameters and contract and
  `muniSetComplexBreaker` are unchanged: code that names the type
  changes the name, and code that only passes a function changes
  nothing
  ([#130](https://github.com/Rawframe-Project/maul-unicode/pull/130)).

### Fixed

- **Breaking:** `muniEncodeUtf8` takes the output's capacity after
  `bytes`: `muniEncodeUtf8(codePoint, bytes, capacity, sizeOut)`.
  Before, it wrote up to four bytes without knowing the array's size,
  so a caller encoding into the rest of its own buffer that checked the
  room wrongly had bytes written past its end. Now a capacity below the
  encoding's length returns `muni_errorCapacity`, writes no byte and
  puts the length needed, 1 to 4, in `sizeOut`; a NULL `bytes` with
  capacity 0 measures. A surrogate, a value past U+10FFFF, a NULL
  `sizeOut`, or a NULL `bytes` with a nonzero capacity returns
  `muni_errorInvalid` and leaves both outputs as they were
  ([#129](https://github.com/Rawframe-Project/maul-unicode/pull/129)).

## [0.5.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.4.0...v0.5.0) (2026-10-28)

### Added

- `MUNI_MAX_NORMALIZATION_SEGMENT` (32) in `normalize.h` names the
  bound behind every `muni_errorLimit`: a normalization segment, a
  starter and the marks after it, has at most 32 code points, so 31
  marks may follow a starter. `muniNormalize`, `muniToNfkcCasefold` and
  `muniGetSkeleton` refuse a longer one, as before
  ([#108](https://github.com/Rawframe-Project/maul-unicode/pull/108)).
- `MUNI_MAX_SCRIPT_EXTENSIONS` (32) in `properties.h` and
  `MUNI_MAX_RESOLVED_SCRIPTS` (64) in `security.h`: an array of that
  size always holds what `muniGetScriptExtensions` and
  `muniGetResolvedScripts` write for this release's Unicode version. A
  later Unicode version may raise them; the calls still report the
  count they need and return `muni_errorCapacity` instead of writing
  past a smaller array
  ([#119](https://github.com/Rawframe-Project/maul-unicode/pull/119)).
- `MUNI_RESULTS_VERSION` and `muniGetResultsVersion`. The version moves
  up with every change to what `muniNormalize`, `muniToNfkcCasefold`,
  `muniConvertCase` or `muniGetSkeleton` give, or to the verdict of
  `muniCheckIdentifier`, `muniGetRestrictionLevel`,
  `muniCheckMixedNumbers` or `muniGetResolvedScripts`, a new Unicode
  version included. Store it beside normalized keys and skeletons, and
  recompute them when it changes: a fixed rule within one Unicode
  version changes results without changing `muniGetUnicodeVersion`.
  It starts at 1, and no result changed in this release
  ([#121](https://github.com/Rawframe-Project/maul-unicode/pull/121)).

### Changed

- **Breaking:** the result codes follow the Maul family's table.
  `muni_errorInvalid` (-1) and `muni_errorCapacity` (-2) keep their
  values, `muni_errorLimit` moves from -10 to -9, and the library's own
  errors move to -32 to -40: the six UTF-8 errors at -32 to -37 in
  their old order, then `muni_errorUtf16Surrogate` -38,
  `muni_errorUtf32Value` -39 and `muni_errorIdentifier` -40. Code that
  uses the names needs only a rebuild; code or data that stores the
  numbers must change them
  ([#108](https://github.com/Rawframe-Project/maul-unicode/pull/108)).
- **Breaking:** a call made at the wrong time returns the new
  `muni_errorState` (-6) instead of `muni_errorInvalid`:
  `muniSetComplexBreaker`, `muniSetBreakClassOverrides` and
  `muniSetLineOptions` on an iterator already asked for a break or
  boundary, and `muniFeedSegmentIterator` and `muniFeedScriptIterator`
  on an iterator that did not ask for more text. A wrong argument stays
  `muni_errorInvalid` in any state, and is reported first
  ([#111](https://github.com/Rawframe-Project/maul-unicode/pull/111)).
- **Breaking:** `muniDecomposePair` returns a `muniResult` and takes a
  `countOut` after `secondOut`, which receives 0 when the code point
  does not decompose, 1 for a singleton and 2 for a pair. A NULL output
  returns `muni_errorInvalid` and writes nothing. Before, it returned
  `false` both for a code point without a decomposition and for a NULL
  output, and a singleton was told from a pair only by a second code
  point of 0
  ([#117](https://github.com/Rawframe-Project/maul-unicode/pull/117)).

### Fixed

- **Breaking:** a word segmenter set with `muniSetComplexBreaker` that
  calls back into its own iterator gets the new `muni_errorBusy` (-10)
  from the three setters, `muniFeedSegmentIterator`,
  `muniNextSegmentBreak` and `muniNextLineBreak`, and the call changes
  nothing. Before, such a call worked on the iterator's state from
  before the outer `muniNextSegmentBreak` or `muniNextLineBreak`, which
  then overwrote it, so a change was lost without notice or a break
  came from stale state. The segmenter must not initialize its own
  iterator
  ([#115](https://github.com/Rawframe-Project/maul-unicode/pull/115)).

## [0.4.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.3.1...v0.4.0) (2026-10-27)

### Changed

- **Breaking:** `muniGetSkeleton` takes the workspace's size as a new
  argument after `workspace`. A workspace smaller than 2 * length
  returns `muni_errorCapacity` with offset 0 and `neededOut` 0, before
  the text is read, for all text: before, a short workspace was written
  past its end only when the text needed bidi, so the mistake passed
  tests with Latin text. A too-small output always has `neededOut`
  above its capacity, so the two errors can be told apart. `workspace`
  may be NULL only when `workspaceSize` is 0; for text that is not
  empty, that returns `muni_errorCapacity` instead of
  `muni_errorInvalid`
  ([#92](https://github.com/Rawframe-Project/maul-unicode/pull/92)).
- `muniReorderBidiLevels` and `muniReorderBidiLine` return
  `muni_errorInvalid` for a level above 126, the most rules I1 and I2
  leave, and `muniReorderBidiLine` for a paragraph level above 1, before
  writing anything. Before, a level such as 200 was ordered and
  returned `muni_success`
  ([#100](https://github.com/Rawframe-Project/maul-unicode/pull/100)).

### Fixed

- A result too long to count in a `size_t`, which a 32-bit target can
  reach through UTF-16 to UTF-8 conversion, case mapping,
  normalization, NFKC_Casefold or skeletons, returns
  `muni_errorCapacity` with `neededOut` set to `SIZE_MAX`. Before, the
  count wrapped and the call reported a size too small or returned
  `muni_success` with only part of the result written
  ([#87](https://github.com/Rawframe-Project/maul-unicode/pull/87)).
- `muniInvertBidiMap` returns `muni_errorInvalid` for a map that
  repeats an entry, such as `{2, 0, 2}`. Before, it returned
  `muni_success` with one slot of `inverseOut` never written
  ([#89](https://github.com/Rawframe-Project/maul-unicode/pull/89)).
- `muniReorderBidiLine` writes no runs when they do not fit, as
  documented. Before, it returned `muni_errorCapacity` with the runs
  that fit left in the output in logical order
  ([#99](https://github.com/Rawframe-Project/maul-unicode/pull/99)).
- `muniGetSkeleton` sets `neededOut` to 0 on every error except an
  output too small, which reports the size the skeleton needs, and
  `muni_errorInvalid`, which leaves it as it was. Before,
  `muni_errorLimit` left the bytes counted before the limit, which
  tells a caller nothing since the skeleton follows display order
  ([#101](https://github.com/Rawframe-Project/maul-unicode/pull/101)).
- `muniCheckNormalization` validates the whole text and reports a UTF-8
  error after the point where the answer became No. Before, it stopped
  there and returned `muni_success`
  ([#106](https://github.com/Rawframe-Project/maul-unicode/pull/106)).

## [0.3.1](https://github.com/Rawframe-Project/maul-unicode/compare/v0.3.0...v0.3.1) (2026-10-27)

### Fixed

- Bidi (`muniResolveBidi`, and `muniGetSkeleton` for text that needs
  bidi) resolves an FSI's direction only when the isolate takes a
  level, as UAX #9 rules X5a to X5c have it: an isolate past the depth
  limit of 125 takes no level, so its direction is never used. Every
  result is unchanged
  ([#79](https://github.com/Rawframe-Project/maul-unicode/pull/79)).

## [0.3.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.2.0...v0.3.0) (2026-10-25)

### Added

- `muniIsIdeographic` tells whether a code point has Unicode's
  Ideographic property (PropList.txt), which a word rule over ideographs
  such as CLDR's Japanese one needs. It is not Script=Han: Han includes
  the CJK radicals, which are not Ideographic, and leaves out Tangut,
  Khitan Small Script, Jurchen, Nushu and Small Seal, which are. A value
  past U+10FFFF is false. No existing result changes
  ([#63](https://github.com/Rawframe-Project/maul-unicode/pull/63)).

### Changed

- On 32-bit x86 the library is built with SSE2 (`-msse2 -mfpmath=sse`,
  from the family's compiler flags), so it needs a processor with SSE2;
  results are the same
  ([#57](https://github.com/Rawframe-Project/maul-unicode/pull/57)).

## [0.2.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.1.1...v0.2.0) (2026-10-25)

### Changed

- **Breaking:** `muniScriptIterator` is 208 bytes on every target, from
  224: its storage now fits the state it holds on 64-bit targets,
  where the state is largest, instead of keeping 16 spare bytes there.
  Programs must be rebuilt against the new headers; no
  source change is needed
  ([#54](https://github.com/Rawframe-Project/maul-unicode/pull/54)).

## [0.1.1](https://github.com/Rawframe-Project/maul-unicode/compare/v0.1.0...v0.1.1) (2026-10-25)

### Fixed

- `muniSetBreakClassOverrides` refuses a count over 0x10F800, one entry
  per scalar value, before it reads any entry, and `segment.h`
  documents that limit. The old check against `UINT32_MAX` never fired
  where `size_t` is 32 bits. GCC 14 warned about it there
  (`-Wtype-limits`), which stopped builds that treat warnings as errors
  (`MAUL_UNICODE_WERROR`). A larger count is still `muni_errorInvalid`,
  and valid tables behave the same
  ([#50](https://github.com/Rawframe-Project/maul-unicode/pull/50)).

## [0.1.0](https://github.com/Rawframe-Project/maul-unicode/compare/v0.0.1...v0.1.0) (2026-10-25)

Word, sentence and line segmentation can follow a language's
conventions where locale data such as CLDR gives a character another
class.

### Added

- Word and sentence iterators take per-code-point class overrides
  (`muniSetBreakClassOverrides`), for conventions such as Greek, which
  ends a sentence at U+003B and U+037E, and POSIX English, which keeps
  the full stop out of words but not out of numbers. The table is the
  caller's, sorted by code point and read in place.
- Line iterators take options (`muniSetLineOptions`).
  `muni_lineCjAsIdeographic` allows a line break before the small
  kana, the prolonged sound mark and the other Line_Break=CJ
  characters, as Chinese and Japanese line breaking does.

### Changed

- The shared library's SONAME carries the whole version before 1.0:
  `libmaul-unicode.so.0.1.0` instead of `.so.0.0`, so a program is
  never loaded with another 0.x release than the one it was built
  against.
- The README's quick start installs Git, CMake and GCC 14 first on
  Ubuntu 24.04, whose default GCC 13 the build refuses.

## [0.0.1](https://github.com/Rawframe-Project/maul-unicode/releases/tag/v0.0.1) (2026-10-23)

The first release: Unicode algorithms and character properties from
Unicode 18.0.0, passing every official conformance file for the
algorithms it implements.

### Added

- UTF-8, UTF-16 and UTF-32 validation that names each kind of error
  and its offset, decoding and encoding of single code points, and
  conversions between the three, strict or with U+FFFD for each
  maximal ill-formed subpart.
- Character properties for any code point: General_Category, the
  segmentation and line breaking classes, East_Asian_Width, Bidi_Class,
  mirroring and bracket pairs, combining classes, Script and
  Script_Extensions, the emoji properties, White_Space,
  Default_Ignorable_Code_Point and decimal digit values.
- Grapheme cluster, word and sentence boundaries (UAX #29) and line
  break opportunities (UAX #14), through iterators on the caller's
  stack that take text in pieces, or into arrays. A caller's word
  segmenter can break Thai, Lao, Khmer and Burmese.
- The bidirectional algorithm (UAX #9) in two bytes of caller memory
  per byte of text, with line ordering and visual maps.
- Script runs for shaping, and `maul-unicode-harfbuzz`, which gives
  HarfBuzz its Unicode data from the library.
- Normalization to NFC, NFD, NFKC and NFKD with quick checks; case
  mapping and folding with the full mappings, Final_Sigma and the
  Turkic and Lithuanian rules; NFKC_Casefold.
- Identifier properties and checks (UAX #31), confusable skeletons,
  resolved script sets, restriction levels and mixed-number detection
  (UTS #39).
- Build options to leave out normalization, case and security with
  their tables, a shared library option, a CMake package and
  pkg-config modules.
- Support for Linux, macOS, Windows with `clang-cl`, and WebAssembly.
