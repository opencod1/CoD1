# Reproducing the retail 1.3 beta images

This tag (`v1.3-beta`) rebuilds Call of Duty 1.3 beta byte for byte with the compiler the game was
built with, Visual C++ 7.0 (Visual Studio .NET 2002): the four images of the 1.3 beta multiplayer
(protocol 3, Feb 2004) and the four of the single player that the 1.0, 1.1 and 1.2 releases ship
(the beta was a multiplayer-only patch).

Run every command below from the root of your checkout of this tag, wherever it is. Getting the
source and the Visual Studio build are in [README.md](README.md).

## What you need

* Windows, and Python 3 with `pefile` and `capstone` (`python -m pip install pefile capstone`;
  verified with Python 3.10).
* The Visual Studio .NET 2002 compiler (`cl.exe` 13.00.9466, `link.exe` 7.00.9466 and its Platform
  SDK). It is Microsoft's and not redistributable, so the repository does not include it: step 1
  sets it up from your own copy of the media. You are responsible for your right to use it and for
  where it comes from.
* Nothing from the game. Your own retail 1.3 beta files are only needed if you want to compare the
  result with them (step 3).

## 1. Set up the compiler (once)

The build looks for the compiler in `tools/vc7/`. To set it up from an ISO or archive of the Visual
Studio .NET 2002 media (needs 7-Zip):

```
python -I tools/build.py --fetch-toolchain --archive <the ISO or archive>
```

This extracts the compiler into `tools/vc7/` and then goes straight on to the build (step 2).
Instead of `--archive` you can give:

* `--media <folder>`: media you have already extracted (the folder holding `VS_SETUP.MSI`); no 7-Zip
  needed;
* `--url <URL> --sha256 <HEX>`: download the media first. The sha256 is checked before anything is
  extracted. No download location is built in.

Add `--7z <path to 7z.exe>` if 7-Zip is neither in its default folder nor on `PATH`.

If you already have the compiler as a folder holding `bin/`, `include/`, `lib/` and `PlatformSDK/`,
skip this step and add `--vc7 <that folder>` to the commands below.
[tools/vc7/README.md](tools/vc7/README.md) has the details.

## 2. Build

```
python -I tools/build.py
```

It builds the eight images at the same time from the committed manifests and stamps each with the
recorded historical metadata (link timestamps, PDB GUID and age, Rich header, PE header offset).
When it ends it lists each image with its sha256, and every line should end in `identical to the
recorded original`: the hashes are the ones in the tables below. The exit status is 1 if any image
failed to build or differs.

The result is in `release/1.3(beta)/`, laid out like the game folder, with each image's PDB and map:

| file | where it goes |
| --- | --- |
| `CoDMP.exe`, `CoDSP.exe`, `gamex86.dll`, `cgamex86.dll`, `uix86.dll` | the game folder |
| `main/game_mp_x86.dll`, `main/cgame_mp_x86.dll`, `main/ui_mp_x86.dll` | the game's `main/` folder |

Each image's build log is in `release/1.3(beta)/logs/`. The intermediate build folders are removed
when the build ends (`--keep` keeps them).

## 3. Compare with your own game (optional)

```
python -I tools/build.py --original "<your Call of Duty 1.3 beta folder>"
```

The folder holds `CoDMP.exe` and the three `*_mp_x86.dll` (flat or under `main/`), and the
single-player executable and DLLs next to `CoDMP.exe`, as in the game folder. After the build, each
image is reported as PASS or FAIL, and the exit status is 1 on any FAIL. `CoDSP.exe` is reported as
not comparable: the retail file is encrypted (see below). The beta patch ships no single-player
files: if the single-player DLLs are not in the folder, they are reported as not compared. Nothing
from the game is read without `--original`, and the build never runs what it builds.

## The expected hashes

Multiplayer 1.3 beta:

| image | sha256 of the retail 1.3 beta file (and of the rebuilt one) |
| --- | --- |
| CoDMP.exe | `99b33483939254efea2cf14ce5b81ae87008b921c25f5c172c1c7695f1910f8e` |
| game_mp_x86.dll | `de20d1806b10ac5e10c366e36f46f0bf42e8f619578687cc4ce1e2fd4a6d63a9` |
| cgame_mp_x86.dll | `6bcf7f0766445a8930d1a428ed93c1b36ed58f5e49360409a65845c8d6d9893c` |
| ui_mp_x86.dll | `d8475ed37c271d085c2a78dd4b184caf74e656a3c4b2abca7c25641cfe725204` |

Single player (the 1.0-1.2 releases):

| image | sha256 of the retail file (and of the rebuilt one) |
| --- | --- |
| CoDSP.exe | `89655c6adcf72f5ca158b1e430e3b6f3e835b3dd21963f81fa5d300d4c9127be` (rebuilt; see below) |
| gamex86.dll | `49ee0ad5a7271078be992bf29528aa39a57b5cb0d094ad6b43a0ea66a8033838` |
| cgamex86.dll | `1878b609127761630e229a9ade516162de844d81a6021017bb71f7d290856f3f` |
| uix86.dll | `e490b9bf77b627efdb9a7a4b0bf78aa88b05afb6811a8a96a60354c69181b8a0` |

The retail `CoDSP.exe` is SafeDisc-protected: its code and data are encrypted on disk and decrypted
when the game starts, so the file on the CD or in the patch cannot be compared. The rebuilt
`CoDSP.exe` is the unprotected executable. It is identical to a decrypted dump of the retail one
everywhere except the 2469 bytes SafeDisc and the dump wrote (import calls redirected into SafeDisc,
bytes appended to section slack), which no source reproduces. The hash in the table is the rebuilt
file's; it is recorded in `tools/layout/exe_sp_layout.json` with the historical metadata.

## Options

`tools\build.bat` takes the same options as `python -I tools/build.py`.

| option | what it does |
| --- | --- |
| `--vc7 DIR` | use the compiler in `DIR` instead of `tools/vc7/` |
| `--original DIR` | compare the result with your own game files (step 3) |
| `--mp-only`, `--sp-only` | build only the multiplayer or only the single-player images |
| `--jobs N` | parallel compiles per image (default: the number of processors, at most 16) |
| `--keep` | keep the intermediate build folders (by default only `release/` is left) |
| `--drive X:` | the drive letter the build uses (default: the first free one from `Z:` down; see below) |
| `--fetch-toolchain` | set up the compiler first (step 1): with `--archive`, `--media` or `--url` and `--sha256`, and optionally `--7z` |

## How the build works

**Fixed build paths.** The compiler's link-time code generation for `CoDMP.exe` depends on more than
the source: the order the linker gives some functions and data changes with the length and shape of
the paths the compiler and linker work in, and with the length of the temporary folder. The drive
letter and the rest of the environment make no difference.

So `build.py` never compiles from your checkout's own path, and the checkout can be anywhere. For
the length of the build it maps a free drive letter onto a folder under `build/` and runs every
compile and link from fixed paths on that drive, the same in length and shape as the ones each image
was matched from. It also points `TMP` and `TEMP` at a fixed folder there and reduces `PATH` to the
compiler and Windows. The mapping and everything on it are removed when the build ends. The exact
paths are described at the top of `tools/build.py`.

**One source tree, two builds.** Both games build from the one source tree in `src/`. The engine
code the two executables share carries the single-player differences under `#ifdef SINGLEPLAYER`;
the single-player modules are in `src/game`, `src/cgame`, `src/ui`, `src/client`, `src/server` and
`src/splines`, and the multiplayer ones in the matching `_mp` folders.

The layout tools compile preprocessed text and reorder its definitions, so even a block the
preprocessor skips changes what they compile, and the link-time ties follow that. So the multiplayer
images compile from a copy of the source with the single-player blocks taken out, exactly the
multiplayer source, and both sides from copies without the blocks marked "newer compilers only".
Nothing on the single-player side of a shared file can move a multiplayer byte.

**This patch.** `tools/layout/VERSION` (1.3(beta)) names the multiplayer patch.
`tools/layout/SP_VERSION` is absent, which means the single player of the 1.0-1.2 releases (the
tools call it 1.1).

The beta's import libraries were made with a newer toolset (Implib710), which only changes the
import hint values: `tools/layout/import_libraries.json` records the retail hints, and the build
links with copies of the compiler's import libraries that have those hints patched in.

## What the tree holds

The source, `tools/build.py` and the layout tools it runs (`tools/layout/`), and the manifests the
matching produced: function order and addresses, storage placement, link order and the historical
metadata. The tools that compared the builds with the retail images and derived the manifests from
them are not part of it.
