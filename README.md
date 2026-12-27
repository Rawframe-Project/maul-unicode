<h1 align="center">Maul Unicode</h1>

<p align="center"><b>Knows where a character ends, so your backspace does too.</b><br>
Characters, words, lines, directions, scripts and look-alikes in any language.<br>
Written in C. No dependencies. No allocation. MIT.</p>

<p align="center">
<a href="https://github.com/Rawframe-Project/maul-unicode/actions/workflows/ci.yml"><img src="https://github.com/Rawframe-Project/maul-unicode/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
<a href="https://github.com/Rawframe-Project/maul-unicode/releases"><img src="https://img.shields.io/github/v/release/Rawframe-Project/maul-unicode?color=ff7a1a" alt="Release"></a>
<a href="LICENSE"><img src="https://img.shields.io/github/license/Rawframe-Project/maul-unicode?color=565d65" alt="License: MIT"></a>
<a href="https://scorecard.dev/viewer/?uri=github.com/Rawframe-Project/maul-unicode"><img src="https://api.scorecard.dev/projects/github.com/Rawframe-Project/maul-unicode/badge" alt="OpenSSF Scorecard"></a>
</p>

<p align="center"><img src="docs/media/backspace.webp" width="100%" alt="Two rows of steel type hold the same five characters: a broken chain emoji, the flag of Turkey, a Hindi syllable, a Korean syllable and an accented e. A steel key marked backspace is pressed five times. In the upper row, which erases code points, each block comes back damaged, in orange: the chain is whole again, the flag is a letter T, the accent is gone. In the lower row each block disappears cleanly."></p>

<p align="center"><a href="docs/user/getting-started.md">Get started</a> · <a href="docs/README.md">Documentation</a> · <a href="https://rawframe-project.github.io/maul-unicode/api.html">API reference</a></p>

Five characters, 13 code points. Each character gets one backspace, as if the caret stood right behind it. The upper row erases the last code point, as simple code does, and leaves something the user never typed: a broken chain becomes a whole one, a flag becomes the letter T. The lower row erases what Maul Unicode says is one character. The program that made the picture asked the library for every boundary, HarfBuzz shaped the letters, and Blender rendered the steel.

## Lines break where they may

<img src="docs/media/lines.webp" width="100%" alt="Steel blocks of type in English, Chinese, Russian and French fill a tray. A steel wall moves in and the blocks slide down to new lines, then back out again. A price keeps its currency sign, a bracket keeps its word, and no Chinese full stop starts a line.">

The wall moves, and the text finds its lines again. Each block is a piece the library says must stay whole: `$3.50,` keeps its sign and its comma, `(See` its bracket, and a Chinese full stop never starts a line. A line may also break inside a word that has a hyphen, and between two Chinese characters. Maul Unicode found the places to break, HarfBuzz shaped the letters, and Blender drew the steel.

Thai, Lao, Khmer and Burmese put no spaces between words. For them the library asks a dictionary of your choice.

## Both directions in one line

<img src="docs/media/directions.svg" width="100%" alt="Five runs of a text that mixes English and Hebrew. Above, the order they are typed in. Below, the order they are shown in: the Hebrew words change places around the number, and the English stays.">

Text is stored in the order it is typed. When Hebrew or Arabic meets English or a number, it is shown in another. The library gives the runs of each line in the order to draw them, and the script of each run for the shaper.

## Backspace, in code

```c
#include "maul-unicode/segment.h"

#include <string.h>

// Removes the character before the caret; returns the new caret.
size_t Backspace(char* text, size_t* length, size_t caret)
{
    muniSegmentIterator characters;
    size_t before = 0;
    size_t after = 0;
    if (caret == 0 ||
        muniInitGraphemeIterator(&characters, text, *length, false) != muni_success ||
        muniSegmentIterator_FindBreaksAround(&characters, caret - 1, &before, &after) != muni_success)
    {
        return caret;
    }
    memmove(text + before, text + caret, *length - caret);
    *length -= caret - before;
    return before;
}
```

It reads only the text around the caret, not the whole document. The arrow keys, double-click selection and cutting text to fit a buffer work the same way; see [Segmentation](docs/user/segmentation.md).

## What is inside

- **Encodings**: UTF-8, UTF-16 and UTF-32 checked, converted and repaired. Input is treated as hostile.
- **Boundaries**: characters, words and sentences (UAX #29) and lines (UAX #14), and text measured in UTF-16 units, characters or terminal columns.
- **Directions and scripts**: bidirectional text (UAX #9) and script runs for shaping, with Unicode functions for HarfBuzz.
- **Same text, other bytes**: normalization (UAX #15), case mapping with the Turkic and Lithuanian rules, and NFKC_Casefold.
- **Look-alikes**: identifiers (UAX #31) and confusable detection (UTS #39), for names that only look the same.
- **Properties**: categories, scripts, emoji, digits and the classes behind every rule above.

Every answer comes from one Unicode version, 18.0.0, and every official conformance test passes completely. Iterators live on your stack and results go into your buffers. Every function is safe from any thread, and results are identical on every platform. Normalization, case and look-alikes can be left out of a build with their tables.

## Quick start

It builds with CMake 3.25 or newer and GCC 14 or newer, Clang 19 or newer, or Apple Clang. Ubuntu 24.04's default compiler is GCC 13, which the build refuses, so there install GCC 14, with Git and CMake, and tell CMake to use it:

```sh
sudo apt install git cmake gcc-14
export CC=gcc-14
```

Then, on Linux and macOS:

```sh
git clone https://github.com/Rawframe-Project/maul-unicode.git
cd maul-unicode
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
./build/sample_segments "Hello, world. 👋🏽 Next."
```

A `build/` that GCC 13 already configured keeps that compiler and fails again ("GCC 14 or newer is required"). Remove it and configure again, with `CC` exported as above, then carry on with the rest of the block from `cmake --build build`:

```sh
rm -rf build && cmake -B build -DCMAKE_BUILD_TYPE=Release
```

On Windows, add `-T ClangCL` to the first `cmake` line, `--config Release` to the second and `-C Release` to `ctest`; the sample is then `build/Release/sample_segments.exe`. Visual Studio needs its component "C++ Clang tools for Windows" for that. [Getting started](docs/user/getting-started.md) covers the web.

Install it with `cmake --install build --prefix <prefix>` and use it from CMake:

```cmake
find_package(maul-unicode REQUIRED CONFIG)
target_link_libraries(app PRIVATE maul-unicode::maul-unicode)
```

or through pkg-config as `maul-unicode`. [Getting started](docs/user/getting-started.md) covers the build options and the model the API follows.

## Platforms

Linux with GCC 14 or Clang 19 and newer, macOS with Apple Clang, Windows with `clang-cl`, and WebAssembly with Emscripten; CI builds and tests each. The public headers are C17 and C++17, so any C or C++ program can include them.

## Learn more

[Encodings](docs/user/text-encoding.md) · [Boundaries](docs/user/segmentation.md) · [Directions](docs/user/bidi.md) · [Shaping](docs/user/shaping.md) · [Normalization and case](docs/user/normalization-and-case.md) · [Look-alikes](docs/user/security.md) · [Properties](docs/user/properties.md) · [How it works](docs/internals/overview.md) · [Developing it](docs/operations/development.md) · [Changelog](CHANGELOG.md)

Maul Unicode belongs to the Maul family of standalone C libraries, which share one set of conventions. [Maul UI](https://github.com/Rawframe-Project/maul-ui) uses it for its text, and [Maul Locale](https://github.com/Rawframe-Project/maul-locale) for its words and lines.

## Stable API

Maul Unicode is at 1.x and stays there: a program that builds against one release builds against every later one. A new Unicode version is a new release of the library, and the [changelog](CHANGELOG.md) says when stored results have to be computed again.

## Contributing

Issues are welcome. Pull requests are accepted for issues a maintainer has approved; see [CONTRIBUTING.md](https://github.com/Rawframe-Project/.github/blob/main/CONTRIBUTING.md). The project is developed with AI coding agents, directed and reviewed by its maintainers; outside contributions follow the [AI policy](https://github.com/Rawframe-Project/.github/blob/main/AI_POLICY.md).

## License

Maul Unicode is under the [MIT license](LICENSE). Two parts of it come from Unicode, Inc., copyright 1991-2026, and stay under the [Unicode License v3](LICENSES/Unicode-3.0.txt) too:

- The data: the files in `tools/ucd/` are Unicode's, and every table in `src/generated/`, so every built library, is made from them.
- Greek uppercasing in `src/case.c` and the bracket stack of script runs in `src/script_runs.c` follow [ICU](https://github.com/unicode-org/icu)'s code, whose files also hold work of IBM, copyright 1995-2016, under the older [ICU License](LICENSES/ICU.txt). Each file says at its top what is theirs and what is ours.

If you pass the library on, as source or inside a program, pass on `LICENSE` and the two texts in [LICENSES/](LICENSES) with it. An installed package has all three in `share/licenses/maul-unicode/`.
