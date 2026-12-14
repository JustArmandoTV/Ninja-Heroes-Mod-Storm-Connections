"""Erzeugt launcher/assets aus echten Connections-Inhalten (Original-Archive *.orig) + Ninja-Heroes-Logo + Nutzer-Lied.

  Hintergruende: Titel-Keyarts (ui/flash/OTHER/gametitle_*), Menue-Leiste + Pfeil (modesel_IA / modesel_I5),
  Blitze (gametitle_brt1 I14/I17). Logo: ../logo/out/tex_final.png. Lied: Downloads/04. Game Installation.mp3
Aufruf: .venv/Scripts/python.exe make_assets.py
"""
import io
import os
import shutil
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")
from cpk_build import CpkBuilder  # noqa: E402

LAUNCH = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\launch"
OUT = os.path.join(HERE, "assets")
MP3 = os.path.join(os.path.expanduser("~"), "Downloads", "04. Game Installation.mp3")
W, H = 1280, 720
O = "data/ui/flash/OTHER/"
BGS = ["gametitle_e3/gametitle_e3_I1", "gametitle_brt1/gametitle_I11", "gametitle_je/gametitle_je_I1",
       "gametitle_brt2/gametitle_I1D"]  # Titel-Keyarts (Storm 4 / Boruto)


def dds(cpk, rel):
    d = cpk.get(O + rel + ".xfbin")
    im = Image.open(io.BytesIO(d[d.find(b"DDS "):]))
    im.load()
    return im.convert("RGBA")


def main():
    os.makedirs(OUT, exist_ok=True)
    src = os.path.join(LAUNCH, "data3.cpk.orig")
    if not os.path.exists(src):
        src = os.path.join(LAUNCH, "data3.cpk")
    cpk = CpkBuilder(src)
    for i, rel in enumerate(BGS):
        im = dds(cpk, rel)
        im = im.crop(im.split()[3].getbbox() or (0, 0, 1920, 1080)).crop((0, 0, 1920, 1080))
        im.convert("RGB").resize((W, H), Image.LANCZOS).save(os.path.join(OUT, f"bg_{i}.jpg"), quality=93)
    ia = dds(cpk, "modesel/modesel_IA")
    ia.crop((7, 8, 858, 109)).save(os.path.join(OUT, "bar.png"))
    arrow = dds(cpk, "modesel/modesel_I5")
    arrow = arrow.crop(arrow.split()[3].getbbox()).rotate(-90, expand=True)
    arrow = arrow.crop((0, 0, arrow.width, 82))  # darunter liegen fremde Kleinteile der Textur
    arrow = arrow.crop(arrow.split()[3].getbbox())
    arrow.save(os.path.join(OUT, "arrow.png"))
    for k, rel in enumerate(["gametitle_brt1/gametitle_I14", "gametitle_brt1/gametitle_I17"]):
        b = dds(cpk, rel)
        b.crop(b.split()[3].getbbox()).save(os.path.join(OUT, f"bolt_{k}.png"))
    # Ladebildschirm (load_cmn: Landschaft I5, Prozent I6, Nebel xcmn_eff_fog1, Zahlen num_l, Tipp-Leiste)
    bg = dds(cpk, "load_cmn/load_cmn_I5").crop((0, 0, 1920, 1080)).convert("RGB")
    bg.resize((W, H), Image.LANCZOS).save(os.path.join(OUT, "load_bg.jpg"), quality=93)
    pct = dds(cpk, "load_cmn/load_cmn_I6")
    pct.crop(pct.split()[3].getbbox()).save(os.path.join(OUT, "load_pct.png"))
    fog = dds(cpk, "xcmn_eff_c/xcmn_eff_fog1_I1")
    fog = fog.crop((0, 0, 440, 512))
    fog.crop(fog.split()[3].getbbox()).save(os.path.join(OUT, "load_fog.png"))
    bar = dds(cpk, "load_contents/load_contents_I1")
    bar.crop(bar.split()[3].getbbox()).save(os.path.join(OUT, "load_bar.png"))
    num = dds(cpk, "num_l/num_l_I3")
    rows = [(5, 218), (233, 445)]
    cols = [[(9, 157), (200, 320), (356, 505), (526, 683), (703, 849)],
            [(7, 160), (181, 336), (358, 506), (528, 680), (701, 849)]]
    for r, digits in enumerate(["51346", "27890"]):  # goldene Ziffern im Atlas
        for k, ch in enumerate(digits):
            x0, x1 = cols[r][k]
            num.crop((x0 - 4, rows[r][0] - 4, x1 + 4, rows[r][1] + 4)).save(os.path.join(OUT, f"num_{ch}.png"))
    cpk.close()
    logo = Image.open(os.path.join(PROJ, "logo", "out", "tex_final.png")).convert("RGBA")
    logo = logo.crop(logo.split()[3].getbbox())
    logo.save(os.path.join(OUT, "logo.png"))
    # Symbol: "Ninja"-Teil des Logos quadratisch
    sq = Image.new("RGBA", (512, 512), (0, 0, 0, 0))
    part = logo.crop((0, 0, int(logo.width * 0.42), int(logo.height * 0.55)))
    part.thumbnail((500, 500), Image.LANCZOS)
    sq.alpha_composite(part, ((512 - part.width) // 2, (512 - part.height) // 2))
    sq.save(os.path.join(OUT, "nh.ico"), sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
    shutil.copyfile(MP3, os.path.join(OUT, "bgm.mp3"))
    shutil.copyfile(os.path.join(PROJ, "tools", "mp3wav.exe"), os.path.join(OUT, "mp3wav.exe"))
    print("ok:", sorted(os.listdir(OUT)))


if __name__ == "__main__":
    main()
