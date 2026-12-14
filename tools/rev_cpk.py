import sys, os
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")
from cpk_list import read_utf
from cpk_extract import crilayla_decompress
from cc2crypt import crypt
def dpk(d):
    """Geteilte Datei (CPK im CPK mit ITOC): Teile der Reihe nach, CRILAYLA entpacken, zusammensetzen."""
    h=read_utf(d[16:0x800])[0]
    it=read_utf(d[h["ItocOffset"]+16:h["ItocOffset"]+16+h["ItocSize"]])
    rows=[]
    for r in it:
        for key in ("DataL","DataH"):
            if isinstance(r.get(key),bytes):
                rows+=read_utf(r[key])
    rows.sort(key=lambda r:r["ID"])
    pos=h["ContentOffset"]; out=bytearray()
    for r in rows:
        part=d[pos:pos+r["FileSize"]]
        out+=crilayla_decompress(part) if part[:8]==b"CRILAYLA" else part
        pos+=r["FileSize"]; pos=(pos+2047)//2048*2048
    return bytes(out)
def extract(cpk, names, outdir):
    with open(cpk,"rb") as f:
        f.read(16); hdr=read_utf(f.read(0x7F0))[0]
        toc=hdr["TocOffset"]; f.seek(toc); f.read(16); rows=read_utf(f.read(hdr["TocSize"]))
        res={}
        for r in rows:
            n=(r.get("DirName") or "")+"/"+r["FileName"]
            if not any(x in n for x in names): continue
            for base in (toc, hdr.get("ContentOffset") or 0):
                f.seek(base+r["FileOffset"]); d=f.read(r["FileSize"])
                if d[:4]==b"CPK ":
                    d=dpk(d)
                for cand in (d, crypt(d)):
                    if cand[:8]==b"CRILAYLA": cand=crilayla_decompress(cand)
                    if cand[:4]==b"NUCC":
                        p=os.path.join(outdir,n); os.makedirs(os.path.dirname(p),exist_ok=True)
                        open(p,"wb").write(cand); res[n]=len(cand); break
                if n in res: break
            if n not in res: print("NICHT gelesen:",n, d[:8])
        return res
def extract_bytes(cpk, paths):
    """Revolution-CPK (maskierte TOC, Dateien ab 0x800, teils geteilt/CRILAYLA): {pfad: bytes} fuer exakte Pfade."""
    out = {}
    with open(cpk, "rb") as f:
        f.read(16); hdr = read_utf(f.read(0x7F0))[0]
        toc = hdr["TocOffset"]; f.seek(toc); f.read(16); rows = read_utf(f.read(hdr["TocSize"]))
        for r in rows:
            n = (r.get("DirName") or "") + "/" + r["FileName"]
            if n not in paths: continue
            f.seek(toc + r["FileOffset"]); d = f.read(r["FileSize"])
            if d[:4] == b"CPK ": d = dpk(d)
            elif d[:8] == b"CRILAYLA": d = crilayla_decompress(d)
            assert d[:4] == b"NUCC" and len(d) == r["ExtractSize"], (n, d[:8], len(d), r["ExtractSize"])
            out[n] = d
    return out
if __name__=="__main__":
    print(extract(sys.argv[1], sys.argv[3:], sys.argv[2]))
