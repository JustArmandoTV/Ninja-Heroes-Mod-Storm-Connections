"""Ninja-Heroes-Launcher: Kern (ohne Fenster).

Update-Paket = GitHub-Release mit Anlage "manifest.json" und je Datei eine Anlage "c_<sha16>".
Manifest-Eintraege:
  {"kind": "file", "path": "XInput9_1_0.dll", "sha256", "size", "url"}            lose Datei im Spielordner
  {"kind": "cpk", "cpk": "data/launch/data1.cpk", "inner": "data/stage/x.xfbin",
   "encrypt": true, "sha256", "size", "url"}                                     Datei in einem Spiel-Archiv
  "launcher": {"sha256", "size", "url"}                                          neue Launcher-Version (optional)
Ablage im Spielordner: ninjaheroes_launcher/{state.json, manifest.json, cache/<sha>, orig/<pfad>}.
Archive werden wie install.py ueber <archiv>.orig neu gebaut (cpk_patch).
"""
import base64
import ctypes
import ctypes.wintypes
import hashlib
import json
import os
import shutil
import subprocess
import sys
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "vendor"))
from cc2crypt import crypt  # noqa: E402
from cpk_list import read_utf  # noqa: E402
import cpk_patch  # noqa: E402

APP_ID = "1020790"  # NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS
GAME_EXE = "NSUNSC.exe"
GAME_DIRNAME = "NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS"
UA = "NinjaHeroesLauncher"
API = "https://api.github.com"  # in Tests umgestellt
DEFAULT_REPO = "JustArmandoTV/Ninja-Heroes-Mod-Storm-Connections"  # GitHub-Releases fuer Spieler (Einstellung "repo" hat Vorrang)
FORMAT = 1
STATE_DIR = "ninjaheroes_launcher"


class NHError(Exception):
    pass


# ------------------------------------------------------------------ Einstellungen
def home_dir():
    d = os.environ.get("NH_LAUNCHER_HOME") or os.path.join(
        os.environ.get("LOCALAPPDATA") or os.path.expanduser("~"), "NinjaHeroesLauncher")
    os.makedirs(d, exist_ok=True)
    return d


DEFAULT_CFG = {"game_dir": "", "auto_check": True, "repo": "", "dev_project": "", "token": ""}


def load_cfg():
    cfg = dict(DEFAULT_CFG)
    try:
        with open(os.path.join(home_dir(), "config.json"), encoding="utf-8") as f:
            cfg.update(json.load(f))
    except (OSError, ValueError):
        pass
    return cfg


def save_cfg(cfg):
    p = os.path.join(home_dir(), "config.json")
    with open(p + ".tmp", "w", encoding="utf-8") as f:
        json.dump(cfg, f, indent=1)
    os.replace(p + ".tmp", p)


class _Blob(ctypes.Structure):
    _fields_ = [("cbData", ctypes.wintypes.DWORD), ("pbData", ctypes.POINTER(ctypes.c_char))]


def _dpapi(data: bytes, protect: bool) -> bytes:
    """Windows-DPAPI: nur dieses Windows-Konto kann den Schlüssel wieder lesen."""
    buf = ctypes.create_string_buffer(data, len(data))
    src, dst = _Blob(len(data), ctypes.cast(buf, ctypes.POINTER(ctypes.c_char))), _Blob()
    fn = ctypes.windll.crypt32.CryptProtectData if protect else ctypes.windll.crypt32.CryptUnprotectData
    if protect:
        ok = fn(ctypes.byref(src), "NinjaHeroes", None, None, None, 0, ctypes.byref(dst))
    else:
        ok = fn(ctypes.byref(src), None, None, None, None, 0, ctypes.byref(dst))
    if not ok:
        raise NHError("Schlüssel konnte nicht ver-/entschlüsselt werden")
    out = ctypes.string_at(dst.pbData, dst.cbData)
    ctypes.windll.kernel32.LocalFree(dst.pbData)
    return out


def set_token(cfg, token: str):
    cfg["token"] = base64.b64encode(_dpapi(token.strip().encode(), True)).decode() if token.strip() else ""


def get_token(cfg) -> str:
    if not cfg.get("token"):
        return ""
    try:
        return _dpapi(base64.b64decode(cfg["token"]), False).decode()
    except (NHError, ValueError):
        return ""


# ------------------------------------------------------------------ Spielordner / Steam
def find_game_dir():
    roots = []
    try:
        import winreg
        for hive, key in ((winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam"),
                          (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\Valve\Steam")):
            try:
                with winreg.OpenKey(hive, key) as k:
                    for val in ("SteamPath", "InstallPath"):
                        try:
                            roots.append(winreg.QueryValueEx(k, val)[0])
                        except OSError:
                            pass
            except OSError:
                pass
    except ImportError:
        pass
    libs = []
    for r in roots:
        libs.append(r)
        try:
            txt = open(os.path.join(r, "steamapps", "libraryfolders.vdf"), encoding="utf-8", errors="replace").read()
            for line in txt.splitlines():
                parts = line.strip().split('"')
                if len(parts) >= 4 and parts[1] == "path":
                    libs.append(parts[3].replace("\\\\", "\\"))
        except OSError:
            pass
    for lib in libs:
        d = os.path.join(lib, "steamapps", "common", GAME_DIRNAME)
        if os.path.isfile(os.path.join(d, GAME_EXE)):
            return os.path.normpath(d)
    return ""


def valid_game_dir(d):
    return bool(d) and os.path.isfile(os.path.join(d, GAME_EXE))


def game_running():
    try:
        out = subprocess.run(["tasklist", "/FI", f"IMAGENAME eq {GAME_EXE}", "/FO", "CSV", "/NH"], capture_output=True,
                             creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0), timeout=15).stdout or b""
        return GAME_EXE.lower().encode() in out.lower()  # Bytes: Ausgabe ist in der OEM-Codepage (Umlaute)
    except (OSError, subprocess.SubprocessError):
        return False


def start_game():
    os.startfile(f"steam://rungameid/{APP_ID}")  # ueber Steam: Steam-Overlay/Steam-Netzwerk fuer Mehrspieler


# ------------------------------------------------------------------ Hilfen
def sha256_bytes(b):
    return hashlib.sha256(b).hexdigest()


def sha256_file(p, progress=None):
    h, done = hashlib.sha256(), 0
    with open(p, "rb") as f:
        while True:
            b = f.read(1 << 20)
            if not b:
                break
            h.update(b)
            done += len(b)
            if progress:
                progress(done)
    return h.hexdigest()


def entry_id(e):
    return f"{e['cpk']}::{e['inner']}" if e["kind"] == "cpk" else e["path"]


def _gp(game, rel):
    return os.path.join(game, *rel.split("/"))


def cpk_toc(path):
    """{innerer Name: (absoluter Offset, FileSize, ExtractSize)}"""
    with open(path, "rb") as f:
        if f.read(4) != b"CPK ":
            raise NHError(f"{os.path.basename(path)} ist kein CPK-Archiv")
        f.seek(0x10)
        hdr = read_utf(f.read(0x7F0))[0]
        toc_off, content_off = hdr["TocOffset"], hdr["ContentOffset"]
        base = min(toc_off, 0x800, content_off)
        f.seek(toc_off + 0x10)
        rows = read_utf(f.read(hdr["TocSize"]))
    return {f"{r.get('DirName') or ''}/{r['FileName']}".lstrip("/"): (base + r["FileOffset"], r["FileSize"],
                                                                     r["ExtractSize"]) for r in rows}


def cpk_read(path, inner, encrypt, toc=None):
    toc = toc or cpk_toc(path)
    if inner not in toc:
        return None
    off, size, ext = toc[inner]
    if size != ext:  # gepackt = Original des Spiels, nicht von uns
        return None
    with open(path, "rb") as f:
        f.seek(off)
        data = f.read(size)
    return crypt(data) if encrypt else data


# ------------------------------------------------------------------ Netz
def _req(url, token="", data=None, method=None, headers=None):
    h = {"User-Agent": UA, "Accept": "application/vnd.github+json"}
    if token:
        h["Authorization"] = f"Bearer {token}"
    h.update(headers or {})
    return urllib.request.Request(url, data=data, method=method, headers=h)


def http_json(url, token="", body=None, method=None):
    data = json.dumps(body).encode() if body is not None else None
    hdr = {"Content-Type": "application/json"} if data else None
    try:
        with urllib.request.urlopen(_req(url, token, data, method, hdr), timeout=60) as r:
            return json.loads(r.read() or b"null")
    except urllib.error.HTTPError as e:
        msg = e.read().decode("utf-8", "replace")[:300]
        raise NHError(f"GitHub antwortet {e.code}: {msg}") from None
    except urllib.error.URLError as e:
        raise NHError(f"Keine Verbindung ({e.reason})") from None


def download(url, dest, sha=None, progress=None):
    tmp = dest + ".part"
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    h = hashlib.sha256()
    try:
        with urllib.request.urlopen(_req(url, headers={"Accept": "application/octet-stream"}), timeout=120) as r, \
                open(tmp, "wb") as f:
            done = 0
            while True:
                b = r.read(1 << 20)
                if not b:
                    break
                f.write(b)
                h.update(b)
                done += len(b)
                if progress:
                    progress(done)
    except urllib.error.HTTPError as e:
        raise NHError(f"Download fehlgeschlagen ({e.code}): {os.path.basename(dest)}") from None
    except urllib.error.URLError as e:
        raise NHError(f"Keine Verbindung ({e.reason})") from None
    if sha and h.hexdigest() != sha:
        os.remove(tmp)
        raise NHError(f"Download beschädigt (Prüfsumme falsch): {os.path.basename(dest)}")
    os.replace(tmp, dest)


PAKET_DIR = "Ninja Heroes Paket"  # Offline-Paket neben der Launcher-EXE (manifest.json + Dateien <sha256>)


def offline_dir():
    """Ordner des Offline-Pakets neben der EXE (bzw. neben nh_launcher.py), sonst ''"""
    base = os.path.dirname(own_exe()) if own_exe() else HERE
    d = os.path.join(base, PAKET_DIR)
    return d if os.path.isfile(os.path.join(d, "manifest.json")) else ""


def load_offline_manifest(d):
    try:
        with open(os.path.join(d, "manifest.json"), encoding="utf-8") as f:
            man = json.load(f)
    except (OSError, ValueError):
        raise NHError("Offline-Paket beschädigt (manifest.json)") from None
    check_manifest(man)
    for e in man["files"]:
        p = os.path.join(d, e["sha256"])
        if not os.path.isfile(p):
            raise NHError(f"Offline-Paket unvollständig: {os.path.basename(e.get('inner') or e['path'])} fehlt")
        e["url"] = "file:" + urllib.request.pathname2url(os.path.abspath(p))
    man.pop("launcher", None)  # aus dem Paket nie den Launcher tauschen
    man["offline"] = True
    return man


def fetch_latest_manifest(repo, offline=True):
    """-> (manifest, release) des neuesten veröffentlichten Release (Offline-Paket neben der EXE hat Vorrang)"""
    d = offline_dir() if offline else ""
    if d:
        return load_offline_manifest(d), {}
    if not repo or "/" not in repo:
        raise NHError("Kein Update-Ort eingestellt (GitHub-Repository fehlt)")
    rel = http_json(f"{API}/repos/{repo}/releases/latest")
    url = next((a["browser_download_url"] for a in rel.get("assets", []) if a["name"] == "manifest.json"), None)
    if not url:
        raise NHError("Neuestes Release hat kein manifest.json")
    with urllib.request.urlopen(_req(url, headers={"Accept": "application/octet-stream"}), timeout=60) as r:
        man = json.loads(r.read())
    check_manifest(man)
    return man, rel


def check_manifest(man):
    if not isinstance(man, dict) or man.get("format") != FORMAT or not isinstance(man.get("files"), list):
        raise NHError("Unbekanntes Update-Format - bitte neuen Launcher laden")
    for e in man["files"]:
        rel = e.get("path") if e.get("kind") == "file" else e.get("cpk")
        if e.get("kind") not in ("file", "cpk") or not rel or ".." in rel.split("/") or os.path.isabs(rel) or \
                ":" in rel or "\\" in rel or rel.startswith("/") or len(e.get("sha256", "")) != 64 or \
                (e["kind"] == "cpk" and (not e.get("inner") or not rel.endswith(".cpk"))):
            raise NHError(f"Ungültiger Eintrag im Update: {rel}")


# ------------------------------------------------------------------ Zustand im Spielordner
class Game:
    def __init__(self, game_dir):
        if not valid_game_dir(game_dir):
            raise NHError("Spielordner nicht gefunden - bitte in den Einstellungen wählen")
        self.dir = game_dir
        self.sd = os.path.join(game_dir, STATE_DIR)
        os.makedirs(os.path.join(self.sd, "cache"), exist_ok=True)

    def state(self):
        try:
            with open(os.path.join(self.sd, "state.json"), encoding="utf-8") as f:
                return json.load(f)
        except (OSError, ValueError):
            return {"version": "", "enabled": False, "files": {}, "known": {}, "new_files": []}

    def save_state(self, st):
        p = os.path.join(self.sd, "state.json")
        with open(p + ".tmp", "w", encoding="utf-8") as f:
            json.dump(st, f, indent=1)
        os.replace(p + ".tmp", p)

    def local_manifest(self):
        try:
            with open(os.path.join(self.sd, "manifest.json"), encoding="utf-8") as f:
                return json.load(f)
        except (OSError, ValueError):
            return None

    def cache(self, sha):
        return os.path.join(self.sd, "cache", sha)

    def cached(self, e):
        p = self.cache(e["sha256"])
        return os.path.isfile(p) and os.path.getsize(p) == e["size"]

    # ---- Pruefen
    def quick_current(self, man):
        """Schnell: Stand-Datei passt zum Manifest und nichts wurde von aussen (Steam) zurückgesetzt."""
        st = self.state()
        if not st.get("enabled") or st.get("files") != {entry_id(e): e["sha256"] for e in man["files"]}:
            return False
        for e in man["files"]:
            if e["kind"] == "file":
                p = _gp(self.dir, e["path"])
                if not os.path.isfile(p) or os.path.getsize(p) != e["size"]:
                    return False
        for cpk, size in st.get("cpk_sizes", {}).items():
            p = _gp(self.dir, cpk)
            if not os.path.isfile(p) or os.path.getsize(p) != size:
                return False
        return bool(st.get("cpk_sizes")) or not any(e["kind"] == "cpk" for e in man["files"])

    def differences(self, man, progress=None):
        """Eintraege, deren Inhalt im Spiel nicht dem Manifest entspricht."""
        out, tocs = [], {}
        files = man["files"]
        for i, e in enumerate(files):
            if progress:
                progress(i, len(files), entry_id(e))
            if e["kind"] == "file":
                p = _gp(self.dir, e["path"])
                ok = os.path.isfile(p) and os.path.getsize(p) == e["size"] and sha256_file(p) == e["sha256"]
            else:
                cp = _gp(self.dir, e["cpk"])
                if not os.path.isfile(cp):
                    raise NHError(f"Spiel-Archiv fehlt: {e['cpk']}")
                if cp not in tocs:
                    tocs[cp] = cpk_toc(cp)
                d = cpk_read(cp, e["inner"], e["encrypt"], tocs[cp])
                if d is None and e["inner"] not in tocs[cp]:
                    raise NHError(f"{e['inner']} fehlt in {e['cpk']} - Spielversion passt nicht")
                ok = d is not None and len(d) == e["size"] and sha256_bytes(d) == e["sha256"]
            if not ok:
                out.append(e)
        return out

    # ---- Einspielen
    def apply(self, man, progress=None, log=print):
        """Bringt das Spiel auf den Stand des Manifests (Dateien müssen im Cache liegen)."""
        if game_running():
            raise NHError("Das Spiel läuft - bitte erst beenden")
        check_manifest(man)
        st = self.state()
        diff = self.differences(man)
        missing = [e for e in man["files"] if not self.cached(e) and
                   (e in diff or (e["kind"] == "cpk" and any(d["kind"] == "cpk" and d["cpk"] == e["cpk"] for d in diff)))]
        if missing:
            raise NHError(f"{len(missing)} Dateien fehlen im Zwischenspeicher")
        known = st.setdefault("known", {})
        new_files = set(st.get("new_files", []))
        want = {e["path"] for e in man["files"] if e["kind"] == "file"}
        steps = [e for e in diff if e["kind"] == "file"]
        cpks = sorted({e["cpk"] for e in diff if e["kind"] == "cpk"})
        total, n = len(steps) + len(cpks) + 1, 0
        # lose Dateien
        for e in steps:
            n += 1
            if progress:
                progress(n, total, e["path"])
            dst = _gp(self.dir, e["path"])
            bak = _gp(os.path.join(self.sd, "orig"), e["path"])
            if os.path.isfile(dst):
                cur = sha256_file(dst)
                if cur not in known.get(e["path"], []) and not os.path.isfile(bak) and e["path"] not in new_files:
                    os.makedirs(os.path.dirname(bak), exist_ok=True)
                    shutil.copy2(dst, bak)  # Original des Spiels einmalig sichern
                    log(f"gesichert: {e['path']}")
            elif e["path"] not in new_files and not os.path.isfile(bak):
                new_files.add(e["path"])
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copyfile(self.cache(e["sha256"]), dst + ".nhtmp")
            os.replace(dst + ".nhtmp", dst)
            known.setdefault(e["path"], [])
            if e["sha256"] not in known[e["path"]]:
                known[e["path"]].append(e["sha256"])
            log(f"kopiert: {e['path']}")
        # Archive: immer aus <archiv>.orig mit ALLEN Eintraegen dieses Archivs neu bauen
        for cpk in cpks:
            n += 1
            if progress:
                progress(n, total, cpk)
            group = [e for e in man["files"] if e["kind"] == "cpk" and e["cpk"] == cpk]
            enc = {e["encrypt"] for e in group}
            if len(enc) != 1:
                raise NHError(f"{cpk}: gemischte Verschlüsselung im Update")
            repl = {}
            for e in group:
                with open(self.cache(e["sha256"]), "rb") as f:
                    repl[e["inner"]] = f.read()
            cpk_patch.patch(_gp(self.dir, cpk), repl, encrypt=enc.pop())
            log(f"Archiv neu gebaut: {cpk} ({len(group)} Dateien)")
        # Dateien, die das neue Update nicht mehr hat
        n += 1
        if progress:
            progress(n, total, "aufräumen")
        for path in list(st.get("files", {})):
            if "::" in path or path in want:
                continue
            self._restore_file(path, new_files, log)
        old_cpks = {k.split("::")[0] for k in st.get("files", {}) if "::" in k}
        for cpk in old_cpks - {e["cpk"] for e in man["files"] if e["kind"] == "cpk"}:
            self._restore_cpk(cpk, log)
        for e in man["files"]:  # alle Mod-Staende merken (keine Mod-Datei je als "Original" sichern)
            if e["kind"] == "file" and e["sha256"] not in known.setdefault(e["path"], []):
                known[e["path"]].append(e["sha256"])
        st.update(version=man.get("version", ""), enabled=True, new_files=sorted(new_files),
                  files={entry_id(e): e["sha256"] for e in man["files"]},
                  cpk_sizes={c: os.path.getsize(_gp(self.dir, c)) for c in {e["cpk"] for e in man["files"]
                                                                           if e["kind"] == "cpk"}})
        self.save_state(st)
        with open(os.path.join(self.sd, "manifest.json"), "w", encoding="utf-8") as f:
            json.dump(man, f, indent=1)

    def mark_current(self, man):
        """Prüfung ergab: Spiel entspricht dem Manifest -> Stand eintragen (nur wenn der Mod schon verwaltet wird)."""
        st = self.state()
        if not st.get("files") and not st.get("enabled"):
            return False
        known = st.setdefault("known", {})
        for e in man["files"]:
            if e["kind"] == "file" and e["sha256"] not in known.setdefault(e["path"], []):
                known[e["path"]].append(e["sha256"])
        st.update(version=man.get("version", ""), enabled=True, files={entry_id(e): e["sha256"] for e in man["files"]},
                  cpk_sizes={c: os.path.getsize(_gp(self.dir, c)) for c in {e["cpk"] for e in man["files"]
                                                                           if e["kind"] == "cpk"}})
        self.save_state(st)
        with open(os.path.join(self.sd, "manifest.json"), "w", encoding="utf-8") as f:
            json.dump(man, f, indent=1)
        return True

    def _restore_file(self, path, new_files, log):
        dst = _gp(self.dir, path)
        bak = _gp(os.path.join(self.sd, "orig"), path)
        if os.path.isfile(bak):
            shutil.copyfile(bak, dst)
            log(f"Original zurück: {path}")
        elif os.path.isfile(dst) and path in new_files:
            os.remove(dst)
            log(f"entfernt: {path}")
        new_files.discard(path)

    def _restore_cpk(self, cpk, log):
        p = _gp(self.dir, cpk)
        if os.path.isfile(p + ".orig"):
            shutil.copyfile(p + ".orig", p)
            log(f"Original-Archiv zurück: {cpk}")

    # ---- Mod aus
    def disable(self, progress=None, log=print):
        if game_running():
            raise NHError("Das Spiel läuft - bitte erst beenden")
        st = self.state()
        new_files = set(st.get("new_files", []))
        items = list(st.get("files", {}))
        cpks = sorted({k.split("::")[0] for k in items if "::" in k})
        loose = [k for k in items if "::" not in k]
        total = len(cpks) + len(loose)
        for i, path in enumerate(loose):
            if progress:
                progress(i + 1, total, path)
            self._restore_file(path, new_files, log)
        for i, cpk in enumerate(cpks):
            if progress:
                progress(len(loose) + i + 1, total, cpk)
            self._restore_cpk(cpk, log)
        st.update(enabled=False, new_files=sorted(new_files))
        self.save_state(st)


# ------------------------------------------------------------------ Laden + Einspielen
def download_needed(game, man, diff, progress=None, log=print):
    cpks = {e["cpk"] for e in diff if e["kind"] == "cpk"}
    need = [e for e in man["files"] if not game.cached(e) and (e in diff or (e["kind"] == "cpk" and e["cpk"] in cpks))]
    total = sum(e["size"] for e in need) or 1
    done = 0
    for e in need:
        name = os.path.basename(e.get("inner") or e["path"])

        def prog(x, base=done, name=name):
            if progress:
                progress(base + x, total, name)
        download(e["url"], game.cache(e["sha256"]), e["sha256"], prog)
        done += e["size"]
        log(f"geladen: {name}")
    return len(need)


def own_exe():
    return sys.executable if getattr(sys, "frozen", False) else ""


def launcher_update_needed(man):
    exe, l = own_exe(), man.get("launcher")
    return bool(exe and l and l.get("sha256") and sha256_file(exe) != l["sha256"])


def self_update(man, progress=None):
    """Neue Launcher-EXE laden; nach dem Beenden tauscht ein kleines Skript die Datei und startet neu."""
    exe, l = own_exe(), man["launcher"]
    new = exe + ".new"
    download(l["url"], new, l["sha256"], (lambda x: progress(x, l["size"], "Launcher")) if progress else None)
    cmd = os.path.join(home_dir(), "launcher_update.cmd")
    with open(cmd, "w", encoding="mbcs") as f:
        f.write("@echo off\r\nping -n 3 127.0.0.1 >nul\r\n"
                f'move /y "{new}" "{exe}" >nul\r\nstart "" "{exe}"\r\ndel "%~f0"\r\n')
    subprocess.Popen(["cmd", "/c", cmd], creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0) |
                     getattr(subprocess, "DETACHED_PROCESS", 0), close_fds=True)


def mb(n):
    return f"{n / 1048576:.1f} MB"

