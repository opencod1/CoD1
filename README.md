# CoD1 Source — Call of Duty Multiplayer and Single Player (Byte-Identical Source)

A source reconstruction of **Call of Duty** (2003): the multiplayer and single-player executables
(`CoDMP.exe`, `CoDSP.exe`) and their game, cgame and ui modules, from one source tree. The source is
written so that Microsoft Visual C++ 7.0 (Visual Studio .NET 2002) reproduces the original machine
code. The same source also builds with a current Visual Studio, for working on the game.

This repo is to be used as a reference build and you need a legitimate copy of Call of Duty 1 at the
patch you build, and its assets.

## Status

Each tag rebuilds the eight retail images of one patch: `CoDMP.exe`, `main/game_mp_x86.dll`,
`main/cgame_mp_x86.dll`, `main/ui_mp_x86.dll`, `CoDSP.exe`, `gamex86.dll`, `cgamex86.dll` and
`uix86.dll`.

| Tag | Multiplayer | Single player |
| --- | --- | --- |
| `v1.1` | 1.1 | 1.0 |
| `v1.2` | 1.2 | 1.0 |
| `v1.3-beta` | 1.3 beta | 1.0 |
| `v1.3` | 1.3 | 1.3 |
| `v1.4` | 1.4 | 1.3 |
| `v1.5` | 1.5 | 1.3 |

`main` is the latest patch being 1.5.

* Every image of every tag is byte-identical to the retail file. `REPRODUCE.md` in each tag lists
  the SHA-256 of its eight images.
* The images link normally. The build then stamps each with the recorded historical metadata: the
  link timestamps, the PDB GUID and age, the Rich header and the PE header offset that follows from
  it. Code, data, imports, relocations and the section layout come from compiling and linking; the
  stamp changes only those fields.
* The retail `CoDSP.exe` is SafeDisc-protected: its code is encrypted on disk, so the file itself
  cannot be compared. The rebuilt `CoDSP.exe` is the unprotected executable. It is identical to a
  decrypted dump of the retail one everywhere except the bytes SafeDisc and the dump wrote, which no
  source reproduces.
* Byte identity proves the compiled image, not the source text: where several spellings compile to
  the same bytes, the choice among them is not evidence about the original.

## Requirements

For the byte-identical build:

* Windows and Python 3 with `pefile` and `capstone` (`python -m pip install pefile capstone`;
  verified with Python 3.10).
* Visual C++ 7.0, `cl.exe` 13.00.9466 and `link.exe` 7.00.9466, with its Platform SDK and static
  CRT. Either your own copy, or set it up from the Visual Studio .NET 2002 media with
  `tools/vc7/setup.py` or `--fetch-toolchain` (needs 7-Zip): see
  [tools/vc7/README.md](tools/vc7/README.md). Other compilers do not give the same code.

For the Visual Studio build:

* Visual Studio 2019 or 2022 with the C++ desktop workload. The project generator
  ([premake](https://premake.github.io/)) is bundled, so nothing else is needed.

## Building

### Getting the source

Each patch is a tag (see the table above). Clone just the patch you want, for example 1.1:

```
git clone --branch v1.1 --single-branch https://github.com/opencod1/CoD1.git
```

Replace `v1.1` with `v1.2`, `v1.3-beta`, `v1.3`, `v1.4` or `v1.5`. A plain `git clone` gives
`main`, which is 1.5; in a full clone, `git checkout v1.3` (or any other tag) switches patch.

### Byte-identical

```
python -I tools\build.py --vc7 "C:\path\to\vc7"
```

or, from the Visual Studio .NET 2002 media (an ISO or archive of it; no download location is
built in):

```
python -I tools\build.py --fetch-toolchain --archive "C:\path\to\media.iso"
```

The build regenerates the projects, compiles and links the eight images from the committed
manifests, stamps them and writes them to `release/<patch>/`, laid out like the game folder, with
their PDBs and maps. It prints the SHA-256 of each image next to the recorded one. It never runs the
programs it builds and reads no retail file unless you add `--original C:\path\to\your\game`, which
compares the result with your own copy (PASS or FAIL per image; `CoDSP.exe` is reported as not comparable).
`--mp-only` and `--sp-only` build one half. `tools\build.bat` takes the same options. All options,
the toolchain setup and the build environment are in [REPRODUCE.md](REPRODUCE.md).

### Visual Studio

1. Clone the tag of your patch (see [Getting the source](#getting-the-source)).
2. Run **`generate.bat`** to generate the solution. To target another toolset, pass the premake
   action, e.g. `generate.bat vs2019`.
3. Open **`src/opencod1.sln`** and build.

Output lands in `build/`, laid out like the game folder:

| Target | File |
| --- | --- |
| Multiplayer | `build/CodMP.exe` |
| Multiplayer modules | `build/main/game_mp_x86.dll`, `cgame_mp_x86.dll`, `ui_mp_x86.dll` |
| Single player | `build/CodSP.exe` |
| Single-player modules | `build/gamex86.dll`, `cgamex86.dll`, `uix86.dll` |

## Installing & running
1. Copy `CodMP.exe`, `CodSP.exe` and the three single-player DLLs into your Call of Duty 1 folder
2. Copy the three DLLs from **`build/main/`** into the game's **`main/`** folder.
3. Run **`CodMP.exe`**.

