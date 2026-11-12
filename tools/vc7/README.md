# The Visual C++ .NET 2002 toolchain

`tools/build.py` compiles the byte-identical images with the compiler the game was built with:
Visual C++ .NET 2002 (cl 13.00.9466, link 7.00.9466) and its Platform SDK. This folder holds it, as
`bin/`, `include/`, `lib/` and `PlatformSDK/`. They are git-ignored: the toolchain is Microsoft's
and not redistributable, so never commit it.

## Setting it up

The 2002 installer does not run on 64-bit Windows 10 or 11, and nothing here needs it. From the
installation media (the disc or a copy of it, holding `VS_SETUP.MSI` and `PROGRAM FILES/`):

```
python tools/vc7/setup.py <media root> [<out dir>]
```

It copies the compiler, linker, CRT headers and libraries (plain files on the disc) and unpacks the
Platform SDK from the merge-module cabinets inside `VS_SETUP.MSI` (`extract_psdk.py`, with Python's
`msilib` and Windows' `expand.exe`; `msilib` needs Python 3.12 or older). Without `<out dir>` it
fills this folder. `bin/CL.EXE` must report `Version 13.00.9466 for 80x86`.

`tools/build.py --fetch-toolchain` does the same from an ISO or archive of the media
(`--archive`), an extracted media root (`--media`) or a download you name (`--url` with
`--sha256`), with 7-Zip. No download location is built in.

The toolchain can also live elsewhere: `tools/build.py --vc7 <dir>` links it into this folder for
the build and unlinks it afterwards.
