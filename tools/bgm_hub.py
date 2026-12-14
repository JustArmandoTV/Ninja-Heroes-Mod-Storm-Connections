"""v48: Storm-4-Abenteuermusik adv00 als neues Stueck BGM_adv00 in die Connections-BGM-Liste (Entscheidung Test v47:
"BGM in Konoha" -> Hoerproben adv00..adv10, gewaehlt adv00, 75 s mit Schleife).

Connections spielt Hintergrundmusik ueber den Musik-Verwalter (EXE 0x933e00: Cue-Nummer aus BGM.acb, Liste 0) ab. Die
Liste steckt als nuccChunkNub in data/sound/Bgm/BGM.xfbin (launch/sound.cpk, unverschluesselt); alle 225 Wellen werden aus
adx2.cpk BGM.awb gestreamt. Das neue Stueck wird EINGEBETTET (AwbFile in der ACB wie bei advSE/common), damit das
1,2-GB-Archiv adx2.cpk und dessen Hash (StreamAwbHash) unveraendert bleiben.

Kette wie BGM_stage69 (Schleifen-Stueck, Cue 205): Cue -> Sequence (SeqCommand 0) -> Track -> TrackEvent (0x7d0 Synth)
-> Synth -> Waveform (+ WaveformExtensionData mit Schleife). Neue Nummern: Cue/Sequence 217, Track/Synth/Waveform 225,
Ext 146. Waveform-Spalten MemoryAwbId/Streaming/StreamAwbPortNo sind in BGM konstant (0xFFFF/1/0) -> je Zeile.
Speicher-Welle wie Connections advSE: MemoryAwbId = Nr. in AwbFile, Streaming 0, StreamAwbPortNo/Id 0xFFFF.
Quelle: Storm 4 patch/12/sound.cpk BGM.acb (Cue adv00 -> Welle 61 -> AWB-Id 1) + patch/12/data.cpk BGM.awb."""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools"]
import acb  # noqa: E402
import acb_edit  # noqa: E402
from xfbin_lib import Xfbin  # noqa: E402

S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4\data"
GAME = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS"
BGM_REL = "data/sound/Bgm/BGM.xfbin"
S4_CUE = "adv00"
NEW_NAME = "BGM_adv00"
TEMPLATE = "BGM_stage69"  # Connections-Schleifen-Stueck (LoopFlag 2 + Schleifenpunkte, Laenge unendlich)
CACHE = os.path.join(HERE, "..", "build", "snd", "s4_adv00.hca")
# v73 (Nutzer: "dieses Lied im Ninjas-Menue", mp3 ausdruecklich freigegeben): zweites eingebettetes Stueck.
# Erzeugt mit tools/mp3wav.exe (Windows Media Foundation, 48 kHz 16 Bit) + VGAudioCli (HCA, Schleife ganzes Stueck).
NINJAS_NAME = "BGM_nhninjas"
NINJAS_HCA = os.path.join(HERE, "..", "build", "snd", "ninjas_bgm.hca")
# v82 (Nutzer: Track 79.mp3 im Online Profil, Schleife): drittes eingebettetes Stueck, Cue 219 / AWB-Id 2.
# mp3wav.exe -> profil_bgm.wav (RMS -12,9 dBFS wie adv00, ohne Anhebung), VGAudioCli -l 0-4837871.
PROFIL_NAME = "BGM_nhprofil"
PROFIL_HCA = os.path.join(HERE, "..", "build", "snd", "profil_bgm.hca")
# v83: Track 03.mp3 des Nutzers solange die Siegerpose im Hub laeuft ("Suche Gegner"), RMS -12,8 dBFS, VGAudioCli -l 0-6293999
SUCHE_NAME = "BGM_nhsuche"
SUCHE_HCA = os.path.join(HERE, "..", "build", "snd", "suche_bgm.hca")


def s4_track():
    """-> (HCA-Bytes, Welle-Zeile der Storm-4-ACB, Schleife (Start, Ende))"""
    from cpk_build import CpkBuilder
    b = CpkBuilder(os.path.join(S4, "patch", "12", "sound.cpk"))
    d = b.get("data/sound/PC/BGM.acb")
    b.close()
    _, rows = acb.utf(d, 0)
    h = rows[0]
    cn, ct = acb.sub(h["CueNameTable"]), acb.sub(h["CueTable"])
    sq, tr, ev = acb.sub(h["SequenceTable"]), acb.sub(h["TrackTable"]), acb.sub(h["CommandTable"])
    sy, wt, ex = acb.sub(h["SynthTable"]), acb.sub(h["WaveformTable"]), acb.sub(h["WaveformExtensionDataTable"])
    cue = ct[next(r["CueIndex"] for r in cn if r["CueName"] == S4_CUE)]
    assert cue["ReferenceType"] == 3
    s = sq[cue["ReferenceIndex"]]
    assert s["NumTracks"] == 1
    t = tr[struct.unpack(">H", s["TrackIndex"])[0]]
    cmd = ev[t["EventIndex"]]["Command"]
    code, size = struct.unpack_from(">HB", cmd, 0)
    typ, si = struct.unpack_from(">HH", cmd, 3)
    assert code == 0x07d0 and typ == 2, (hex(code), typ)
    rt, wi = struct.unpack(">HH", sy[si]["ReferenceItems"])
    assert rt == 1
    w = wt[wi]
    loop = ex[w["ExtensionData"]]
    if os.path.exists(CACHE):
        hca = open(CACHE, "rb").read()
    else:
        b = CpkBuilder(os.path.join(S4, "patch", "12", "data.cpk"))
        _info, ents = acb.afs2_read(b.get("data/sound/PC/BGM.awb"))
        b.close()
        hca = dict(ents)[w["Id"]]
        os.makedirs(os.path.dirname(CACHE), exist_ok=True)
        open(CACHE, "wb").write(hca)
    return hca, w, (loop["LoopStart"], loop["LoopEnd"])


def hca_info(hca):
    assert hca[:4] == b"HCA\0", hca[:4]
    p, hsize = 8, struct.unpack_from(">H", hca, 6)[0]
    out = {}
    while p < hsize:
        tag = bytes(c & 0x7f for c in hca[p:p + 4])
        if tag == b"fmt\0":
            out["ch"], out["rate"] = hca[p + 4], int.from_bytes(hca[p + 5:p + 8], "big")
            out["frames"], out["delay"], out["pad"] = struct.unpack_from(">IHH", hca, p + 8)
            p += 16
        elif tag in (b"comp", b"loop"):
            if tag == b"loop":
                out["loop"] = struct.unpack_from(">II", hca, p + 4)
            p += 16
        elif tag == b"dec\0":
            p += 12
        elif tag == b"ciph":
            out["ciph"] = struct.unpack_from(">H", hca, p + 4)[0]
            p += 6
        elif tag == b"rva\0" or tag == b"vbr\0":
            p += 8
        elif tag == b"ath\0":
            p += 6
        else:
            break
    return out


def _nub(x, d):
    for pg in x.pages:
        for t, _pa, _na, pos, size in pg["chunks"]:
            if t == "nuccChunkNub":
                return pg, pos, size
    raise KeyError("nuccChunkNub")


def build(orig_xfbin: bytes, log=print):
    """-> (neue BGM.xfbin, neue Cue-Nummer)"""
    x = Xfbin.parse(orig_xfbin)
    assert x.serialize() == orig_xfbin
    pg, pos, size = _nub(x, orig_xfbin)
    body = orig_xfbin[pos + 12:pos + 12 + size]
    n = struct.unpack_from(">I", body, 0)[0]
    assert n == size - 4 and body[4:8] == b"@UTF", (n, size)
    a = body[4:]
    acb_edit.check_roundtrip(a)
    H = acb_edit.Utf(a)
    T = {k: acb_edit.Utf(H.get(0, k)) for k in ("CueTable", "CueNameTable", "SequenceTable", "TrackTable",
                                                  "TrackEventTable", "SynthTable", "WaveformTable",
                                                  "WaveformExtensionDataTable")}
    assert not H.get(0, "AwbFile"), "BGM.acb hat schon eingebettete Wellen"
    cn = T["CueNameTable"]
    names = [cn.get(i, "CueName") for i in range(len(cn.rows))]
    assert NEW_NAME not in names, "BGM_adv00 schon vorhanden"
    ci = next(cn.get(i, "CueIndex") for i in range(len(cn.rows)) if cn.get(i, "CueName") == TEMPLATE)
    cue = T["CueTable"]
    cue_ids = [cue.get(i, "CueId") for i in range(len(cue.rows))]
    assert cue.get(ci, "ReferenceType") == 3 and cue.get(ci, "Length") == 0xFFFFFFFF
    si = cue.get(ci, "ReferenceIndex")
    seq = T["SequenceTable"]
    assert seq.get(si, "NumTracks") == 1
    ti = struct.unpack(">H", seq.get(si, "TrackIndex"))[0]
    tr = T["TrackTable"]
    ei = tr.get(ti, "EventIndex")
    te = T["TrackEventTable"]
    cmd = te.get(ei, "Command")
    code, csz, typ, yi = struct.unpack_from(">HBHH", cmd, 0)
    assert code == 0x07d0 and csz == 4 and typ == 2, cmd.hex()
    syn = T["SynthTable"]
    rt, wi = struct.unpack(">HH", syn.get(yi, "ReferenceItems"))
    assert rt == 1
    wt, ext = T["WaveformTable"], T["WaveformExtensionDataTable"]
    assert wt.get(wi, "LoopFlag") == 2 and wt.get(wi, "ExtensionData") != 0xFFFF

    hca, s4w, (ls, le) = s4_track()
    nh = open(NINJAS_HCA, "rb").read()  # v73
    ni = hca_info(nh)
    n_samples = ni["frames"] * 1024 - ni["delay"] - ni["pad"]
    assert ni.get("ciph", 0) == 0 and ni["ch"] == 2 and ni["rate"] == 48000 and ni["loop"][0] <= 2, ni
    assert NINJAS_NAME not in names and PROFIL_NAME not in names and SUCHE_NAME not in names
    pf = open(PROFIL_HCA, "rb").read()  # v82
    pi = hca_info(pf)
    p_samples = pi["frames"] * 1024 - pi["delay"] - pi["pad"]
    assert pi.get("ciph", 0) == 0 and pi["ch"] == 2 and pi["rate"] == 48000 and pi["loop"][0] <= 2, pi
    sf = open(SUCHE_HCA, "rb").read()  # v83
    sj = hca_info(sf)
    s_samples = sj["frames"] * 1024 - sj["delay"] - sj["pad"]
    assert sj.get("ciph", 0) == 0 and sj["ch"] == 2 and sj["rate"] == 48000 and sj["loop"][0] <= 2, sj
    hi = hca_info(hca)
    assert hi.get("ciph", 0) == 0 and hi["ch"] == s4w["NumChannels"] and hi["rate"] == s4w["SamplingRate"], hi
    assert s4w["EncodeType"] == wt.get(wi, "EncodeType") == 2 and s4w["LoopFlag"] == 2, s4w
    assert hi["ch"] == wt.get(wi, "NumChannels") and hi["rate"] == wt.get(wi, "SamplingRate")

    # neue Zeilen (Indizes = jeweils angehaengt)
    new_cue, new_seq = len(cue.rows), len(seq.rows)
    new_tr, new_ev, new_syn, new_w, new_x = len(tr.rows), len(te.rows), len(syn.rows), len(wt.rows), len(ext.rows)
    assert new_cue == new_seq and new_tr == new_ev == new_syn == new_w, (new_cue, new_seq, new_tr, new_ev, new_syn, new_w)
    new_id = max(cue_ids) + 1
    assert seq.get(si, "ControlWorkArea1") == si and syn.get(yi, "ControlWorkArea1") == yi
    for c in ("MemoryAwbId", "Streaming", "StreamAwbPortNo"):
        wt.make_per_row(c)
    tracks = [(NEW_NAME, 0, s4w["NumSamples"], ls, le), (NINJAS_NAME, 1, n_samples, 0, n_samples),  # v73
              (PROFIL_NAME, 2, p_samples, 0, p_samples), (SUCHE_NAME, 3, s_samples, 0, s_samples)]  # v82, v83
    for k, (name, awb_id, nsmp, l0, l1) in enumerate(tracks):
        cue.append_copy(ci, CueId=new_id + k, ReferenceIndex=new_seq + k)
        seq.append_copy(si, TrackIndex=struct.pack(">H", new_tr + k), ControlWorkArea1=new_seq + k,
                        ControlWorkArea2=new_seq + k)
        tr.append_copy(ti, EventIndex=new_ev + k)
        te.append_copy(ei, Command=cmd[:5] + struct.pack(">H", new_syn + k) + cmd[7:])
        syn.append_copy(yi, ReferenceItems=struct.pack(">HH", 1, new_w + k), ControlWorkArea1=new_syn + k,
                        ControlWorkArea2=new_syn + k)
        ext.append_copy(wt.get(wi, "ExtensionData"), LoopStart=l0, LoopEnd=l1)
        wt.append_copy(wi, MemoryAwbId=awb_id, Streaming=0, NumSamples=nsmp, ExtensionData=new_x + k,
                       StreamAwbPortNo=0xFFFF, StreamAwbId=0xFFFF)
        cur = [cn.get(i, "CueName") for i in range(len(cn.rows))]
        at = sum(1 for nm in cur if nm.encode() < name.encode())  # Namensliste ist bytegenau sortiert
        cn.insert_row(at, 0, CueName=name, CueIndex=new_cue + k)
    for k, t in T.items():
        H.set(0, k, t.build())
    H.set(0, "AwbFile", acb_edit.afs2_build([(0, hca), (1, nh), (2, pf), (3, sf)]))
    H.relayout()
    new_acb = H.build()

    # Probe: neu einlesen, Kette des neuen Stuecks wie TEMPLATE, alte Stuecke unveraendert
    _, rows = acb.utf(new_acb)
    h2 = rows[0]
    _, r_old = acb.utf(a)
    o = r_old[0]
    for k in ("CueTable", "SequenceTable", "TrackTable", "TrackEventTable", "SynthTable", "WaveformTable",
              "WaveformExtensionDataTable"):
        old, new = acb.sub(o[k]), acb.sub(h2[k])
        assert new[:len(old)] == old, k
        assert len(new) == len(old) + len(tracks), k
    assert sorted(acb.sub(h2["CueNameTable"]), key=lambda r: r["CueName"].encode()) == acb.sub(h2["CueNameTable"])
    for k, v in o.items():
        if k not in T and k not in ("AwbFile",):
            assert h2[k] == v, k
    c2 = acb.sub(h2["CueTable"])[new_cue]
    s2 = acb.sub(h2["SequenceTable"])[c2["ReferenceIndex"]]
    t2 = acb.sub(h2["TrackTable"])[struct.unpack(">H", s2["TrackIndex"])[0]]
    e2 = acb.sub(h2["TrackEventTable"])[t2["EventIndex"]]["Command"]
    y2 = acb.sub(h2["SynthTable"])[struct.unpack_from(">H", e2, 5)[0]]
    w2 = acb.sub(h2["WaveformTable"])[struct.unpack(">H", y2["ReferenceItems"][2:])[0]]
    x2 = acb.sub(h2["WaveformExtensionDataTable"])[w2["ExtensionData"]]
    info, ents = acb.afs2_read(h2["AwbFile"])
    assert c2["CueId"] == new_id and w2["MemoryAwbId"] == 0 and w2["Streaming"] == 0 and ents == [(0, hca), (1, nh), (2, pf), (3, sf)], (c2, w2)
    assert (x2["LoopStart"], x2["LoopEnd"]) == (ls, le) and w2["NumSamples"] == s4w["NumSamples"]
    c3 = acb.sub(h2["CueTable"])[new_cue + 1]  # v73 Ninjas-Stueck
    s3 = acb.sub(h2["SequenceTable"])[c3["ReferenceIndex"]]
    t3 = acb.sub(h2["TrackTable"])[struct.unpack(">H", s3["TrackIndex"])[0]]
    e3 = acb.sub(h2["TrackEventTable"])[t3["EventIndex"]]["Command"]
    y3 = acb.sub(h2["SynthTable"])[struct.unpack_from(">H", e3, 5)[0]]
    w3 = acb.sub(h2["WaveformTable"])[struct.unpack(">H", y3["ReferenceItems"][2:])[0]]
    x3 = acb.sub(h2["WaveformExtensionDataTable"])[w3["ExtensionData"]]
    assert c3["CueId"] == new_id + 1 and w3["MemoryAwbId"] == 1 and w3["Streaming"] == 0 and w3["NumSamples"] == n_samples
    assert (x3["LoopStart"], x3["LoopEnd"]) == (0, n_samples)
    c4 = acb.sub(h2["CueTable"])[new_cue + 2]  # v82 Online-Profil-Stueck
    s4_ = acb.sub(h2["SequenceTable"])[c4["ReferenceIndex"]]
    t4 = acb.sub(h2["TrackTable"])[struct.unpack(">H", s4_["TrackIndex"])[0]]
    e4 = acb.sub(h2["TrackEventTable"])[t4["EventIndex"]]["Command"]
    y4 = acb.sub(h2["SynthTable"])[struct.unpack_from(">H", e4, 5)[0]]
    w4 = acb.sub(h2["WaveformTable"])[struct.unpack(">H", y4["ReferenceItems"][2:])[0]]
    x4 = acb.sub(h2["WaveformExtensionDataTable"])[w4["ExtensionData"]]
    assert c4["CueId"] == new_id + 2 and w4["MemoryAwbId"] == 2 and w4["Streaming"] == 0 and w4["NumSamples"] == p_samples
    assert (x4["LoopStart"], x4["LoopEnd"]) == (0, p_samples)
    cnt = {r["CueName"]: r["CueIndex"] for r in acb.sub(h2["CueNameTable"])}
    assert cnt[NEW_NAME] == new_cue and cnt[NINJAS_NAME] == new_cue + 1 and cnt[PROFIL_NAME] == new_cue + 2
    assert cnt[SUCHE_NAME] == new_cue + 3  # v83
    c5 = acb.sub(h2["CueTable"])[new_cue + 3]
    s5 = acb.sub(h2["SequenceTable"])[c5["ReferenceIndex"]]
    t5 = acb.sub(h2["TrackTable"])[struct.unpack(">H", s5["TrackIndex"])[0]]
    e5 = acb.sub(h2["TrackEventTable"])[t5["EventIndex"]]["Command"]
    y5 = acb.sub(h2["SynthTable"])[struct.unpack_from(">H", e5, 5)[0]]
    w5 = acb.sub(h2["WaveformTable"])[struct.unpack(">H", y5["ReferenceItems"][2:])[0]]
    x5 = acb.sub(h2["WaveformExtensionDataTable"])[w5["ExtensionData"]]
    assert c5["CueId"] == new_id + 3 and w5["MemoryAwbId"] == 3 and w5["Streaming"] == 0 and w5["NumSamples"] == s_samples
    assert (x5["LoopStart"], x5["LoopEnd"]) == (0, s_samples)
    assert acb.sub(h2["StreamAwbHash"]) == acb.sub(o["StreamAwbHash"])
    old_w = acb.sub(o["WaveformTable"])
    assert all(r["Streaming"] == 1 and r["MemoryAwbId"] == 0xFFFF for r in acb.sub(h2["WaveformTable"])[:len(old_w)])
    acb_edit.check_roundtrip(new_acb)

    # in die xfbin zurueck (Nub-Inhalt = u32 Laenge + ACB)
    payload = struct.pack(">I", len(new_acb)) + new_acb
    raw = bytearray(pg["raw"])
    start = pos - pg["chunks"][0][3]
    assert raw[start + 12:start + 12 + size] == body
    hdr = bytearray(raw[start:start + 12])
    struct.pack_into(">I", hdr, 0, len(payload))
    pg["raw"] = bytes(raw[:start] + hdr + payload + raw[start + 12 + size:])
    out = x.serialize()
    y = Xfbin.parse(out)
    _pg, p2, s2_ = _nub(y, out)
    assert out[p2 + 12 + 4:p2 + 12 + s2_] == new_acb
    log("  BGM: %s (Storm 4 %s, %.1f s, Schleife %.1f-%.1f s, %d Byte HCA eingebettet) = Cue %d in %s (%d -> %d Byte)"
        % (NEW_NAME, S4_CUE, s4w["NumSamples"] / s4w["SamplingRate"], ls / s4w["SamplingRate"],
           le / s4w["SamplingRate"], len(hca), new_id, BGM_REL, len(orig_xfbin), len(out)))
    log("  BGM: %s (mp3 Nutzer, %.1f s, Schleife ganz, %d Byte HCA eingebettet) = Cue %d" % (
        NINJAS_NAME, n_samples / 48000, len(nh), new_id + 1))
    log("  BGM: %s (Track 79.mp3 Nutzer, %.1f s, Schleife ganz, %d Byte HCA eingebettet) = Cue %d" % (
        PROFIL_NAME, p_samples / 48000, len(pf), new_id + 2))
    log("  BGM: %s (Track 03.mp3 Nutzer, %.1f s, Schleife ganz, %d Byte HCA eingebettet) = Cue %d" % (
        SUCHE_NAME, s_samples / 48000, len(sf), new_id + 3))
    return out, new_id


def orig_bgm():
    from cpk_build import CpkBuilder
    p = os.path.join(GAME, "data", "launch", "sound.cpk")
    b = CpkBuilder(p + ".orig" if os.path.exists(p + ".orig") else p)
    d = b.get(BGM_REL)
    b.close()
    return d


if __name__ == "__main__":
    out, cid = build(orig_bgm())
    dst = os.path.join(HERE, "..", "build", BGM_REL)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    open(dst, "wb").write(out)
    print("ok", dst, len(out), "Cue", cid)
