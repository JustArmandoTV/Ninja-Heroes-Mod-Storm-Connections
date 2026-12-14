"""Listet den Inhalt einer CRI CPK-Datei (nur TOC lesen, nichts entpacken).

Nutzung: python cpk_list.py <datei.cpk> [filter]
"""
import struct
import sys


def decrypt_utf(data: bytes) -> bytes:
    # CPK-@UTF-Tabellen sind oft mit einem einfachen XOR-Stream verschleiert
    out = bytearray(len(data))
    m, t = 0x655F, 0x4115
    for i, b in enumerate(data):
        out[i] = b ^ (m & 0xFF)
        m = (m * t) & 0xFFFFFFFF
    return bytes(out)


def read_utf(buf: bytes):
    if buf[:4] != b"@UTF":
        buf = decrypt_utf(buf)
    assert buf[:4] == b"@UTF", "keine @UTF-Tabelle"
    size = struct.unpack(">I", buf[4:8])[0]
    t = buf[8:8 + size]
    rows_off, str_off, data_off, name_off, ncols, row_len, nrows = struct.unpack(">IIIIHHI", t[0:24])
    rows_off += 0  # relativ zu t
    strings = t[str_off:data_off]

    def cstr(off):
        end = strings.index(b"\0", off)
        return strings[off:end].decode("utf-8", "replace")

    cols = []
    p = 24
    sizes = {0: 1, 1: 1, 2: 2, 3: 2, 4: 4, 5: 4, 6: 8, 7: 8, 8: 4, 0xA: 4, 0xB: 8}
    fmts = {0: ">B", 1: ">b", 2: ">H", 3: ">h", 4: ">I", 5: ">i", 6: ">Q", 7: ">q", 8: ">f"}

    def read_val(typ, pos, src):
        if typ in fmts:
            return struct.unpack(fmts[typ], src[pos:pos + sizes[typ]])[0], sizes[typ]
        if typ == 0xA:
            return cstr(struct.unpack(">I", src[pos:pos + 4])[0]), 4
        if typ == 0xB:
            o, l = struct.unpack(">II", src[pos:pos + 8])
            return t[data_off + o:data_off + o + l], 8
        raise ValueError(f"Typ {typ:#x}")

    for _ in range(ncols):
        flags = t[p]; p += 1
        name = cstr(struct.unpack(">I", t[p:p + 4])[0]); p += 4
        storage, typ = flags & 0xF0, flags & 0x0F
        const = None
        if storage == 0x30:
            const, n = read_val(typ, p, t); p += n
        cols.append((name, storage, typ, const))

    rows = []
    for r in range(nrows):
        rp = rows_off + r * row_len
        row = {"_pos": {}}
        for name, storage, typ, const in cols:
            if storage == 0x50:
                row["_pos"][name] = (8 + rp, typ)  # Position im (ggf. maskierten) Puffer
                row[name], n = read_val(typ, rp, t); rp += n
            elif storage == 0x30:
                row[name] = const
            else:
                row[name] = None
        rows.append(row)
    return rows


def main():
    path = sys.argv[1]
    flt = sys.argv[2].lower() if len(sys.argv) > 2 else None
    with open(path, "rb") as f:
        hdr = f.read(16)
        assert hdr[:4] == b"CPK ", "keine CPK-Datei"
        cpk = read_utf(f.read(0x7F0))[0]
        toc_off = cpk.get("TocOffset")
        f.seek(toc_off)
        assert f.read(4) == b"TOC "
        f.read(12)
        files = read_utf(f.read(cpk.get("TocSize")))
    for e in files:
        name = f"{e.get('DirName') or ''}/{e.get('FileName')}".lstrip("/")
        if flt and flt not in name.lower():
            continue
        print(f"{name}\t{e.get('FileSize')}\t{e.get('ExtractSize')}")


if __name__ == "__main__":
    main()
