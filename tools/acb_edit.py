"""CRI-@UTF-Tabellen (ACB) bearbeiten, ohne den Aufbau zu veraendern (v48, BGM im Hub).

Ansatz: Spaltenkoepfe, Zeilen, Zeichenketten und Datenbereich werden roh gehalten. Neue Zeilen werden angehaengt, neue
Zeichenketten hinten an die Zeichenkettentabelle, neue Daten (verschachtelte Tabellen, AWB) hinten an den Datenbereich.
Bestehende Offsets bleiben damit gueltig (relativ zum Zeichenketten-/Datenbereich). Ausrichtung wie im Original:
Datenbereich-Anfang und Daten-Bloecke auf ALIGN (geprueft per Rundlauf: unveraendert gebaut == Original).

Tabellenkopf (nach '@UTF' + u32 Groesse, Offsets ab +8): u16 Version, u16 Zeilen-Offset, u32 Zeichenketten-Offset,
u32 Daten-Offset, u32 Namens-Offset, u16 Spalten, u16 Zeilenbreite, u32 Zeilen. Spalte: u8 (Speicherart | Typ) + u32 Name
(+ Konstante bei 0x30/0x70). Speicherart 0x10 leer, 0x30 konstant, 0x50 je Zeile, 0x70 konstant (2)."""
import struct

SIZES = {0: 1, 1: 1, 2: 2, 3: 2, 4: 4, 5: 4, 6: 8, 7: 8, 8: 4, 9: 8, 0xA: 4, 0xB: 8}
FMT = {0: ">B", 1: ">b", 2: ">H", 3: ">h", 4: ">I", 5: ">i", 6: ">Q", 7: ">q", 8: ">f", 9: ">d"}


def _up(n, a):
    return (n + a - 1) // a * a


class Utf:
    def __init__(self, b: bytes):
        assert b[:4] == b"@UTF", b[:4]
        self.size = struct.unpack_from(">I", b, 4)[0]
        t = b[8:8 + self.size]
        (self.ver, rows_off, str_off, data_off, self.name_off, ncol, self.row_w,
         nrows) = struct.unpack_from(">HHIIIHHI", t, 0)
        self.coldefs = t[24:rows_off]
        self.cols = []
        p, rp = 24, 0
        strs = t[str_off:data_off]
        for _ in range(ncol):
            fl, no = t[p], struct.unpack_from(">I", t, p + 1)[0]
            name = strs[no:strs.index(b"\0", no)].decode()
            st, ty = fl & 0xF0, fl & 0x0F
            c = dict(name=name, st=st, ty=ty, rpos=None, cpos=None, no=no, const=b"")
            p += 5
            if st in (0x30, 0x70):
                c["cpos"] = p
                c["const"] = bytes(t[p:p + SIZES[ty]])
                p += SIZES[ty]
            if st == 0x50:
                c["rpos"] = rp
                rp += SIZES[ty]
            self.cols.append(c)
        assert p == rows_off and rp == self.row_w, (p, rows_off, rp, self.row_w)
        self.rows = [bytearray(t[rows_off + i * self.row_w:rows_off + (i + 1) * self.row_w]) for i in range(nrows)]
        assert rows_off + nrows * self.row_w == str_off, "Luecke Zeilen/Zeichenketten"
        reg = t[str_off:data_off]
        self.strings = bytearray(reg.rstrip(b"\0") + b"\0")
        self.str_pad = len(reg) - len(self.strings)
        self.data = bytearray(t[data_off:])
        self._str_off, self._data_off = str_off, data_off
        self.col = {c["name"]: c for c in self.cols}
        self.changed = False

    # ---- Werte ----
    def _cstr(self, o):
        return self.strings[o:self.strings.index(b"\0", o)].decode()

    def get(self, i, name):
        c = self.col[name]
        if c["st"] == 0x50:
            raw, pos = self.rows[i], c["rpos"]
        elif c["st"] in (0x30, 0x70):
            raw, pos = c["const"], 0
        else:
            return None
        if c["ty"] == 0xA:
            return self._cstr(struct.unpack_from(">I", raw, pos)[0])
        if c["ty"] == 0xB:
            o, n = struct.unpack_from(">II", raw, pos)
            return bytes(self.data[o:o + n])
        return struct.unpack_from(FMT[c["ty"]], raw, pos)[0]

    def row(self, i):
        return {c["name"]: self.get(i, c["name"]) for c in self.cols}

    def add_string(self, s):
        e = s.encode() + b"\0"
        k = self.strings.find(b"\0" + e)  # vorhandene Zeichenkette wiederverwenden
        if k >= 0:
            return k + 1
        if self.strings.startswith(e):
            return 0
        o = len(self.strings)
        self.strings += e
        return o

    def add_data(self, blob, align=1):
        """Verschachtelte Tabellen packen ihre Daten dicht (SynthTable/TrackEventTable: 4/10 Byte hintereinander)."""
        if not blob:
            return 0
        o = _up(len(self.data), align)
        self.data += bytes(o - len(self.data)) + blob
        self.changed = True
        return o

    def make_per_row(self, name):
        """Konstante Spalte (0x30) in eine Spalte je Zeile (0x50) umwandeln; alle Zeilen erhalten den bisherigen Wert."""
        c = self.col[name]
        if c["st"] == 0x50:
            return
        assert c["st"] == 0x30, (name, hex(c["st"]))
        rp = 0
        for k in self.cols:  # Lage in der Zeile = Summe der vorherigen 0x50-Spalten
            if k is c:
                break
            if k["st"] == 0x50:
                rp += SIZES[k["ty"]]
        for r in self.rows:
            r[rp:rp] = c["const"]
        c["st"], c["const"], c["cpos"] = 0x50, b"", None
        self._recalc()

    def _recalc(self):
        rp, p = 0, 24
        for k in self.cols:
            p += 5
            if k["st"] in (0x30, 0x70):
                k["cpos"] = p
                p += SIZES[k["ty"]]
            if k["st"] == 0x50:
                k["rpos"] = rp
                rp += SIZES[k["ty"]]
            else:
                k["rpos"] = None
        self.row_w = rp
        self.coldefs = b"".join(bytes([k["st"] | k["ty"]]) + struct.pack(">I", k["no"]) + k["const"] for k in self.cols)
        assert all(len(r) == rp for r in self.rows)
        self.changed = True

    def insert_row(self, at, src_i, **vals):
        """wie append_copy, aber an Stelle at (sortierte CueNameTable)."""
        i = self.append_copy(src_i, **vals)
        self.rows.insert(at, self.rows.pop(i))
        return at

    def relayout(self, align=32):
        """Kopf-Tabelle (eine Zeile): Daten-Bloecke in Spaltenreihenfolge neu legen, je auf align (wie CRI: alle
        Bloecke der ACB-Kopfzeile auf 32 Byte, Ende auf 32 aufgefuellt). Unveraendert == Original (geprueft)."""
        assert len(self.rows) == 1
        blobs = [(c, self.get(0, c["name"])) for c in self.cols if c["ty"] == 0xB and c["st"] == 0x50]
        # CRI-Regel (BGM/advSE nachgemessen): naechster Block = (Ende + align) & ~(align - 1), also immer mindestens
        # 1 Byte Abstand (StreamAwbHash endet bei 24960 -> StringValueTable 24992); Ende ebenso aufgefuellt.
        data = bytearray()
        for c, b in blobs:
            if b:
                o = (len(data) + align) & ~(align - 1) if data else 0
                data += bytes(o - len(data)) + b
                struct.pack_into(">II", self.rows[0], c["rpos"], o, len(b))
            else:
                struct.pack_into(">II", self.rows[0], c["rpos"], 0, 0)
        data += bytes(((len(data) + align) & ~(align - 1)) - len(data))
        self.data = data

    def set(self, i, name, v):
        c = self.col[name]
        if c["st"] != 0x50:
            assert self.get(i, name) == v or (c["st"] == 0x10 and v in (None, 0, b"", "")), \
                ("Spalte %s ist konstant (%r), neuer Wert %r" % (name, self.get(i, name), v))
            return
        pos = c["rpos"]
        if c["ty"] == 0xA:
            struct.pack_into(">I", self.rows[i], pos, self.add_string(v))
        elif c["ty"] == 0xB:
            struct.pack_into(">II", self.rows[i], pos, self.add_data(v) if v else 0, len(v) if v else 0)
        else:
            struct.pack_into(FMT[c["ty"]], self.rows[i], pos, v)

    def append_copy(self, src_i, **vals):
        """Zeile src_i kopieren (gleiche Zeichenketten/Daten-Verweise), Werte ersetzen -> neuer Index."""
        self.rows.append(bytearray(self.rows[src_i]))
        self.changed = True
        i = len(self.rows) - 1
        for k, v in vals.items():
            self.set(i, k, v)
        return i

    # ---- bauen ----
    def build(self, data_align=None):
        rows_off = 24 + len(self.coldefs)
        str_off = rows_off + len(self.rows) * self.row_w
        if data_align is None:  # Original-Abstand Zeichenketten -> Daten nachbilden
            end = str_off + len(self.strings)
            data_off = end + self.str_pad
            for a in (32, 16, 8, 4, 2, 1):
                if (self._str_off + len(self.strings) + self.str_pad) % a == 0 and self.str_pad < a:
                    data_off = _up(end, a)
                    break
        else:
            data_off = _up(str_off + len(self.strings), data_align)
        t = bytearray(struct.pack(">HHIIIHHI", self.ver, rows_off, str_off, data_off, self.name_off, len(self.cols),
                                  self.row_w, len(self.rows)))
        t += self.coldefs
        for r in self.rows:
            t += r
        t += self.strings
        t += bytes(data_off - len(t))
        t += self.data
        if self.changed:  # Tabellen-Groessen der Originale sind Vielfache von 4
            t += bytes(-(8 + len(t)) % 4)
        return b"@UTF" + struct.pack(">I", len(t)) + bytes(t)


def check_roundtrip(b: bytes):
    """Unveraendert bauen muss das Original ergeben (rekursiv fuer verschachtelte Tabellen)."""
    u = Utf(b)
    assert u.build() == b, "Rundlauf %s" % u._cstr(u.name_off)
    n = 1
    for i in range(len(u.rows)):
        for c in u.cols:
            if c["ty"] == 0xB:
                v = u.get(i, c["name"])
                if v and v[:4] == b"@UTF":
                    n += check_roundtrip(v)
    return n


def afs2_build(entries, align=32, version=2, off_size=4, id_size=2):
    """AWB (AFS2) wie die Connections-Speicher-AWBs (advSE/common: Version 2, Offsets 4 Byte, Ids 2 Byte, 32)."""
    head = bytearray(b"AFS2" + bytes([version, off_size, id_size, 0]))
    head += struct.pack("<II", len(entries), align)
    for i, _ in entries:
        head += i.to_bytes(id_size, "little")
    tab = len(head)
    head += bytes((len(entries) + 1) * off_size)
    pos, offs, body = len(head), [], bytearray()
    for _i, blob in entries:
        offs.append(pos)
        pad = -pos % align
        body += bytes(pad) + blob
        pos += pad + len(blob)
    offs.append(pos)
    for k, v in enumerate(offs):
        head[tab + k * off_size:tab + (k + 1) * off_size] = v.to_bytes(off_size, "little")
    return bytes(head + body)
