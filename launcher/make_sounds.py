"""Menue-Toene aus Connections (sound.cpk.orig -> data/sound/Se/common.xfbin, ACB mit eingebetteter AWB) als WAV
nach launcher/assets/se_<name>.wav. Kette: Cue -> Sequence -> Track -> TrackEvent (0x07d0 Synth) -> Synth ->
Waveform -> AWB-Eintrag (HCA) -> VGAudioCli -> WAV.
"""
import os
import struct
import subprocess
import sys
import tempfile

T = r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools"
sys.path.insert(0, T)
import acb  # noqa: E402
from cpk_build import CpkBuilder  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.environ.get("NH_SE_OUT") or os.path.join(HERE, "assets")
SND = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\launch\sound.cpk"
VGA = os.path.join(T, "vgaudio", "VGAudioCli.exe")
# move = Cursor/Navigation (Nutzer 14.12.: modeSlct klang falsch -> S_menu_slct = CCD_SE_ID_MENU_SELECT)
CUES = {"move": "S_menu_slct", "ok": "S_menu_modeFix", "slct": "S_menu_slct", "fix": "S_menu_fix",
        "cancel": "S_menu_cancel", "window": "S_menu_window", "err": "S_menu_err"}


def commands(blob):
    p = 0
    while p + 3 <= len(blob):
        code, size = struct.unpack_from(">HB", blob, p)
        yield code, blob[p + 3:p + 3 + size]
        p += 3 + size


def main():
    global CUES
    if len(sys.argv) > 1:
        CUES = {a.replace("S_", ""): a for a in sys.argv[1:]}
    src = SND + ".orig" if os.path.exists(SND + ".orig") else SND
    c = CpkBuilder(src)
    d = c.get("data/sound/Se/common.xfbin")
    c.close()
    i = d.find(b"@UTF")
    h = acb.utf(d, i)[1][0]
    sub = {k: acb.sub(h[k]) for k in ("CueNameTable", "CueTable", "SequenceTable", "TrackTable", "SynthTable",
                                      "WaveformTable")}
    events = acb.sub(h.get("TrackEventTable")) or acb.sub(h.get("CommandTable"))
    _info, ents = acb.afs2_read(h["AwbFile"])
    awb = dict(ents)
    names = {r["CueName"]: r["CueIndex"] for r in sub["CueNameTable"]}
    tmp = tempfile.mkdtemp()
    for key, cue_name in CUES.items():
        cue = sub["CueTable"][names[cue_name]]
        assert cue["ReferenceType"] == 3, (cue_name, cue["ReferenceType"])
        seq = sub["SequenceTable"][cue["ReferenceIndex"]]
        tracks = struct.unpack(f">{seq['NumTracks']}H", seq["TrackIndex"])
        wave = None
        for ti in tracks:
            ev = events[sub["TrackTable"][ti]["EventIndex"]]["Command"]
            for code, arg in commands(ev):
                if code == 0x07d0 and len(arg) >= 4:
                    typ, si = struct.unpack_from(">HH", arg, 0)
                    if typ != 2:
                        continue
                    items = sub["SynthTable"][si]["ReferenceItems"]
                    rt, wi = struct.unpack_from(">HH", items, 0)
                    if rt == 1:
                        wave = sub["WaveformTable"][wi]
                        break
            if wave:
                break
        assert wave, cue_name
        wid = wave.get("MemoryAwbId", wave.get("Id"))
        hca = awb[wid]
        hp = os.path.join(tmp, key + ".hca")
        open(hp, "wb").write(hca)
        out = os.path.join(OUT, f"se_{key}.wav")
        r = subprocess.run([VGA, "-i", hp, "-o", out], capture_output=True, text=True)
        print(f"{key:7s} {cue_name:18s} Welle {wid:3d}  {len(hca)} Bytes HCA -> {os.path.getsize(out) if os.path.exists(out) else 'FEHLER'}"
              f" {r.stdout.strip()[-60:]} {r.stderr.strip()[-120:]}")


if __name__ == "__main__":
    main()
