"""Set up the VS .NET 2002 toolchain (tools/vc7/{bin,include,lib,PlatformSDK}) from its install media.

usage: python -I tools/fetch_toolchain.py --url URL --sha256 HEX   [--out DIR] [--7z PATH] [--keep-temp]
       python -I tools/fetch_toolchain.py --archive PATH [--sha256 HEX] [--out DIR] [--7z PATH] [--keep-temp]
       python -I tools/fetch_toolchain.py --media DIR [--out DIR]

The byte-identical build needs the compiler the retail game was built with: Visual C++ .NET 2002
(cl 13.00.9466, link 7.00.9466) and the Platform SDK of the same media. That toolchain is Microsoft's
and is NOT redistributable: this repository does not ship it, and this script names no download
location. You supply the media and are responsible for having the right to use it and for where it
comes from.

  --url URL       download the media (an ISO or any archive 7-Zip reads) into a temporary folder;
                  --sha256 is then required and checked before anything is extracted
  --archive PATH  a local ISO or archive of the media (checked against --sha256 when given)
  --media DIR     an already extracted media root (the folder with VS_SETUP.MSI and PROGRAM FILES/):
                  nothing is downloaded or extracted
  --out DIR       the toolchain root to populate (default tools/vc7)
  --7z PATH       7z.exe (default C:/Program Files/7-Zip/7z.exe, then 7z on PATH)
  --keep-temp     keep the temporary download / extraction folder

The archive is extracted with 7-Zip into a new temporary folder (an archive that only holds an ISO
is extracted once more), the media root is located inside it, and tools/vc7/setup.py copies the
compiler, headers and libraries and unpacks the Platform SDK from VS_SETUP.MSI (Python's msilib,
so Python 3.12 or older on Windows). It checks that cl reports 13.00.9466.
"""
import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
import urllib.request

TOOLS = os.path.dirname(os.path.abspath(__file__))
VC7 = os.path.join(TOOLS, "vc7")
SEVENZIP = r"C:\Program Files\7-Zip\7z.exe"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def download(url, dest):
    print("downloading", url)
    request = urllib.request.Request(url, headers={"User-Agent": "fetch_toolchain"})
    with urllib.request.urlopen(request) as response, open(dest, "wb") as out:
        total = int(response.headers.get("Content-Length") or 0)
        done = 0
        for block in iter(lambda: response.read(1 << 20), b""):
            out.write(block)
            done += len(block)
            if total:
                print("\r  %d / %d MB" % (done >> 20, total >> 20), end="", flush=True)
    print()
    return dest


def find_7z(given):
    for candidate in ([given] if given else []) + [SEVENZIP, shutil.which("7z"), shutil.which("7z.exe")]:
        if candidate and os.path.isfile(candidate):
            return candidate
    sys.exit("fetch_toolchain: 7-Zip not found (install it, or pass --7z PATH)")


def extract(sevenzip, archive, dest):
    os.makedirs(dest, exist_ok=True)
    print("extracting", archive)
    r = subprocess.run([sevenzip, "x", "-y", "-bd", "-o" + dest, archive], capture_output=True, text=True,
                       errors="replace")
    if r.returncode:
        sys.exit("fetch_toolchain: 7-Zip failed (exit %d):\n%s" % (r.returncode, (r.stdout + r.stderr)[-2000:]))


def is_media_root(path):
    names = {n.lower() for n in os.listdir(path)}
    return "vs_setup.msi" in names and "program files" in names


def find_media_root(top, depth=3):
    """the folder (top or below it, breadth first) holding VS_SETUP.MSI and PROGRAM FILES/"""
    level = [top]
    for _ in range(depth + 1):
        nxt = []
        for d in level:
            if is_media_root(d):
                return d
            nxt += sorted(os.path.join(d, n) for n in os.listdir(d)
                          if os.path.isdir(os.path.join(d, n)) and not os.path.islink(os.path.join(d, n)))
        level = nxt
    return None


def media_from_archive(sevenzip, archive, temp):
    root = os.path.join(temp, "media")
    extract(sevenzip, archive, root)
    found = find_media_root(root)
    if found:
        return found
    # an archive that holds the disc image: extract that once more
    images = [os.path.join(d, n) for d, _, files in os.walk(root) for n in files if n.lower().endswith(".iso")]
    if len(images) == 1:
        inner = os.path.join(temp, "media_iso")
        extract(sevenzip, images[0], inner)
        found = find_media_root(inner)
        if found:
            return found
    sys.exit("fetch_toolchain: no VS .NET 2002 media root (VS_SETUP.MSI + PROGRAM FILES/) in " + archive)


def python_flags():
    flags = []
    if sys.flags.ignore_environment:
        flags.append("-E")
    if sys.flags.no_user_site:
        flags.append("-s")
    return flags


def setup(media, out):
    print("media root:", media)
    print("toolchain:", out)
    r = subprocess.run([sys.executable] + python_flags() + [os.path.join(VC7, "setup.py"), media, out])
    if r.returncode:
        sys.exit("fetch_toolchain: tools/vc7/setup.py failed (exit %d)" % r.returncode)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog="\n\n".join(__doc__.split("\n\n")[1:]))
    source = ap.add_mutually_exclusive_group(required=True)
    source.add_argument("--url")
    source.add_argument("--archive")
    source.add_argument("--media")
    ap.add_argument("--sha256")
    ap.add_argument("--out", default=VC7)
    ap.add_argument("--7z", dest="sevenzip")
    ap.add_argument("--keep-temp", action="store_true")
    a = ap.parse_args(argv)
    try:
        sys.stdout.reconfigure(line_buffering=True)   # keep the order with setup.py's output
    except (AttributeError, ValueError):
        pass
    if a.url and not a.sha256:
        ap.error("--url needs --sha256 (the expected hash of the download)")
    if a.media and a.sha256:
        ap.error("--sha256 checks a download or archive, not an extracted --media folder")
    out = os.path.abspath(a.out)

    if a.media:
        if not os.path.isdir(a.media) or not is_media_root(a.media):
            sys.exit("fetch_toolchain: %s is not a VS .NET 2002 media root (VS_SETUP.MSI + PROGRAM FILES/)" % a.media)
        setup(os.path.abspath(a.media), out)
        return 0

    sevenzip = find_7z(a.sevenzip)
    temp = tempfile.mkdtemp(prefix="vc7_media_")
    try:
        if a.url:
            name = os.path.basename(a.url.split("?")[0].rstrip("/")) or "media"
            archive = download(a.url, os.path.join(temp, "download_" + name))
        else:
            archive = os.path.abspath(a.archive)
            if not os.path.isfile(archive):
                sys.exit("fetch_toolchain: no such archive: " + archive)
        if a.sha256:
            digest = sha256(archive)
            if digest.lower() != a.sha256.strip().lower():
                sys.exit("fetch_toolchain: sha256 mismatch for %s\n  expected %s\n  got      %s"
                         % (archive, a.sha256.strip().lower(), digest))
            print("sha256 ok:", digest)
        setup(media_from_archive(sevenzip, archive, temp), out)
    finally:
        if a.keep_temp:
            print("kept", temp)
        else:
            shutil.rmtree(temp, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
