"""Ninja-Heroes-Launcher: Entwickler-Teil (Update bauen + bei GitHub hochladen).

Die Inhaltsliste kommt aus install.py des Projekts: main("normal") laeuft mit Attrappen fuer patch/copyfile/makedirs,
die nur mitschreiben - am Spiel wird dabei nichts veraendert. So bleibt install.py die einzige Quelle.
"""
import datetime
import hashlib
import importlib.util
import json
import os
import shutil
import sys
import urllib.parse
import urllib.request

import nh_core as core


def _load_install(project):
    p = os.path.join(project, "install.py")
    if not os.path.isfile(p):
        raise core.NHError("install.py nicht im Projektordner gefunden")
    spec = importlib.util.spec_from_file_location("nh_install_for_launcher", p)
    mod = importlib.util.module_from_spec(spec)
    old = list(sys.path)
    try:
        spec.loader.exec_module(mod)
    finally:
        sys.path[:] = old
    return mod


def collect(project, staging):
    """Sammelt alle Mod-Inhalte aus dem Projekt nach staging/<sha>; liefert Manifest-Eintraege ohne url."""
    inst = _load_install(project)
    game = os.path.normpath(inst.GAME)
    proj = os.path.normpath(inst.HERE)
    os.makedirs(staging, exist_ok=True)
    files, seen = [], {}

    def rel_game(p):
        r = os.path.relpath(os.path.normpath(p), game)
        if r.startswith(".."):
            return None
        return r.replace("\\", "/")

    def stage(data=None, src=None):
        if data is None:
            with open(src, "rb") as f:
                data = f.read()
        sha = hashlib.sha256(data).hexdigest()
        dst = os.path.join(staging, sha)
        if not os.path.isfile(dst):
            with open(dst, "wb") as f:
                f.write(data)
        return sha, len(data)

    def add(e):
        k = core.entry_id(e)
        if k in seen:
            files[seen[k]] = e  # spaeterer Schritt gewinnt (wie beim echten Einspielen)
        else:
            seen[k] = len(files)
            files.append(e)

    def fake_patch(cpk_path, repl, encrypt):
        cpk = rel_game(cpk_path)
        if not cpk:
            raise core.NHError(f"Archiv außerhalb des Spielordners: {cpk_path}")
        for inner, data in repl.items():
            sha, size = stage(data=data)
            add({"kind": "cpk", "cpk": cpk, "inner": inner, "encrypt": bool(encrypt), "sha256": sha, "size": size})

    def fake_copy(src, dst, *a, **k):
        d = os.path.normpath(dst)
        if d.startswith(proj + os.sep):  # Sicherung im Projekt (original/...) - ignorieren
            return dst
        r = rel_game(d)
        if not r:
            raise core.NHError(f"Ziel außerhalb des Spielordners: {dst}")
        if os.path.normpath(src).startswith(game + os.sep):  # Original zurueck (nur restore/test) - nicht erwartet
            raise core.NHError(f"install.py kopiert eine Spieldatei: {src}")
        sha, size = stage(src=src)
        add({"kind": "file", "path": r, "sha256": sha, "size": size})
        return dst

    class FakeShutil:
        copyfile = staticmethod(fake_copy)
        copy2 = staticmethod(fake_copy)
        copy = staticmethod(fake_copy)

    real_makedirs, real_remove = os.makedirs, os.remove
    inst.patch = fake_patch
    inst.shutil = FakeShutil
    inst_os_makedirs = lambda *a, **k: None  # noqa: E731
    old_argv = sys.argv
    try:
        os.makedirs = inst_os_makedirs
        os.remove = lambda *a, **k: (_ for _ in ()).throw(core.NHError("install.py wollte löschen"))
        sys.argv = ["install.py", "normal"]
        inst.main()
    finally:
        os.makedirs, os.remove, sys.argv = real_makedirs, real_remove, old_argv
    if not files:
        raise core.NHError("install.py hat nichts eingespielt")
    return files


def seed_dev_game(project, game_dir, man, log=print):
    """Einmalig auf dem Entwickler-PC: Spiel ist schon per install.py gemoddet - Originale aus project/original
    als Sicherung uebernehmen, neue Dateien als 'neu' merken, Stand eintragen."""
    g = core.Game(game_dir)
    st = g.state()
    if st.get("files"):
        return False
    orig_dir = os.path.join(project, "original")
    new_files, known = [], {}
    for e in man["files"]:
        if e["kind"] != "file":
            continue
        known[e["path"]] = [e["sha256"]]
        src = os.path.join(orig_dir, os.path.basename(e["path"]))
        bak = os.path.join(g.sd, "orig", *e["path"].split("/"))
        if os.path.isfile(src):
            os.makedirs(os.path.dirname(bak), exist_ok=True)
            shutil.copy2(src, bak)
            log(f"Original übernommen: {e['path']}")
        else:
            new_files.append(e["path"])
    st.update(version=man.get("version", ""), enabled=True, new_files=new_files, known=known,
              files={core.entry_id(e): e["sha256"] for e in man["files"]})
    g.save_state(st)
    return True


# ------------------------------------------------------------------ GitHub
def _upload(upload_url, token, name, path, progress=None):
    base = upload_url.split("{")[0]
    url = base + "?" + urllib.parse.urlencode({"name": name})
    size = os.path.getsize(path)

    def body():
        done = 0
        with open(path, "rb") as f:
            while True:
                b = f.read(1 << 20)
                if not b:
                    return
                done += len(b)
                if progress:
                    progress(done, size)
                yield b
    req = core._req(url, token, body(), "POST",
                    {"Content-Type": "application/octet-stream", "Content-Length": str(size)})
    try:
        with urllib.request.urlopen(req, timeout=600) as r:
            return json.loads(r.read())
    except urllib.error.HTTPError as e:
        raise core.NHError(f"Hochladen von {name} fehlgeschlagen ({e.code}): "
                           f"{e.read().decode('utf-8', 'replace')[:200]}") from None


def publish(project, repo, token, version, notes, launcher_exe=None, progress=None, log=print):
    """Baut das Update aus dem Projekt und veröffentlicht es als GitHub-Release (erst Entwurf, am Ende frei)."""
    if not token:
        raise core.NHError("Kein GitHub-Schlüssel eingetragen")
    if not repo or "/" not in repo:
        raise core.NHError("GitHub-Repository fehlt (Form: name/repo)")
    staging = os.path.join(core.home_dir(), "staging")
    log("sammle Inhalte aus install.py ...")
    files = collect(project, staging)
    log(f"{len(files)} Dateien, zusammen {core.mb(sum(e['size'] for e in files))}")
    old = {}
    try:
        prev, _ = core.fetch_latest_manifest(repo, offline=False)
        for e in prev["files"]:
            old[e["sha256"]] = e["url"]
        if prev.get("launcher"):
            old[prev["launcher"]["sha256"]] = prev["launcher"]["url"]
        log(f"vorheriges Update {prev.get('version')}: unveraenderte Dateien werden nicht neu hochgeladen")
    except core.NHError as ex:
        log(f"kein vorheriges Update ({ex})")
    man = {"format": core.FORMAT, "version": version, "notes": notes,
           "date": datetime.datetime.now().strftime("%Y-%m-%d %H:%M"), "files": files}
    uploads = {}
    for e in files:
        if e["sha256"] in old:
            e["url"] = old[e["sha256"]]
        else:
            uploads[e["sha256"]] = os.path.join(staging, e["sha256"])
    if launcher_exe and os.path.isfile(launcher_exe):
        lsha = core.sha256_file(launcher_exe)
        man["launcher"] = {"sha256": lsha, "size": os.path.getsize(launcher_exe)}
        if lsha in old:
            man["launcher"]["url"] = old[lsha]
        else:
            uploads[lsha] = launcher_exe
    rel = core.http_json(f"{core.API}/repos/{repo}/releases", token,
                         {"tag_name": version, "name": f"Ninja Heroes {version}", "body": notes or version,
                          "draft": True})
    log(f"Release-Entwurf {version} angelegt, lade {len(uploads)} Dateien hoch")
    total = sum(os.path.getsize(p) for p in uploads.values()) or 1
    done = 0
    urls = {}
    for sha, p in uploads.items():
        name = f"c_{sha[:16]}"
        sz = os.path.getsize(p)
        a = _upload(rel["upload_url"], token, name, p,
                    (lambda x, s, base=done: progress(base + x, total, name)) if progress else None)
        urls[sha] = a["browser_download_url"]
        done += sz
        log(f"hochgeladen: {name} ({core.mb(sz)})")
    for e in files:
        e.setdefault("url", urls.get(e["sha256"]))
    if "launcher" in man:
        man["launcher"].setdefault("url", urls.get(man["launcher"]["sha256"]))
    mp = os.path.join(staging, "manifest.json")
    with open(mp, "w", encoding="utf-8") as f:
        json.dump(man, f, indent=1)
    _upload(rel["upload_url"], token, "manifest.json", mp)
    core.http_json(f"{core.API}/repos/{repo}/releases/{rel['id']}", token, {"draft": False}, "PATCH")
    log(f"Update {version} veröffentlicht")
    return man


def build_offline(project, out_dir, version, notes="", progress=None, log=print):
    """Offline-Paket (Ordner core.PAKET_DIR): manifest.json + je Datei <sha256>, ohne Internet installierbar."""
    staging = os.path.join(core.home_dir(), "staging")
    log("sammle Inhalte aus install.py ...")
    files = collect(project, staging)
    if os.path.isdir(out_dir):
        shutil.rmtree(out_dir)
    os.makedirs(out_dir)
    for i, e in enumerate(files):
        dst = os.path.join(out_dir, e["sha256"])
        if not os.path.isfile(dst):
            shutil.copyfile(os.path.join(staging, e["sha256"]), dst)
        if progress:
            progress(i + 1, len(files), os.path.basename(e.get("inner") or e["path"]))
    man = {"format": core.FORMAT, "version": version, "notes": notes,
           "date": datetime.datetime.now().strftime("%Y-%m-%d %H:%M"), "files": files}
    with open(os.path.join(out_dir, "manifest.json"), "w", encoding="utf-8") as f:
        json.dump(man, f, indent=1)
    log(f"Offline-Paket {version}: {len(files)} Dateien, {core.mb(sum(e['size'] for e in files))}")
    return man
