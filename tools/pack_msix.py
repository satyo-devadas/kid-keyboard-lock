"""Build an unsigned MSIX package (stored / uncompressed entries) for Store upload.

Usage: python3 pack_msix.py <content_dir> <output.msix>

An MSIX is a ZIP (OPC) containing the payload files, AppxManifest.xml,
AppxBlockMap.xml (SHA-256 of every 64 KB block of every file) and
[Content_Types].xml. The Store signs the package itself.
"""
import base64
import hashlib
import os
import struct
import sys
import zipfile
from xml.sax.saxutils import escape

BLOCK = 64 * 1024
FIXED_TIME = (2026, 1, 1, 0, 0, 0)

CONTENT_TYPES = {
    "exe": "application/x-msdownload",
    "dll": "application/x-msdownload",
    "png": "image/png",
}


def collect(root):
    files = []
    for dirpath, _, names in os.walk(root):
        for n in sorted(names):
            full = os.path.join(dirpath, n)
            rel = os.path.relpath(full, root).replace(os.sep, "/")
            if rel == "AppxManifest.xml":
                continue
            files.append(rel)
    files.sort()
    files.append("AppxManifest.xml")  # manifest goes last among payload files
    return files


def zinfo(name):
    zi = zipfile.ZipInfo(name, date_time=FIXED_TIME)
    zi.compress_type = zipfile.ZIP_STORED
    zi.create_system = 0
    zi.external_attr = 0
    return zi


def main(src, out):
    files = collect(src)
    exts = set()
    bm = ['<?xml version="1.0" encoding="UTF-8"?>',
          '<BlockMap xmlns="http://schemas.microsoft.com/appx/2010/blockmap" '
          'HashMethod="http://www.w3.org/2001/04/xmlenc#sha256">']
    data = {}
    for rel in files:
        with open(os.path.join(src, rel), "rb") as f:
            buf = f.read()
        data[rel] = buf
        if rel != "AppxManifest.xml":
            exts.add(rel.rsplit(".", 1)[-1].lower())
        lfh = 30 + len(rel.encode("utf-8"))
        win = rel.replace("/", "\\")
        bm.append(f'<File Name="{escape(win)}" Size="{len(buf)}" LfhSize="{lfh}">')
        for i in range(0, len(buf), BLOCK):
            h = base64.b64encode(hashlib.sha256(buf[i:i + BLOCK]).digest()).decode()
            bm.append(f'<Block Hash="{h}"/>')
        bm.append("</File>")
    bm.append("</BlockMap>")
    blockmap = "".join(bm).encode("utf-8")

    ct = ['<?xml version="1.0" encoding="UTF-8"?>',
          '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">']
    for e in sorted(exts):
        ct.append(f'<Default Extension="{e}" ContentType="{CONTENT_TYPES.get(e, "application/octet-stream")}"/>')
    ct.append('<Override PartName="/AppxManifest.xml" ContentType="application/vnd.ms-appx.manifest+xml"/>')
    ct.append('<Override PartName="/AppxBlockMap.xml" ContentType="application/vnd.ms-appx.blockmap+xml"/>')
    ct.append("</Types>")
    content_types = "".join(ct).encode("utf-8")

    if os.path.exists(out):
        os.remove(out)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_STORED) as z:
        for rel in files:
            z.writestr(zinfo(rel), data[rel])
        z.writestr(zinfo("AppxBlockMap.xml"), blockmap)
        z.writestr(zinfo("[Content_Types].xml"), content_types)

    # Verify every local file header matches the LfhSize we promised.
    with open(out, "rb") as f:
        raw = f.read()
    with zipfile.ZipFile(out) as z:
        for info in z.infolist():
            off = info.header_offset
            sig, = struct.unpack_from("<I", raw, off)
            assert sig == 0x04034B50, info.filename
            flags, = struct.unpack_from("<H", raw, off + 6)
            nlen, xlen = struct.unpack_from("<HH", raw, off + 26)
            assert xlen == 0 and not (flags & 0x08), (info.filename, xlen, flags)
            assert nlen == len(info.filename.encode()), info.filename
            assert z.read(info.filename) == (data.get(info.filename) or
                                             (blockmap if info.filename == "AppxBlockMap.xml" else content_types))
    print(f"wrote {out}: {len(files) + 2} entries, {os.path.getsize(out)} bytes")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
