"""Tests fuer den Ninja-Heroes-Launcher (launcher/nh_core.py, nh_dev.py).

Spiel-Archive werden durch JSON-Attrappen ersetzt; GitHub durch einen lokalen HTTP-Server.
Aufruf: launcher/.venv/Scripts/python.exe tests/test_launcher.py
"""
import base64
import hashlib
import http.server
import json
import os
import shutil
import sys
import tempfile
import threading

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "launcher"))
TMP = tempfile.mkdtemp(prefix="nhl_test_")
os.environ["NH_LAUNCHER_HOME"] = os.path.join(TMP, "home")
import nh_core as core  # noqa: E402
import nh_dev as dev  # noqa: E402

FAILS = 0


def chk(cond, what):
    global FAILS
    print(("  ok    " if cond else "  FEHLER ") + what)
    if not cond:
        FAILS += 1


def sha(b):
    return hashlib.sha256(b).hexdigest()


# ---------------- JSON-Archiv-Attrappe
def fake_toc(path):
    return json.load(open(path))


def fake_read(path, inner, encrypt, toc=None):
    toc = toc or fake_toc(path)
    v = toc.get(inner)
    if v is None or v == "orig":
        return None
    return base64.b64decode(v)


PATCH_CALLS = []


def fake_patch(cpk_path, repl, encrypt):
    PATCH_CALLS.append((cpk_path, sorted(repl), encrypt))
    if not os.path.exists(cpk_path + ".orig"):
        shutil.copy2(cpk_path, cpk_path + ".orig")
    d = json.load(open(cpk_path + ".orig"))
    for k, v in repl.items():
        assert k in d
        d[k] = base64.b64encode(v).decode()
    json.dump(d, open(cpk_path, "w"))


core.cpk_toc, core.cpk_read, core.cpk_patch.patch = fake_toc, fake_read, fake_patch
core.game_running = lambda: False


def make_game():
    g = os.path.join(TMP, "game")
    os.makedirs(os.path.join(g, "data", "launch"))
    os.makedirs(os.path.join(g, "data", "ui"))
    open(os.path.join(g, core.GAME_EXE), "wb").write(b"exe")
    open(os.path.join(g, "data", "ui", "menu.gfx"), "wb").write(b"VANILLA-MENU")
    json.dump({"data/a.xfbin": "orig", "data/b.xfbin": "orig", "data/c.xfbin": "orig"},
              open(os.path.join(g, "data", "launch", "data1.cpk"), "w"))
    return g


def put(srcdir, data):
    s = sha(data)
    p = os.path.join(srcdir, s)
    open(p, "wb").write(data)
    return {"sha256": s, "size": len(data), "url": "file:///" + p.replace("\\", "/")}


def manifest(srcdir, ver, dll, menu, a, extra=None):
    files = [dict(kind="file", path="XInput9_1_0.dll", **put(srcdir, dll)),
             dict(kind="file", path="data/ui/menu.gfx", **put(srcdir, menu)),
             dict(kind="cpk", cpk="data/launch/data1.cpk", inner="data/a.xfbin", encrypt=True, **put(srcdir, a)),
             dict(kind="cpk", cpk="data/launch/data1.cpk", inner="data/b.xfbin", encrypt=True, **put(srcdir, b"B1"))]
    if extra:
        files.append(dict(kind="file", path="data/ui/new.gfx", **put(srcdir, extra)))
    return {"format": 1, "version": ver, "files": files}


def install(g, man):
    diff = g.differences(man)
    core.download_needed(g, man, diff, log=lambda *_: None)
    g.apply(man, log=lambda *_: None)


def read(gd, rel):
    p = os.path.join(gd, *rel.split("/"))
    return open(p, "rb").read() if os.path.exists(p) else None


def test_apply():
    print("Einspielen / Update / Mod an-aus")
    gd = make_game()
    src = os.path.join(TMP, "src")
    os.makedirs(src)
    g = core.Game(gd)
    m1 = manifest(src, "v1", b"DLL1", b"MOD-MENU1", b"A1", extra=b"NEW1")
    chk(len(g.differences(m1)) == 5, "frisches Spiel: alle 5 Eintraege abweichend")
    install(g, m1)
    chk(read(gd, "XInput9_1_0.dll") == b"DLL1" and read(gd, "data/ui/menu.gfx") == b"MOD-MENU1", "lose Dateien da")
    chk(read(gd, "data/ui/new.gfx") == b"NEW1", "neue Datei da")
    chk(fake_read(os.path.join(gd, "data/launch/data1.cpk"), "data/a.xfbin", True) == b"A1", "Archiv-Eintrag a")
    chk(read(gd, core.STATE_DIR + "/orig/data/ui/menu.gfx") == b"VANILLA-MENU", "Original menu.gfx gesichert")
    chk(read(gd, core.STATE_DIR + "/orig/XInput9_1_0.dll") is None, "DLL nicht als Original gesichert")
    chk(g.differences(m1) == [] and g.state()["version"] == "v1", "danach aktuell, Stand v1")
    chk(len(PATCH_CALLS) == 1 and PATCH_CALLS[0][1] == ["data/a.xfbin", "data/b.xfbin"], "Archiv einmal, beide Eintraege")

    # Update v2: DLL + Menue + a neu, new.gfx entfaellt, b gleich
    PATCH_CALLS.clear()
    m2 = manifest(src, "v2", b"DLL2", b"MOD-MENU2", b"A2")
    d = g.differences(m2)
    chk(sorted(core.entry_id(e) for e in d) == ["XInput9_1_0.dll", "data/launch/data1.cpk::data/a.xfbin",
                                                "data/ui/menu.gfx"], "v2: 3 Abweichungen")
    install(g, m2)
    chk(read(gd, "XInput9_1_0.dll") == b"DLL2" and read(gd, "data/ui/menu.gfx") == b"MOD-MENU2", "v2 lose Dateien")
    chk(read(gd, "data/ui/new.gfx") is None, "entfallene neue Datei entfernt")
    chk(read(gd, core.STATE_DIR + "/orig/data/ui/menu.gfx") == b"VANILLA-MENU", "Sicherung bleibt Original (nicht Mod 1)")
    cp = os.path.join(gd, "data/launch/data1.cpk")
    chk(fake_read(cp, "data/a.xfbin", True) == b"A2" and fake_read(cp, "data/b.xfbin", True) == b"B1", "Archiv v2")
    chk(g.differences(m2) == [], "v2 aktuell")

    # Mod aus
    g.disable(log=lambda *_: None)
    chk(read(gd, "XInput9_1_0.dll") is None, "aus: DLL entfernt")
    chk(read(gd, "data/ui/menu.gfx") == b"VANILLA-MENU", "aus: Original-Menue zurueck")
    chk(fake_read(cp, "data/a.xfbin", True) is None, "aus: Original-Archiv zurueck")
    chk(not g.state()["enabled"], "aus: Zustand aus")

    # Mod an ohne Netz (Cache): Quellen loeschen
    shutil.rmtree(src)
    lm = g.local_manifest()
    chk(lm and lm["version"] == "v2", "lokales Manifest gespeichert")
    install(g, lm)
    chk(read(gd, "XInput9_1_0.dll") == b"DLL2" and fake_read(cp, "data/a.xfbin", True) == b"A2", "an: aus Cache")
    chk(g.state()["enabled"], "an: Zustand an")

    # Beschaedigter Download
    os.makedirs(src)
    m3 = manifest(src, "v3", b"DLL3", b"MOD-MENU2", b"A2")
    for e in m3["files"]:
        if e["path"] if e["kind"] == "file" else False:
            pass
    bad = next(e for e in m3["files"] if e.get("path") == "XInput9_1_0.dll")
    open(bad["url"][8:], "wb").write(b"KAPUTT")
    try:
        install(g, m3)
        chk(False, "kaputter Download abgewiesen")
    except core.NHError as ex:
        chk("Prüfsumme" in str(ex), "kaputter Download abgewiesen")
    chk(read(gd, "XInput9_1_0.dll") == b"DLL2", "bei Fehler bleibt alter Stand")

    # Laufendes Spiel
    core.game_running = lambda: True
    try:
        g.apply(m1)
        chk(False, "laufendes Spiel blockiert")
    except core.NHError:
        chk(True, "laufendes Spiel blockiert")
    core.game_running = lambda: False

    # Boese Pfade
    for p in ["../x.dll", "C:/Windows/x.dll", "/etc/x"]:
        try:
            core.check_manifest({"format": 1, "files": [{"kind": "file", "path": p, "sha256": "0" * 64}]})
            chk(False, f"Pfad {p} abgewiesen")
        except core.NHError:
            chk(True, f"Pfad {p} abgewiesen")


# ---------------- GitHub-Attrappe
class GH(http.server.BaseHTTPRequestHandler):
    releases, assets, uploads = [], {}, []

    def log_message(self, *a):
        pass

    def _json(self, code, obj):
        b = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def do_GET(self):
        base = f"http://127.0.0.1:{self.server.server_port}"
        if self.path.endswith("/releases/latest"):
            pub = [r for r in GH.releases if not r["draft"]]
            return self._json(200, pub[-1]) if pub else self._json(404, {"message": "Not Found"})
        if self.path.startswith("/dl/"):
            b = GH.assets[self.path[4:]]
            self.send_response(200)
            self.send_header("Content-Length", str(len(b)))
            self.end_headers()
            self.wfile.write(b)
            return
        self._json(404, {"message": base})

    def do_POST(self):
        n = int(self.headers.get("Content-Length", 0))
        body = self.rfile.read(n)
        base = f"http://127.0.0.1:{self.server.server_port}"
        assert self.headers.get("Authorization") == "Bearer TESTKEY"
        if self.path.endswith("/releases"):
            r = json.loads(body)
            rid = len(GH.releases) + 1
            rel = {"id": rid, "draft": r["draft"], "tag_name": r["tag_name"], "assets": [],
                   "upload_url": f"{base}/up/{rid}{{?name,label}}"}
            GH.releases.append(rel)
            return self._json(201, rel)
        if self.path.startswith("/up/"):
            rid = int(self.path[4:].split("?")[0])
            name = self.path.split("name=")[1]
            key = f"{rid}/{name}"
            GH.assets[key] = body
            GH.uploads.append(name)
            a = {"name": name, "browser_download_url": f"{base}/dl/{key}"}
            GH.releases[rid - 1]["assets"].append(a)
            return self._json(201, a)
        self._json(404, {})

    def do_PATCH(self):
        n = int(self.headers.get("Content-Length", 0))
        r = json.loads(self.rfile.read(n))
        rid = int(self.path.rsplit("/", 1)[1])
        GH.releases[rid - 1].update(r)
        self._json(200, GH.releases[rid - 1])


def test_publish():
    print("Hochladen (GitHub-Attrappe)")
    srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), GH)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    core.API = f"http://127.0.0.1:{srv.server_port}"
    proj = os.path.join(TMP, "proj")
    gd = os.path.join(TMP, "game2")
    os.makedirs(os.path.join(proj, "build", "data"))
    os.makedirs(os.path.join(gd, "data", "launch"))
    open(os.path.join(gd, core.GAME_EXE), "wb").write(b"exe")
    json.dump({"data/x.xfbin": "orig"}, open(os.path.join(gd, "data", "launch", "data1.cpk"), "w"))
    open(os.path.join(proj, "build", "data", "x.xfbin"), "wb").write(b"X1")
    open(os.path.join(proj, "build", "nh.dll"), "wb").write(b"DLLv1")
    open(os.path.join(proj, "install.py"), "w").write(f'''
import os, shutil
from cpk_patch import patch
GAME = {gd!r}
HERE = os.path.dirname(os.path.abspath(__file__))
def main():
    patch(os.path.join(GAME, "data", "launch", "data1.cpk"), {{"data/x.xfbin": open(os.path.join(HERE, "build", "data", "x.xfbin"), "rb").read()}}, encrypt=True)
    os.makedirs(os.path.join(GAME, "data"), exist_ok=True)
    shutil.copy2(os.path.join(GAME, "nix"), os.path.join(HERE, "original", "nix"))
    shutil.copyfile(os.path.join(HERE, "build", "nh.dll"), os.path.join(GAME, "XInput9_1_0.dll"))
''')
    try:
        dev.publish(proj, "nh/test", "", "v1", "")
        chk(False, "ohne Schluessel abgewiesen")
    except core.NHError:
        chk(True, "ohne Schluessel abgewiesen")
    m1 = dev.publish(proj, "nh/test", "TESTKEY", "v1", "erstes", log=lambda *_: None)
    chk(len(m1["files"]) == 2 and not os.path.exists(os.path.join(gd, "XInput9_1_0.dll")),
        "2 Eintraege gesammelt, am Spiel nichts veraendert")
    chk(json.load(open(os.path.join(gd, "data", "launch", "data1.cpk"))) == {"data/x.xfbin": "orig"}, "Archiv unberuehrt")
    chk(len(GH.uploads) == 3 and GH.uploads[-1] == "manifest.json", "3 Anlagen (2 Dateien + Manifest)")
    chk(not GH.releases[0]["draft"], "Release veroeffentlicht")
    man, _ = core.fetch_latest_manifest("nh/test")
    chk(man["version"] == "v1", "Launcher findet v1")
    g = core.Game(gd)
    install(g, man)
    chk(read(gd, "XInput9_1_0.dll") == b"DLLv1", "v1 eingespielt ueber HTTP")
    # v2: nur DLL neu -> nur 1 Datei hochladen
    GH.uploads.clear()
    open(os.path.join(proj, "build", "nh.dll"), "wb").write(b"DLLv2")
    dev.publish(proj, "nh/test", "TESTKEY", "v2", "", log=lambda *_: None)
    chk(GH.uploads == [GH.uploads[0], "manifest.json"] and len(GH.uploads) == 2, "v2: nur geaenderte Datei hochgeladen")
    man2, _ = core.fetch_latest_manifest("nh/test")
    chk([core.entry_id(e) for e in g.differences(man2)] == ["XInput9_1_0.dll"], "v2: nur DLL abweichend")
    install(g, man2)
    chk(read(gd, "XInput9_1_0.dll") == b"DLLv2" and g.differences(man2) == [], "v2 eingespielt")
    # Offline-Paket neben der EXE: hat Vorrang, installiert ohne Internet, tauscht nie den Launcher
    open(os.path.join(proj, "build", "nh.dll"), "wb").write(b"DLLv3")
    pk = os.path.join(TMP, "exe", core.PAKET_DIR)
    dev.build_offline(proj, pk, "v3", log=lambda *_: None)
    chk(sorted(os.listdir(pk)) == sorted([e["sha256"] for e in json.load(open(os.path.join(pk, "manifest.json")))["files"]] +
                                         ["manifest.json"]), "Paket: Manifest + Dateien")
    old_exe = core.own_exe
    core.own_exe = lambda: os.path.join(TMP, "exe", "Ninja Heroes Launcher.exe")
    try:
        chk(core.offline_dir() == pk, "Paket neben der EXE gefunden")
        man3, _ = core.fetch_latest_manifest("nh/test")
        chk(man3["version"] == "v3" and man3.get("offline") and "launcher" not in man3, "Paket hat Vorrang vor GitHub")
        chk(core.fetch_latest_manifest("nh/test", offline=False)[0]["version"] == "v2", "Hochladen sieht GitHub")
        install(g, man3)
        chk(read(gd, "XInput9_1_0.dll") == b"DLLv3" and g.differences(man3) == [], "v3 aus dem Paket eingespielt")
        os.remove(os.path.join(pk, man3["files"][0]["sha256"]))
        try:
            core.fetch_latest_manifest("nh/test")
            chk(False, "unvollstaendiges Paket abgewiesen")
        except core.NHError:
            chk(True, "unvollstaendiges Paket abgewiesen")
    finally:
        core.own_exe = old_exe
    srv.shutdown()


def test_token():
    print("Schluessel (DPAPI)")
    cfg = dict(core.DEFAULT_CFG)
    core.set_token(cfg, "ghp_TEST123")
    chk(cfg["token"] and "ghp_TEST123" not in cfg["token"], "verschluesselt gespeichert")
    chk(core.get_token(cfg) == "ghp_TEST123", "wieder lesbar")
    core.save_cfg(cfg)
    chk(core.get_token(core.load_cfg()) == "ghp_TEST123", "ueber config.json")


if __name__ == "__main__":
    try:
        test_apply()
        test_token()
        test_publish()
    finally:
        shutil.rmtree(TMP, ignore_errors=True)
    print("ALLE TESTS OK" if FAILS == 0 else f"{FAILS} FEHLER")
    sys.exit(1 if FAILS else 0)
