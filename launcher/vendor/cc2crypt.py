"""XOR-Schluesselstrom fuer verschluesselte Dateien in den CPKs der 64-bit-Version (dlc/NSUNS3.exe).

Der Strom ist xorshift128 (little endian); SEED sind die ersten vier Ausgabewoerter.
Ver- und Entschluesselung sind dieselbe Operation.
"""
import struct

SEED = (0x0C789DCC, 0x90D91837, 0xCDB024CF, 0x58EB75FD)
_M = 0xFFFFFFFF


def keystream(n: int) -> bytes:
    x, y, z, w = SEED
    words = [x, y, z, w]
    while len(words) * 4 < n:
        t = (x ^ (x << 11)) & _M
        x, y, z = y, z, w
        w = (w ^ (w >> 19) ^ t ^ (t >> 8)) & _M
        words.append(w)
    return struct.pack(f"<{len(words)}I", *words)[:n]


def crypt(data: bytes) -> bytes:
    ks = keystream(len(data))
    return (int.from_bytes(data, "little") ^ int.from_bytes(ks, "little")).to_bytes(len(data), "little")
