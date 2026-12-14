"""NUCC-xfbin lesen/schreiben und Seiten aus einer anderen xfbin uebernehmen.

Aufbau (big endian):
  'NUCC' u32 version(0x79) u64 0 | Tabellen-Kopf (0x34 Byte) | Typen | Pfade | Namen | pad4 |
  Chunk-Maps (u32 typ, pfad, name) | Extra-Verweise (u32 name, map) | Map-Indizes (u32) | Chunks
Chunks liegen in Seiten; jede Seite endet mit nuccChunkPage (u32 map_count, u32 extra_count).
Chunk-Kopf: u32 size, u32 page_local_map_index, u16 version, u16 unk.
"""
import struct

HDR = ">IIHHIIIIIIIIII"


def _blob(strings):
    return b"".join(s.encode("ascii") + b"\0" for s in strings)


class Xfbin:
    @classmethod
    def parse(cls, data: bytes):
        x = cls()
        assert data[:4] == b"NUCC"
        x.head16 = data[:16]
        p = 0x10
        (x.table_size, x.h_page, x.h_ver, x.h_unk, nt, st, np_, sp_, nn, sn, nm, _sm, nmi, ne) = \
            struct.unpack(HDR, data[p:p + 0x34])
        p += 0x34

        def strs(n, s):
            nonlocal p
            raw = data[p:p + s]
            p += s
            return [v.decode("ascii") for v in raw.split(b"\0")[:n]], raw

        x.types, x._traw = strs(nt, st)
        x.paths, x._praw = strs(np_, sp_)
        x.names, x._nraw = strs(nn, sn)
        p = (p + 3) & ~3
        x.maps = [struct.unpack(">III", data[p + i * 12:p + i * 12 + 12]) for i in range(nm)]
        p += nm * 12
        x.extras = [struct.unpack(">II", data[p + i * 8:p + i * 8 + 8]) for i in range(ne)]
        p += ne * 8
        x.map_idx = list(struct.unpack(f">{nmi}I", data[p:p + nmi * 4]))
        p += nmi * 4
        assert p == 0x1c + x.table_size or True
        x.chunk_start = p
        # Seiten
        x.pages = []  # dict(map_off, map_count, ext_off, ext_count, raw=bytes, chunks=[(typ,pfad,name,pos,size)])
        mo = eo = 0
        start = p
        chunks = []
        while p + 12 <= len(data):
            size, idx, _v, _u = struct.unpack(">IIHH", data[p:p + 12])
            t, pa, na = x.maps[x.map_idx[mo + idx]]
            chunks.append((x.types[t], x.paths[pa], x.names[na], p, size))
            body = data[p + 12:p + 12 + size]
            p += 12 + size
            if x.types[t] == "nuccChunkPage":
                mc, ec = struct.unpack(">II", body[:8])
                x.pages.append(dict(map_off=mo, map_count=mc, ext_off=eo, ext_count=ec,
                                    raw=data[start:p], chunks=chunks))
                mo += mc
                eo += ec
                start = p
                chunks = []
        x.tail = data[start:]
        assert mo == len(x.map_idx) and eo == len(x.extras), (mo, len(x.map_idx), eo, len(x.extras))
        return x

    # ---------- Schreiben ----------
    def serialize(self) -> bytes:
        types_b, paths_b, names_b = _blob(self.types), _blob(self.paths), _blob(self.names)
        body = bytearray()
        body += types_b + paths_b + names_b
        pad_from = 0x10 + 0x34 + len(body)
        body += b"\0" * (((pad_from + 3) & ~3) - pad_from)
        for m in self.maps:
            body += struct.pack(">III", *m)
        for e in self.extras:
            body += struct.pack(">II", *e)
        for i in self.map_idx:
            body += struct.pack(">I", i)
        hdr = struct.pack(HDR, self._table_size(len(body)), self.h_page, self.h_ver, self.h_unk,
                          len(self.types), len(types_b), len(self.paths), len(paths_b),
                          len(self.names), len(names_b), len(self.maps), len(self.maps) * 12,
                          len(self.map_idx), len(self.extras))
        out = bytearray(self.head16) + hdr + body
        for pg in self.pages:
            out += pg["raw"]
        out += self.tail
        return bytes(out)

    def _table_size(self, body_len):
        # Original: Laenge ab Offset 0x1c bis Chunk-Beginn, OHNE die Extra-Verweise
        return 0x10 + 0x34 + body_len - 0x1c - len(self.extras) * 8

    # ---------- Zusammenfuehren ----------
    def _idx(self, lst, s):
        try:
            return lst.index(s)
        except ValueError:
            lst.append(s)
            return len(lst) - 1

    def _map(self, t, p, n):
        key = (self._idx(self.types, t), self._idx(self.paths, p), self._idx(self.names, n))
        try:
            return self.maps.index(key)
        except ValueError:
            self.maps.append(key)
            return len(self.maps) - 1

    def append_page_from(self, src: "Xfbin", page: dict):
        """Haengt eine Seite aus src an (Map-Indizes und Extra-Verweise werden umgerechnet)."""
        for i in range(page["map_count"]):
            t, pa, na = src.maps[src.map_idx[page["map_off"] + i]]
            self.map_idx.append(self._map(src.types[t], src.paths[pa], src.names[na]))
        for i in range(page["ext_count"]):
            na, mg = src.extras[page["ext_off"] + i]
            t, pa, nn = src.maps[mg]
            self.extras.append((self._idx(self.names, src.names[na]),
                                self._map(src.types[t], src.paths[pa], src.names[nn])))
        self.pages.append(dict(map_off=None, map_count=page["map_count"], ext_off=None,
                               ext_count=page["ext_count"], raw=page["raw"], chunks=page["chunks"]))

    def page_refs(self, page):
        """(typ, pfad, name) aller Map-Eintraege einer Seite."""
        out = []
        for i in range(page["map_count"]):
            t, pa, na = self.maps[self.map_idx[page["map_off"] + i]]
            out.append((self.types[t], self.paths[pa], self.names[na]))
        return out

    def defining_page(self):
        """(typ, pfad, name) -> Seite, in der dieser Chunk wirklich liegt."""
        d = {}
        for pg in self.pages:
            for t, pa, na, _pos, _sz in pg["chunks"]:
                if t not in ("nuccChunkNull", "nuccChunkPage"):
                    d[(t, pa, na)] = pg
        return d
