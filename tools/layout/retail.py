"""Retail images the tools compare against.

The patch is COD1_VERSION when set, otherwise the one line in tools/layout/VERSION
(1.1 when that file is absent). Images live in references/cod1-windows/<patch>/.
"""
import os

_HERE = os.path.dirname(os.path.abspath(__file__))


def _version():
    v = os.environ.get("COD1_VERSION")
    if v:
        return v.strip()
    try:
        return open(os.path.join(_HERE, "VERSION")).read().strip() or "1.1"
    except OSError:
        return "1.1"


VERSION = _version()
DIR = "references/cod1-windows/" + VERSION
