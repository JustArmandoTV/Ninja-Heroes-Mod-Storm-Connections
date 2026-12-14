"""Ninja-Heroes-Launcher: Aussehen (randloses Fenster, echte Connections-Bilder, Musik).

Bilder aus make_assets.py: Titel-Keyarts (Ueberblendung), goldene Menue-Leiste + Pfeil aus dem Connections-Hauptmenue,
Blitze aus dem Boruto-Titelbild, Ninja-Heroes-Logo. Lied: assets/bgm.mp3 (vom Nutzer).
"""
import ctypes
import os
import random
import sys
import tkinter as tk

from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageFont, ImageTk

BASE_W, BASE_H = 1280, 720
GOLD = "#ffcf6a"
ORANGE = "#ff8a1c"


def asset(name):
    base = getattr(sys, "_MEIPASS", os.path.dirname(os.path.abspath(__file__)))
    return os.path.join(base, "assets", name)


FAMILY = "Segoe UI"  # wird zu "NH Storm" (Spielschrift), sobald register_font() klappt


def register_font():
    """Spielschrift (FOT-Matisse aus Connections, make_font.py) nur fuer diesen Prozess anmelden."""
    global FAMILY
    p = asset("nh_font.ttf")
    try:
        if os.path.isfile(p) and ctypes.windll.gdi32.AddFontResourceExW(p, 0x10, 0):
            FAMILY = "NH Storm"
    except (AttributeError, OSError):
        pass
    return FAMILY


def font(size):
    if os.path.isfile(asset("nh_font.ttf")):
        return ImageFont.truetype(asset("nh_font.ttf"), size)
    for f in ("seguibl.ttf", "segoeuib.ttf", "arialbd.ttf"):
        p = os.path.join(os.environ.get("WINDIR", r"C:\Windows"), "Fonts", f)
        if os.path.isfile(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


SFX = {}


def load_sfx():
    for k in ("move", "ok", "slct", "fix", "cancel", "window", "err"):
        p = asset(f"se_{k}.wav")
        if os.path.isfile(p):
            SFX[k] = p


def play_se(key):
    """Menue-Ton aus Connections (S_menu_*), asynchron; laeuft neben der Musik."""
    p = SFX.get(key)
    if not p:
        return
    try:
        import winsound
        winsound.PlaySound(p, winsound.SND_FILENAME | winsound.SND_ASYNC | winsound.SND_NODEFAULT)
    except (ImportError, RuntimeError):
        pass


class Music:
    """Lied in Endlosschleife ueber Windows-MCI. Erst MP3 direkt (mpegvideo, mit Lautstaerke); geht das nicht, wird
    das MP3 einmal per Media Foundation (assets/mp3wav.exe) in WAV umgewandelt und als waveaudio gespielt
    (Lautstaerke dann ueber waveOutSetVolume, Schleife per Abfrage)."""

    def __init__(self, path, cache_dir, root):
        self.ok = False
        self.vol = 0
        self.on = True
        self.kind = ""
        self.root = root
        self.playing = False
        self.path, self.cache_dir = path, cache_dir
        try:
            self._mci = ctypes.windll.winmm.mciSendStringW
        except (AttributeError, OSError):
            return
        if os.path.isfile(path) and self.cmd(f'open "{path}" type mpegvideo alias nhbgm') == 0:
            self.ok, self.kind = True, "mp3"

    def cmd(self, s, out=None):
        buf = ctypes.create_unicode_buffer(128)
        r = self._mci(s, buf, 127, 0)
        if out is not None:
            out.append(buf.value)
        return r

    def _open_wav(self):
        import subprocess
        wav = os.path.join(self.cache_dir, "bgm.wav")
        stamp = wav + ".src"
        sig = f"{os.path.getsize(self.path)}:{int(os.path.getmtime(self.path))}"
        try:
            ok = os.path.isfile(wav) and open(stamp, encoding="utf-8").read() == sig
        except OSError:
            ok = False
        if not ok:
            r = subprocess.run([asset("mp3wav.exe"), self.path, wav], capture_output=True, timeout=60,
                               creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            if r.returncode != 0 or not os.path.isfile(wav):
                return False
            with open(stamp, "w", encoding="utf-8") as f:
                f.write(sig)
        if self.cmd(f'open "{wav}" type waveaudio alias nhbgm') == 0:
            self.ok, self.kind = True, "wav"
            return True
        return False

    def play(self):
        if not self.on:
            return
        if not self.ok and self.kind == "" and os.path.isfile(self.path):
            self.kind = "try"
            try:
                self._open_wav()
            except (OSError, ValueError):
                pass
        if not self.ok:
            return
        self.set_volume(0)
        self.playing = True
        if self.kind == "mp3":
            self.cmd("play nhbgm from 0 repeat")
        else:
            self.cmd("play nhbgm from 0")
            self.root.after(500, self._loop)

    def _loop(self):
        if not self.ok or not self.playing or self.kind != "wav":
            return
        out = []
        if self.cmd("status nhbgm mode", out) == 0 and out and out[0] == "stopped":
            self.cmd("play nhbgm from 0")
        self.root.after(500, self._loop)

    def set_volume(self, v):
        if not self.ok:
            return
        self.vol = max(0, min(1000, int(v)))
        if self.kind == "mp3":
            self.cmd(f"setaudio nhbgm volume to {self.vol}")
        else:
            x = int(self.vol * 0xFFFF / 1000)
            ctypes.windll.winmm.waveOutSetVolume(None, x | (x << 16))

    def stop(self):
        self.playing = False
        if self.ok:
            self.cmd("stop nhbgm")

    def close(self):
        self.playing = False
        if self.ok:
            self.cmd("close nhbgm")
            self.ok = False


class Stage:
    """Zeichnet alles auf eine Leinwand; Knoepfe: key -> (Text, Befehl)."""

    def __init__(self, root, buttons, title="Ninja Heroes", cache_dir="."):
        self.root = root
        register_font()
        load_sfx()
        sw, sh = root.winfo_screenwidth(), root.winfo_screenheight()
        self.s = s = min(1.0, sw * 0.86 / BASE_W, sh * 0.86 / BASE_H)
        self.W, self.H = int(BASE_W * s), int(BASE_H * s)
        root.title(title)
        root.geometry(f"{self.W}x{self.H}+{(sw - self.W) // 2}+{(sh - self.H) // 2}")
        root.configure(bg="black")
        try:
            root.iconbitmap(default=asset("nh.ico"))
        except tk.TclError:
            pass
        self.c = c = tk.Canvas(root, width=self.W, height=self.H, highlightthickness=0, bd=0, bg="black")
        c.pack(fill="both", expand=True)

        # Hintergruende mit Abdunklung links/unten
        shade = self._shade()
        self.bgs = []
        i = 0
        while os.path.isfile(asset(f"bg_{i}.jpg")):
            im = Image.open(asset(f"bg_{i}.jpg")).convert("RGBA").resize((self.W, self.H), Image.LANCZOS)
            im.alpha_composite(shade)
            self.bgs.append(im.convert("RGB"))
            i += 1
        if not self.bgs:
            self.bgs = [Image.new("RGB", (self.W, self.H), (20, 20, 28))]
        self.bg_i = 0
        self.cur = self.bgs[0]
        self.bg_tk = ImageTk.PhotoImage(self.cur)
        c.create_image(0, 0, anchor="nw", image=self.bg_tk, tags="bg")

        # Blitze
        self.bolts = []
        for k in range(2):
            p = asset(f"bolt_{k}.png")
            if os.path.isfile(p):
                b = Image.open(p).convert("RGBA")
                h = int(self.H * random.uniform(0.75, 0.95))
                b = b.resize((max(1, int(b.width * h / b.height)), h), Image.LANCZOS)
                glow = b.filter(ImageFilter.GaussianBlur(10 * s))
                full = Image.new("RGBA", b.size)
                full.alpha_composite(glow)
                full.alpha_composite(glow)
                full.alpha_composite(b)
                self.bolts.append([ImageTk.PhotoImage(self._fade(full, a)) for a in (1.0, 0.7, 0.4, 0.15)])
        self.bolt_item = c.create_image(0, 0, anchor="nw", state="hidden", tags="bolt")

        # Logo
        logo = Image.open(asset("logo.png")).convert("RGBA")
        lw = int(self.W * 0.40)
        logo = logo.resize((lw, int(logo.height * lw / logo.width)), Image.LANCZOS)
        shadow = Image.new("RGBA", (logo.width + 40, logo.height + 40))
        sh_a = logo.split()[3].point(lambda v: v * 0.8)
        blk = Image.new("RGBA", logo.size, (0, 0, 0, 255))
        blk.putalpha(sh_a)
        shadow.alpha_composite(blk, (26, 28))
        shadow = shadow.filter(ImageFilter.GaussianBlur(9 * s))
        shadow.alpha_composite(logo, (20, 20))
        self.logo_tk = ImageTk.PhotoImage(shadow)
        c.create_image(int(28 * s) - 20, int(22 * s) - 20, anchor="nw", image=self.logo_tk, tags="logo")
        self.logo_h = logo.height

        # Menue: goldene Connections-Leisten
        bar = Image.open(asset("bar.png")).convert("RGBA")
        bw = int(470 * s)
        self.bar = bar.resize((bw, int(bar.height * bw / bar.width)), Image.LANCZOS)
        arrow = Image.open(asset("arrow.png")).convert("RGBA")
        ah = int(self.bar.height * 0.78)
        self.arrow_tk = ImageTk.PhotoImage(arrow.resize((int(arrow.width * ah / arrow.height), ah), Image.LANCZOS))
        self.font_btn = font(int(27 * s))
        self.btn = {}
        self.hover = None
        self.arrow_item = None
        x0, y0 = int(70 * s), int(22 * s) + self.logo_h + int(36 * s)
        gap = int(self.bar.height * 1.08)
        for n, (key, text, cmd) in enumerate(buttons):
            y = y0 + n * gap
            item = c.create_image(x0, y, anchor="nw", tags=("btn", key))
            self.btn[key] = {"text": text, "cmd": cmd, "item": item, "x": x0, "y": y, "on": True, "img": {}}
            self._render(key)
            c.tag_bind(key, "<Enter>", lambda e, k=key: self._enter(k))
            c.tag_bind(key, "<Leave>", lambda e, k=key: self._leave(k))
            c.tag_bind(key, "<Button-1>", lambda e, k=key: self._click(k))
        self.arrow_item = c.create_image(0, 0, anchor="e", image=self.arrow_tk, state="hidden")
        self.order = [k for k, _t, _c in buttons]
        root.bind("<Up>", lambda e: self._key_move(-1))
        root.bind("<Down>", lambda e: self._key_move(1))
        root.bind("<Return>", lambda e: self.hover and self._click(self.hover))
        root.bind("<Escape>", lambda e: play_se("cancel"))

        # Status unten
        pad = int(70 * s)
        by = self.H - int(92 * s)
        self.f_status = (FAMILY, max(9, int(14 * s)))
        self.f_small = (FAMILY, max(8, int(10 * s)))
        self.st_sh = c.create_text(pad + 2, by + 2, anchor="sw", text="", fill="black", font=self.f_status,
                                   width=self.W - 2 * pad)
        self.st = c.create_text(pad, by, anchor="sw", text="", fill="white", font=self.f_status, width=self.W - 2 * pad)
        py = by + int(14 * s)
        ph = max(6, int(10 * s))
        self.pbox = (pad, py, self.W - pad, py + ph)
        c.create_rectangle(*self.pbox, fill="#101016", outline="#4a3a20")
        self.pfill = c.create_rectangle(pad + 1, py + 1, pad + 1, py + ph - 1, fill=ORANGE, outline="")
        self.pshine = c.create_rectangle(pad + 1, py + 1, pad + 1, py + ph // 2, fill="#ffc070", outline="")
        c.itemconfig(self.pfill, state="hidden")
        c.itemconfig(self.pshine, state="hidden")
        self.ptext = c.create_text(pad, py + ph + int(8 * s), anchor="nw", text="", fill="#b8b0a0", font=self.f_small)
        self.ver = c.create_text(self.W - pad, py + ph + int(8 * s), anchor="ne", text="", fill="#8c8478",
                                 font=self.f_small)

        # Fenster-Knoepfe oben rechts
        f_top = ("Segoe UI Symbol", max(10, int(15 * s)), "bold")
        self.top = {}
        for n, (key, sym) in enumerate((("close", "\u2715"), ("min", "\u2014"), ("music", "\u266b"))):
            x = self.W - int((26 + n * 44) * s)
            t = c.create_text(x, int(24 * s), text=sym, fill="#e8e0d0", font=f_top, tags=("top", "top_" + key))
            self.top[key] = t
            c.tag_bind("top_" + key, "<Enter>", lambda e, t=t: c.itemconfig(t, fill=GOLD))
            c.tag_bind("top_" + key, "<Leave>", lambda e, t=t, k=key: c.itemconfig(t, fill=self._top_color(k)))
        self.music = Music(asset("bgm.mp3"), cache_dir, root)
        self.on_close = None
        c.tag_bind("top_close", "<Button-1>", lambda e: (play_se("cancel"), self.on_close and self.on_close()))
        c.tag_bind("top_min", "<Button-1>", lambda e: (play_se("slct"), self.minimize()))
        c.tag_bind("top_music", "<Button-1>", lambda e: (play_se("slct"), self.toggle_music()))

        # Fenster ziehen
        for tag in ("bg", "logo", "bolt"):
            c.tag_bind(tag, "<ButtonPress-1>", self._drag_start)
            c.tag_bind(tag, "<B1-Motion>", self._drag)
        root.bind("<Map>", self._on_map)
        self._init_loading()
        self._borderless()
        self._fade_step = None
        root.after(9000, self._next_bg)
        root.after(2500, self._lightning)

    # ---------------------------------------------------------------- Ladebildschirm (Connections load_cmn)
    def _init_loading(self):
        s, c = self.s, self.c
        self.loading = False
        self.load_pct = -1
        p = asset("load_bg.jpg")
        self.load_bg = Image.open(p).convert("RGB").resize((self.W, self.H), Image.LANCZOS) if os.path.isfile(p) \
            else Image.new("RGB", (self.W, self.H), (230, 220, 200))
        self.load_tk = ImageTk.PhotoImage(self.load_bg)
        self.load_item = c.create_image(0, 0, anchor="nw", image=self.load_tk, state="hidden", tags="load")
        self.fogs = []
        if os.path.isfile(asset("load_fog.png")):
            fog = Image.open(asset("load_fog.png")).convert("RGBA")
            for k, (sc, al, y, sp) in enumerate(((1.5, 0.55, 0.42, 0.35), (1.1, 0.45, 0.55, 0.6),
                                                  (1.9, 0.35, 0.30, 0.22), (1.3, 0.5, 0.62, 0.45))):
                f = fog.resize((int(fog.width * sc * s), int(fog.height * sc * s)), Image.LANCZOS)
                tkf = ImageTk.PhotoImage(self._fade(f, al))
                x = random.uniform(-f.width, self.W)
                it = c.create_image(x, int(self.H * y), anchor="w", image=tkf, state="hidden", tags="load")
                self.fogs.append([it, tkf, x, sp * s, f.width])
        self.digits = {}
        for ch in "0123456789":
            if os.path.isfile(asset(f"num_{ch}.png")):
                self.digits[ch] = Image.open(asset(f"num_{ch}.png")).convert("RGBA")
        self.pct_img = Image.open(asset("load_pct.png")).convert("RGBA") if os.path.isfile(asset("load_pct.png")) else None
        self.num_item = c.create_image(self.W - int(60 * s), self.H - int(40 * s), anchor="se", state="hidden",
                                       tags="load")
        if os.path.isfile(asset("load_bar.png")):
            lb = Image.open(asset("load_bar.png")).convert("RGBA")
            lb = lb.resize((int(self.W * 0.62), int(lb.height * self.W * 0.62 / lb.width)), Image.LANCZOS)
            self.lbar_tk = ImageTk.PhotoImage(self._fade(lb, 0.85))
            c.create_image(int(20 * s), self.H - int(40 * s), anchor="w", image=self.lbar_tk, state="hidden",
                           tags="load")
        f_load = (FAMILY, max(10, int(17 * s)))
        self.load_text = c.create_text(int(70 * s), self.H - int(50 * s), anchor="w", text="", fill="white",
                                       font=f_load, state="hidden", tags="load")
        self.load_sub = c.create_text(int(70 * s), self.H - int(24 * s), anchor="w", text="", fill="#e8dcc0",
                                      font=(FAMILY, max(8, int(10 * s))), state="hidden", tags="load")
        self.load_title = c.create_text(int(60 * s), int(50 * s), anchor="w", text="", fill="#5a3c14",
                                        font=(FAMILY, max(14, int(30 * s))), state="hidden", tags="load")

    def _num_image(self, pct):
        if not self.digits:
            return None
        h = int(120 * self.s)
        parts = []
        for ch in str(pct):
            d = self.digits[ch]
            parts.append(d.resize((max(1, int(d.width * h / d.height)), h), Image.LANCZOS))
        p = None
        if self.pct_img is not None:
            ph = int(h * 0.42)
            p = self.pct_img.resize((max(1, int(self.pct_img.width * ph / self.pct_img.height)), ph), Image.LANCZOS)
        ov = int(h * 0.16)
        w = sum(x.width for x in parts) - ov * (len(parts) - 1) + (p.width + 4 if p else 0)
        out = Image.new("RGBA", (max(1, w), h))
        x = 0
        for d in parts:
            out.alpha_composite(d, (x, 0))
            x += d.width - ov
        if p:
            out.alpha_composite(p, (x + ov + 4, h - p.height - int(h * 0.08)))
        return out

    def show_loading(self, title):
        if self.loading:
            self.c.itemconfig(self.load_title, text=title)
            return
        self.loading = True
        self.load_pct = -1
        self.hover = None
        self.c.itemconfig(self.arrow_item, state="hidden")
        self.c.itemconfig(self.load_title, text=title)
        self.c.itemconfig(self.load_text, text=title)
        self.c.itemconfig(self.load_sub, text="")
        self.c.itemconfig(self.num_item, state="hidden")
        self.load_tk.paste(self.cur)
        self.c.itemconfig("load", state="normal")
        self.c.itemconfig(self.num_item, state="hidden")
        self.c.tag_raise("load")
        self.c.tag_raise("top")
        self._load_fade(0, self.cur, self.load_bg)
        self._fog_tick()

    def _load_fade(self, n, a, b, steps=14, after=None):
        n += 1
        self.load_tk.paste(Image.blend(a, b, n / steps))
        if n < steps:
            self.root.after(25, self._load_fade, n, a, b, steps, after)
        elif after:
            after()

    def _fog_tick(self):
        if not self.loading:
            return
        for f in self.fogs:
            f[2] += f[3]
            if f[2] > self.W:
                f[2] = -f[4]
            self.c.coords(f[0], f[2], self.c.coords(f[0])[1])
        self.root.after(33, self._fog_tick)

    def loading_progress(self, frac, text=""):
        if not self.loading:
            return
        pct = max(0, min(100, int(frac * 100)))
        if pct != self.load_pct:
            self.load_pct = pct
            im = self._num_image(pct)
            if im is not None:
                self.num_tk = ImageTk.PhotoImage(im)
                self.c.itemconfig(self.num_item, image=self.num_tk, state="normal")
        if text:
            self.c.itemconfig(self.load_sub, text=text)

    def loading_status(self, text):
        if self.loading:
            self.c.itemconfig(self.load_text, text=text)

    def hide_loading(self):
        if not self.loading:
            return

        def done():
            self.loading = False
            self.c.itemconfig("load", state="hidden")
        self.c.itemconfig(self.num_item, state="hidden")
        for it in (self.load_text, self.load_sub, self.load_title):
            self.c.itemconfig(it, state="hidden")
        for f in self.fogs:
            self.c.itemconfig(f[0], state="hidden")
        self._load_fade(0, self.load_bg, self.cur, 12, done)

    # ---------------------------------------------------------------- Bildhilfen
    def _shade(self):
        sh = Image.new("RGBA", (self.W, self.H))
        d = ImageDraw.Draw(sh)
        for x in range(self.W):  # links dunkel fuer Logo/Menue
            a = int(225 * max(0.0, 1 - x / (self.W * 0.62)) ** 1.3)
            d.line([(x, 0), (x, self.H)], fill=(0, 0, 0, a))
        band = Image.new("RGBA", (self.W, self.H))
        d = ImageDraw.Draw(band)
        top = int(self.H * 0.70)
        for y in range(top, self.H):  # unten dunkel fuer Status
            a = int(235 * ((y - top) / (self.H - top)) ** 0.9)
            d.line([(0, y), (self.W, y)], fill=(4, 4, 10, a))
        sh.alpha_composite(band)
        return sh

    @staticmethod
    def _fade(im, a):
        out = im.copy()
        out.putalpha(im.split()[3].point(lambda v: int(v * a)))
        return out

    def _render(self, key):
        b = self.btn[key]
        f = self.font_btn
        bar = self.bar
        tx, ty = int(bar.width * 0.14), bar.height // 2
        # normal: dunkle, halb durchsichtige Leiste mit weisser Schrift
        dark = ImageEnhance.Brightness(bar).enhance(0.28)
        dark.putalpha(bar.split()[3].point(lambda v: int(v * 0.82)))
        d = ImageDraw.Draw(dark)
        d.text((tx, ty), b["text"].upper(), font=f, fill=(245, 236, 220, 255), anchor="lm",
               stroke_width=max(1, int(2 * self.s)), stroke_fill=(0, 0, 0, 255))
        # Zeiger: goldene Original-Leiste, dunkle Schrift
        gold = bar.copy()
        d = ImageDraw.Draw(gold)
        d.text((tx, ty), b["text"].upper(), font=f, fill=(70, 28, 0, 255), anchor="lm",
               stroke_width=max(1, int(1 * self.s)), stroke_fill=(255, 235, 170, 255))
        off = self._fade(dark, 0.45)
        b["img"] = {"n": ImageTk.PhotoImage(dark), "h": ImageTk.PhotoImage(gold), "off": ImageTk.PhotoImage(off)}
        self._show(key)

    def _show(self, key):
        b = self.btn[key]
        if self.arrow_item is None:  # waehrend des Aufbaus
            self.c.itemconfig(b["item"], image=b["img"]["n"])
            return
        state = "off" if not b["on"] else ("h" if self.hover == key else "n")
        dx = int(14 * self.s) if state == "h" else 0
        self.c.itemconfig(b["item"], image=b["img"][state])
        self.c.coords(b["item"], b["x"] + dx, b["y"])
        if state == "h":
            self.c.coords(self.arrow_item, b["x"] + dx - int(4 * self.s), b["y"] + self.bar.height // 2)
            self.c.itemconfig(self.arrow_item, state="normal")
            self.c.config(cursor="hand2")
        elif self.hover is None or self.hover == key:
            self.c.itemconfig(self.arrow_item, state="hidden")
            self.c.config(cursor="")

    def _enter(self, key, sound=True):
        if not self.btn[key]["on"] or self.loading:
            return
        old = self.hover
        self.hover = key
        if old and old != key:
            self._show(old)
        self._show(key)
        if sound and old != key:
            play_se("move")

    def _key_move(self, d):
        keys = [k for k in self.order if self.btn[k]["on"]]
        if not keys or self.loading:
            return
        i = keys.index(self.hover) if self.hover in keys else (-1 if d > 0 else 0)
        self._enter(keys[(i + d) % len(keys)])

    def _leave(self, key):
        if self.hover == key:
            self.hover = None
        self._show(key)

    def _click(self, key):
        b = self.btn[key]
        if b["on"] and b["cmd"] and not self.loading:
            play_se({"set": "window", "quit": "cancel"}.get(key, "ok"))
            b["cmd"]()

    # ---------------------------------------------------------------- oeffentlich
    def set_label(self, key, text):
        if self.btn[key]["text"] != text:
            self.btn[key]["text"] = text
            self._render(key)

    def set_enabled(self, key, on):
        if self.btn[key]["on"] != on:
            self.btn[key]["on"] = on
            if not on and self.hover == key:
                self.hover = None
            self._show(key)

    def set_status(self, text, error=False):
        self.loading_status(text)
        if error:
            play_se("err")
        self.c.itemconfig(self.st, text=text, fill="#ff6a5a" if error else "white")
        self.c.itemconfig(self.st_sh, text=text)

    def set_progress(self, frac, text=""):
        self.loading_progress(frac, text)
        x0, y0, x1, y1 = self.pbox
        w = int((x1 - x0 - 2) * max(0.0, min(1.0, frac)))
        self.c.coords(self.pfill, x0 + 1, y0 + 1, x0 + 1 + w, y1 - 1)
        self.c.coords(self.pshine, x0 + 1, y0 + 1, x0 + 1 + w, y0 + (y1 - y0) // 2)
        st = "normal" if w > 0 else "hidden"
        self.c.itemconfig(self.pfill, state=st)
        self.c.itemconfig(self.pshine, state=st)
        self.c.itemconfig(self.ptext, text=text)

    def set_version(self, text):
        self.c.itemconfig(self.ver, text=text)

    def _top_color(self, key):
        return "#e8e0d0" if key != "music" or self.music.on else "#6a645c"

    def start_music(self):
        self.music.play()
        self._fade_music(0, 700, 40)

    def _fade_music(self, v, target, steps, after=None):
        if not self.music.ok:
            return after and after()
        step = (target - v) / max(1, steps)

        def tick(n=0, cur=v):
            cur += step
            self.music.set_volume(cur)
            if n + 1 < steps:
                self.root.after(40, tick, n + 1, cur)
            elif after:
                after()
        tick()

    def fade_out_music(self, after=None):
        self._fade_music(self.music.vol, 0, 25, lambda: (self.music.stop(), after and after()))

    def toggle_music(self):
        m = self.music
        m.on = not m.on
        if m.on:
            self.start_music()
        else:
            self.fade_out_music()
        self.c.itemconfig(self.top["music"], fill=self._top_color("music"))

    # ---------------------------------------------------------------- Effekte
    def _next_bg(self):
        if len(self.bgs) > 1 and self.root.state() != "iconic" and not self.loading:
            nxt = self.bgs[(self.bg_i + 1) % len(self.bgs)]
            self.bg_i = (self.bg_i + 1) % len(self.bgs)
            self._blend(self.cur, nxt, 0)
        self.root.after(10000, self._next_bg)

    def _blend(self, a, b, n, steps=30):
        n += 1
        im = Image.blend(a, b, n / steps)
        self.bg_tk.paste(im)
        if n < steps:
            self.root.after(33, self._blend, a, b, n, steps)
        else:
            self.cur = b

    def _lightning(self):
        if self.bolts and self.root.state() != "iconic" and not self.loading:
            frames = random.choice(self.bolts)
            x = random.randint(int(self.W * 0.45), int(self.W * 0.85))
            self.c.coords(self.bolt_item, x, int(-self.H * 0.02))
            self.c.tag_raise(self.bolt_item, "bg")
            flash = ImageEnhance.Brightness(self.cur).enhance(1.35)
            seq = [frames[0], frames[2], frames[0], frames[1], frames[2], frames[3]]

            def show(i=0):
                if i == 0:
                    self.bg_tk.paste(flash)
                elif i == 2:
                    self.bg_tk.paste(self.cur)
                if i < len(seq):
                    self.c.itemconfig(self.bolt_item, image=seq[i], state="normal")
                    self.root.after(45 if i < 3 else 70, show, i + 1)
                else:
                    self.c.itemconfig(self.bolt_item, state="hidden")
            show()
        self.root.after(random.randint(5000, 11000), self._lightning)

    # ---------------------------------------------------------------- randloses Fenster
    def _borderless(self):
        self.root.overrideredirect(True)
        self.root.after(10, self._app_window)

    def _app_window(self):
        """Randlos, aber mit Eintrag in der Taskleiste (WS_EX_APPWINDOW)."""
        try:
            u = ctypes.windll.user32
            hwnd = u.GetParent(self.root.winfo_id())
            style = u.GetWindowLongW(hwnd, -20)
            style = (style & ~0x00000080) | 0x00040000
            u.SetWindowLongW(hwnd, -20, style)
            self.root.withdraw()
            self.root.after(10, self._show_focus)
        except (AttributeError, OSError):
            pass

    def _show_focus(self):
        self.root.deiconify()
        try:
            self.root.lift()
            self.root.focus_force()
        except (AttributeError, OSError):
            pass

    def minimize(self):
        self.root.overrideredirect(False)
        self.root.iconify()

    def _on_map(self, e):
        if e.widget is self.root and not self.root.overrideredirect():
            self.root.after(10, self._borderless)

    def _drag_start(self, e):
        self._dx, self._dy = e.x_root - self.root.winfo_x(), e.y_root - self.root.winfo_y()

    def _drag(self, e):
        self.root.geometry(f"+{e.x_root - self._dx}+{e.y_root - self._dy}")


def dark_window(win):
    """Dunkles Aussehen fuer Einstellungen/Entwickler-Fenster."""
    from tkinter import ttk
    bg, fg, field = "#16161e", "#efe7d8", "#22222c"
    win.configure(bg=bg)
    try:
        win.iconbitmap(asset("nh.ico"))
    except tk.TclError:
        pass
    st = ttk.Style(win)
    st.theme_use("clam")
    st.configure(".", background=bg, foreground=fg, fieldbackground=field, bordercolor="#3a3020")
    st.configure("TButton", background="#2a2418", foreground=GOLD, padding=6, font=(FAMILY, 10))
    st.map("TButton", background=[("active", "#4a3a1c"), ("disabled", "#1c1c22")],
           foreground=[("disabled", "#6a645c")])
    st.configure("TEntry", foreground=fg, insertcolor=fg)
    st.configure("TCheckbutton", background=bg, foreground=fg, font=(FAMILY, 10))
    st.configure("TEntry", font=(FAMILY, 10))
    st.map("TCheckbutton", background=[("active", bg)])

    def fix(w):
        for ch in w.winfo_children():
            cls = ch.winfo_class()
            if cls in ("Frame", "Label"):
                ch.configure(bg=bg)
                if cls == "Label":
                    ch.configure(font=(FAMILY, 10))
                if cls == "Label" and ch.cget("fg") in ("black", "#000000", "SystemButtonText"):
                    ch.configure(fg=fg)
            if cls == "Text":
                ch.configure(bg=field, fg=fg, insertbackground=fg, font=(FAMILY, 10))
            if cls == "TEntry":
                ch.configure(font=(FAMILY, 10))
            if cls in ("TButton", "TCheckbutton") and SFX.get("fix"):
                ch.bind("<Button-1>", lambda e: play_se("fix"), add="+")
            fix(ch)
    fix(win)
