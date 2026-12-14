"""Neue CPK von Grund auf bauen (fuer eigene Patch-Archive data/patch/<ver>/common.cpk).

Aufbau wie die Connections-Archive (Vorlage: Kopf- und TOC-Schema einer vorhandenen CPK, z. B. sim/data2.cpk):
  0x000  "CPK " + Kopf-UTF (CpkMode 1, Align 2048, Sorted 1, nur Dateinamen-TOC)
  0x800  "TOC " + TOC-UTF (DirName, FileName, FileSize, ExtractSize, FileOffset, ID, UserString)
  danach Dateien, je auf 2048 ausgerichtet, CC2-verschluesselt wie im Original, nicht komprimiert.
FileOffset ist relativ zur TOC (0x800), wie in den Originalen (Lesen: 0x800 + FileOffset).
read_back() liest das Ergebnis mit dem normalen CpkBuilder zur Pruefung wieder ein.
"""
from __future__ import annotations

import copy
import os
import struct
import sys

sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")
from cc2crypt import crypt  # noqa: E402
from cpk_build import CpkBuilder  # noqa: E402
from utf_table import build_full  # noqa: E402
from cpk_patch import _load_utf, _set  # noqa: E402
from cpk_list import read_utf  # noqa: E402

ALIGN = 2048
TOC_POS = 0x800


def _al(n):
    return (n + ALIGN - 1) // ALIGN * ALIGN


def toc_utf(rows):
    """TOC-UTF exakt wie in den Originalen (sim/data2.cpk): Text-Tabelle beginnt mit "<NULL>" (Position 0 = kein Text,
    v16-Absturz: CRI las einen Spaltennamen an Position 0 als NULL), danach Tabellenname "CpkTocInfo", Spaltennamen,
    dann Zeilen-Texte. Spalten: DirName/FileName (Text, je Zeile), FileSize/ExtractSize (u32), FileOffset (u64),
    ID (u32), UserString (konstant "<NULL>"). Zeilenbreite 28, alle Werte big endian."""
    pool = bytearray(b"<NULL>\0CpkTocInfo\0")
    offs = {"<NULL>": 0}

    def so(t):
        if t not in offs:
            offs[t] = len(pool)
            pool.extend(t.encode("ascii") + b"\0")
        return offs[t]
    cols = [(0x5A, "DirName"), (0x5A, "FileName"), (0x54, "FileSize"), (0x54, "ExtractSize"),
            (0x56, "FileOffset"), (0x54, "ID"), (0x3A, "UserString")]
    coldefs = bytearray()
    for flag, name in cols:
        coldefs += bytes([flag]) + struct.pack(">I", so(name))
        if flag == 0x3A:
            coldefs += struct.pack(">I", 0)  # Konstante "<NULL>"
    rowdata = bytearray()
    for r in rows:
        rowdata += struct.pack(">IIIIQI", so(r["DirName"]), so(r["FileName"]), r["FileSize"], r["ExtractSize"],
                               r["FileOffset"], r["ID"])
    rows_off = 24 + len(coldefs)
    strs_off = rows_off + len(rowdata)
    while (strs_off + len(pool)) % 8:  # Tabellengroesse auf 8 aufgefuellt (wie Original)
        pool.append(0)
    size = strs_off + len(pool)
    head = struct.pack(">IHHIIIHHI", size, 0, rows_off, strs_off, size, 7, len(cols), 28, len(rows))
    return b"@UTF" + head + coldefs + rowdata + bytes(pool)


def build_cpk(template: str, files: dict, dst: str):
    """files: {'data/stage/x.xfbin': bytes}"""
    t = CpkBuilder(template)
    toc = copy.deepcopy(t.toc)
    t.close()
    names = sorted(files)
    rows = []
    for i, path in enumerate(names):
        d, n = path.rsplit("/", 1)
        rows.append({"DirName": d, "FileName": n, "FileSize": 0, "ExtractSize": len(files[path]),
                     "FileOffset": 0, "ID": i, "UserString": "<NULL>"})
    # TOC-Groesse haengt nicht von den Offset-Werten ab (feste Spaltentypen) -> zweimal bauen
    toc_block_len = 16 + len(toc_utf(rows))
    content = _al(TOC_POS + toc_block_len)
    pos = content
    blobs = []
    for r, path in zip(rows, names):
        enc = crypt(files[path])
        r["FileSize"] = len(enc)
        r["FileOffset"] = pos - TOC_POS
        blobs.append((pos, enc))
        pos = _al(pos + len(enc))
    tu = toc_utf(rows)
    assert 16 + len(tu) == toc_block_len
    toc_block = b"TOC \xff\x00\x00\x00" + struct.pack("<I", len(tu)) + b"\0\0\0\0" + tu
    # Kopf: Vorlagen-Kopf (inkl. Spalte CrcTable, die build_full nicht schreiben kann) in place aendern
    total = sum(len(b) for _, b in blobs)
    with open(template, "rb") as tf:
        hbuf, _masked = _load_utf(tf, 0x10, TOC_POS - 0x10)
    hrow = read_utf(bytes(hbuf))[0]
    vals = {"ContentOffset": content, "ContentSize": pos - content, "TocOffset": TOC_POS,
            "TocSize": len(toc_block), "Files": len(rows), "EnabledPackedSize": total, "EnabledDataSize": total}
    for k, v in vals.items():
        _set(hbuf, hrow, k, v)
    for k in ("EtocOffset", "ItocOffset", "GtocOffset", "HtocOffset", "HgtocOffset"):
        assert hrow.get(k) in (None, 0), (k, hrow.get(k))  # Vorlage ohne Zusatz-Tabellen
    assert hrow["Sorted"] == 1 and hrow["CpkMode"] == 1 and hrow["Align"] == ALIGN
    header_utf = bytes(hbuf)  # unmaskiert speichern (Leser erkennt beides)
    assert 16 + len(header_utf) <= TOC_POS
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "wb") as f:
        f.write(b"CPK \xff\x00\x00\x00" + struct.pack("<I", len(header_utf)) + b"\0\0\0\0")
        f.write(header_utf)
        f.write(b"\0" * (TOC_POS - f.tell()))
        f.write(toc_block)
        for p, b in blobs:
            f.write(b"\0" * (p - f.tell()))
            f.write(b)
        f.write(b"\0" * (pos - f.tell()))
    return dst


def read_back(dst: str, files: dict):
    b = CpkBuilder(dst)
    for path, data in files.items():
        assert b.get(path) == data, path
    n = len(b.rows)
    b.close()
    return n
