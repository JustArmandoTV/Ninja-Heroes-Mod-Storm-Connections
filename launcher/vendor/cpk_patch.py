"""Ersetzt Dateien in einer CPK: neue Daten werden ans Ende angehaengt, der TOC-Eintrag umgebogen.

Die Originaldatei wird beim ersten Mal als <name>.orig gesichert; gebaut wird immer aus dieser Sicherung,
damit mehrfaches Patchen nicht aufaddiert.
"""
import os
import shutil
import struct

from cc2crypt import crypt
from cpk_list import decrypt_utf, read_utf

FMT = {0: ">B", 1: ">b", 2: ">H", 3: ">h", 4: ">I", 5: ">i", 6: ">Q", 7: ">q"}


def _set(buf: bytearray, row, col, value):
    off, typ = row["_pos"][col]
    struct.pack_into(FMT[typ], buf, off, value)


def _load_utf(f, offset, size):
    """Liest eine @UTF-Tabelle; liefert (Klartext-Puffer, war_maskiert)."""
    f.seek(offset)
    raw = f.read(size)
    masked = raw[:4] != b"@UTF"
    plain = decrypt_utf(raw) if masked else raw
    size = 8 + struct.unpack(">I", plain[4:8])[0]
    return bytearray(plain[:size]), masked


def _store_utf(f, offset, buf, masked):
    f.seek(offset)
    f.write(decrypt_utf(bytes(buf)) if masked else bytes(buf))


def patch(cpk_path: str, replacements: dict, encrypt: bool):
    """replacements: {'data/ui/x.xfbin': bytes}. encrypt: Daten mit dem 64-bit-Schluessel verschluesseln."""
    backup = cpk_path + ".orig"
    if not os.path.exists(backup):
        shutil.copy2(cpk_path, backup)
    shutil.copyfile(backup, cpk_path)

    with open(cpk_path, "r+b") as f:
        hdr_buf, hdr_masked = _load_utf(f, 0x10, 0x7F0)
        hdr = read_utf(bytes(hdr_buf))[0]
        toc_off, content_off, align = hdr["TocOffset"], hdr["ContentOffset"], hdr["Align"]
        base = min(toc_off, 0x800, content_off)

        toc_buf, toc_masked = _load_utf(f, toc_off + 0x10, hdr["TocSize"])
        rows = read_utf(bytes(toc_buf))
        by_name = {f"{r.get('DirName') or ''}/{r['FileName']}".lstrip("/"): r for r in rows}

        f.seek(0, os.SEEK_END)
        end = f.tell()
        for name, data in replacements.items():
            row = by_name[name]
            end = (end + align - 1) // align * align
            f.seek(end)
            f.write(crypt(data) if encrypt else data)
            _set(toc_buf, row, "FileOffset", end - base)
            _set(toc_buf, row, "FileSize", len(data))
            _set(toc_buf, row, "ExtractSize", len(data))
            end += len(data)
            print(f"  ersetzt: {name} ({len(data)} Bytes)")

        # Datei auf Ausrichtung auffuellen und ContentSize mitziehen
        end_aligned = (end + align - 1) // align * align
        f.seek(end)
        f.write(b"\0" * (end_aligned - end))
        if "ContentSize" in hdr["_pos"]:
            _set(hdr_buf, hdr, "ContentSize", end_aligned - content_off)
        _store_utf(f, 0x10, hdr_buf, hdr_masked)
        _store_utf(f, toc_off + 0x10, toc_buf, toc_masked)
