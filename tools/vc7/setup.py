"""Populate tools/vc7/ from Visual Studio .NET 2002 media, without installing anything.

usage: python tools/vc7/setup.py <media root> [<out dir>]   e.g.  python tools/vc7/setup.py F:/2026/vs_studio_2002

The media root is the disc (or a copy of it) holding VS_SETUP.MSI and "PROGRAM FILES/". The 2002 installer does
not run on 64-bit Windows 10/11, but nothing here needs it: the compiler, CRT headers and libraries are plain
files on the disc, and the Platform SDK is unpacked from the merge-module cabinets inside VS_SETUP.MSI by
extract_psdk.py. Everything lands in git-ignored folders (bin, include, lib, PlatformSDK): the toolchain is not
redistributable and must never be committed.
"""
import os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
BIN = ["CL.EXE", "C1.DLL", "C1XX.DLL", "C2.DLL", "LINK.EXE", "LIB.EXE", "CVTRES.EXE", "RC.EXE", "RCDLL.DLL", "ML.EXE",
       "DUMPBIN.EXE", "EDITBIN.EXE", "NMAKE.EXE", "UNDNAME.EXE"]
IDE = ["MSPDB70.DLL", "MSOBJ10.DLL", "MSDIS130.DLL"]
ROOTDLL = ["MSVCR70.DLL", "MSVCP70.DLL"]   # cl.exe's own runtime; Windows 10 does not ship it


def find(root, *parts):
    """case-insensitive path lookup (disc copies are often all upper case)"""
    cur = root
    for p in parts:
        hit = next((e for e in os.listdir(cur) if e.lower() == p.lower()), None)
        if hit is None:
            sys.exit("not found under %s: %s" % (cur, p))
        cur = os.path.join(cur, hit)
    return cur


def main():
    global HERE
    media = sys.argv[1]
    src_dir = HERE
    if len(sys.argv) > 2:
        HERE = os.path.abspath(sys.argv[2])
        os.makedirs(HERE, exist_ok=True)
    vs = find(media, "PROGRAM FILES", "MICROSOFT VISUAL STUDIO .NET")
    vc7 = find(vs, "VC7")
    os.makedirs(os.path.join(HERE, "bin"), exist_ok=True)
    for f in BIN:
        shutil.copy2(find(vc7, "BIN", f), os.path.join(HERE, "bin", f))
    for f in IDE:
        shutil.copy2(find(vs, "COMMON7", "IDE", f), os.path.join(HERE, "bin", f))
    for f in ROOTDLL:
        shutil.copy2(find(media, f), os.path.join(HERE, "bin", f))
    for d, dst in (("INCLUDE", "include"), ("LIB", "lib")):
        out = os.path.join(HERE, dst)
        if os.path.isdir(out):
            shutil.rmtree(out)
        shutil.copytree(find(vc7, d), out)
    tmp = os.path.join(HERE, "_psdk_extract")
    os.makedirs(tmp, exist_ok=True)
    subprocess.run([sys.executable, os.path.join(src_dir, "extract_psdk.py"), find(media, "VS_SETUP.MSI"), tmp, "PlatformSDK"],
                   check=True)
    psdk = os.path.join(tmp, "Program Files", "Microsoft Visual Studio .NET", "Vc7", "PlatformSDK")
    out = os.path.join(HERE, "PlatformSDK")
    if os.path.isdir(out):
        shutil.rmtree(out)
    shutil.move(psdk, out)
    shutil.rmtree(tmp)
    r = subprocess.run([os.path.join(HERE, "bin", "CL.EXE")], capture_output=True, text=True)
    banner = (r.stderr or r.stdout).splitlines()[0]
    print(banner)
    if "13.00.9466" not in banner:
        sys.exit("WARNING: this is not the retail compiler build (need 13.00.9466)")


main()
