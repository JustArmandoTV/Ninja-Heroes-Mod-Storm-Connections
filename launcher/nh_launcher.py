"""Ninja-Heroes-Launcher (Fenster). Design folgt spaeter - hier nur Aufbau und Funktion.

Hauptfenster: Spielen / Updates / Einstellungen / Beenden.
Strg+Umschalt+E: Entwickler-Bereich (Update hochladen).
"""
import os
import queue
import re
import sys
import threading
import tkinter as tk
import traceback
from tkinter import filedialog, messagebox, ttk

import nh_core as core
import nh_ui

TITLE = "Ninja Heroes"
LAUNCHER_VERSION = "1.0"


class Worker:
    """Fuehrt eine Aufgabe im Hintergrund aus; Rueckmeldungen laufen über eine Warteschlange ins Fenster."""

    def __init__(self, app):
        self.app, self.q, self.busy = app, queue.Queue(), False

    def run(self, fn, done=None, loading=None):
        if self.busy:
            return False
        self.busy = True
        self.app.set_busy(True)
        if loading:
            self.app.ui.show_loading(loading)

        def body():
            try:
                res = fn()
                self.q.put(("done", done, res, None))
            except core.NHError as ex:
                self.q.put(("done", done, None, str(ex)))
            except Exception as ex:  # unerwartet: Text + Log
                core_log(traceback.format_exc())
                self.q.put(("done", done, None, f"Unerwarteter Fehler: {ex}"))
        threading.Thread(target=body, daemon=True).start()
        return True

    def progress(self, cur, total, text=""):
        self.q.put(("prog", cur, total, text))

    def log(self, text):
        self.q.put(("log", text))

    def pump(self):
        try:
            while True:
                m = self.q.get_nowait()
                if m[0] == "prog":
                    self.app.show_progress(*m[1:])
                elif m[0] == "log":
                    self.app.show_log(m[1])
                else:
                    _, done, res, err = m
                    self.busy = False
                    self.app.ui.hide_loading()
                    self.app.set_busy(False)
                    if err:
                        self.app.status(err, error=True)
                    elif done:
                        done(res)
        except queue.Empty:
            pass
        self.app.root.after(100, self.pump)


def core_log(text):
    try:
        with open(os.path.join(core.home_dir(), "launcher.log"), "a", encoding="utf-8") as f:
            f.write(text.rstrip() + "\n")
    except OSError:
        pass


class App:
    def __init__(self, root):
        self.root = root
        self.cfg = core.load_cfg()
        self.man = None          # neuestes Manifest (online)
        self.diff = None         # abweichende Eintraege
        self.devwin = None
        self.w = Worker(self)
        root.protocol("WM_DELETE_WINDOW", self.quit)
        self.ui = nh_ui.Stage(root, [("play", "Spielen", self.play), ("upd", "Nach Updates suchen", self.check),
                                     ("set", "Einstellungen", self.settings), ("quit", "Beenden", self.quit)], TITLE,
                              core.home_dir())
        self.ui.on_close = self.quit
        root.bind("<Control-Shift-E>", lambda e: self.dev())
        root.bind("<Control-Shift-e>", lambda e: self.dev())

        self.w.pump()
        root.after(200, self.startup)
        root.after(600, self.ui.start_music)

    # ------------------------------------------------------------ Anzeige
    def status(self, text, error=False):
        self.ui.set_status(text, error)
        core_log(("FEHLER: " if error else "") + text)

    def show_progress(self, cur, total, text):
        self.ui.set_progress(0 if not total else cur / total, text)

    def show_log(self, text):
        core_log(text)
        if self.devwin and self.devwin.winfo_exists():
            self.devwin.add_log(text)

    def set_busy(self, busy):
        for k in ("play", "upd", "set"):
            self.ui.set_enabled(k, not busy)
        if not busy:
            self.ui.set_progress(0, "")

    def repo(self):
        if core.offline_dir():  # Offline-Paket neben der EXE
            return "(Offline-Paket)"
        return self.cfg.get("repo") or core.DEFAULT_REPO

    def game(self):
        return core.Game(self.cfg["game_dir"])

    def refresh_version(self):
        inst = "-"
        try:
            st = self.game().state()
            inst = (st.get("version") or "-") + ("" if st.get("enabled") or not st.get("version") else " (Mod aus)")
        except core.NHError:
            pass
        online = self.man.get("version") if self.man else "?"
        self.ui.set_version(f"Installiert: {inst}   \u00b7   Neueste Version: {online}   \u00b7   Launcher {LAUNCHER_VERSION}")

    # ------------------------------------------------------------ Start
    def startup(self):
        if not core.valid_game_dir(self.cfg.get("game_dir")):
            d = core.find_game_dir()
            if d:
                self.cfg["game_dir"] = d
                core.save_cfg(self.cfg)
        if not core.valid_game_dir(self.cfg.get("game_dir")):
            self.status("Spielordner nicht gefunden - bitte unter Einstellungen wählen.", error=True)
            self.refresh_version()
            return
        self.refresh_version()
        if self.cfg.get("auto_check") and self.repo():
            self.check()
        elif not self.repo():
            self.status("Noch kein Update-Ort eingerichtet.")
        else:
            self.status("Bereit.")

    # ------------------------------------------------------------ Updates
    def check(self, then=None):
        if not self.repo():
            self.status("Noch kein Update-Ort eingerichtet (GitHub-Repository).", error=True)
            return
        if self.diff:  # Update bekannt -> Knopf installiert
            return self.install(then)
        self.status("Suche nach Updates ...")

        def job():
            man, _ = core.fetch_latest_manifest(self.repo())
            g = self.game()
            if g.quick_current(man):
                return man, []
            self.w.progress(0, 1, "prüfe Spieldateien ...")
            diff = g.differences(man, lambda i, n, t: self.w.progress(i, n, f"prüfe {t}"))
            if not diff:
                g.mark_current(man)
            return man, diff

        def done(res):
            self.man, diff = res
            self.diff = diff or None
            self.refresh_version()
            if core.launcher_update_needed(self.man):
                if messagebox.askyesno(TITLE, "Es gibt einen neuen Launcher. Jetzt aktualisieren?\n"
                                              "(Der Launcher startet danach neu.)"):
                    return self.update_launcher()
            st = self.game().state()
            if not st.get("enabled") and st.get("version") and not diff:
                self.status("Ninja Heroes ist ausgeschaltet (Einstellungen > Mod an).")
            elif diff:
                size = sum(e["size"] for e in diff if not self.game().cached(e))
                self.status(f"Update {self.man.get('version')} verfügbar ({len(diff)} Dateien, "
                            f"Download ca. {core.mb(size)}).\n{self.man.get('notes') or ''}".strip())
                self.ui.set_label("upd", "Update installieren")
                if then:
                    then()
            else:
                self.status(f"Ninja Heroes ist aktuell ({self.man.get('version')}).")
                self.ui.set_label("upd", "Nach Updates suchen")
                if then:
                    then()
        self.w.run(job, done)

    def install(self, then=None, man=None):
        man = man or self.man
        if core.game_running():
            self.status("Das Spiel läuft - bitte erst beenden, dann installieren.", error=True)
            return
        self.status(f"Installiere {man.get('version')} ...")

        def job():
            g = self.game()
            diff = g.differences(man, lambda i, n, t: self.w.progress(i, n, f"prüfe {t}"))
            core.download_needed(g, man, diff, self.w.progress, self.w.log)
            self.w.progress(0, 1, "spiele ein (Archive neu bauen kann einige Minuten dauern) ...")
            g.apply(man, self.w.progress, self.w.log)
            return man

        def done(m):
            self.diff = None
            self.ui.set_label("upd", "Nach Updates suchen")
            self.refresh_version()
            self.status(f"Ninja Heroes {m.get('version')} ist installiert.")
            if then:
                then()
        self.w.run(job, done, "Ninja Heroes wird installiert")

    def update_launcher(self):
        def job():
            core.self_update(self.man, self.w.progress)

        def done(_):
            self.ui.music.close()
            self.root.destroy()
        self.status("Lade neuen Launcher ...")
        self.w.run(job, done, "Neuer Launcher wird geladen")

    # ------------------------------------------------------------ Spielen
    def play(self):
        if not core.valid_game_dir(self.cfg.get("game_dir")):
            self.status("Spielordner nicht gefunden - bitte unter Einstellungen wählen.", error=True)
            return
        if core.game_running():
            self.status("Das Spiel läuft bereits.")
            return
        if self.diff and self.game().state().get("enabled", True):
            if messagebox.askyesno(TITLE, f"Update {self.man.get('version')} zuerst installieren?"):
                return self.install(self.launch)
        self.launch()

    def launch(self):
        try:
            core.start_game()
            self.status("Spiel wird \u00fcber Steam gestartet ...")
            self.ui.fade_out_music()
            self.root.after(4000, self.ui.minimize)
        except OSError as ex:
            self.status(f"Steam konnte nicht gestartet werden: {ex}", error=True)

    # ------------------------------------------------------------ Einstellungen
    def settings(self):
        Settings(self)

    def dev(self):
        if self.devwin and self.devwin.winfo_exists():
            self.devwin.lift()
        else:
            self.devwin = DevWindow(self)

    def quit(self):
        if self.w.busy and not messagebox.askyesno(TITLE, "Es läuft noch eine Aufgabe. Trotzdem beenden?\n"
                                                         "(Ein abgebrochenes Update wird beim nächsten Mal neu "
                                                         "eingespielt.)"):
            return
        self.ui.music.close()
        self.root.destroy()


class Settings(tk.Toplevel):
    def __init__(self, app):
        super().__init__(app.root)
        self.app = app
        self.title("Einstellungen")
        self.resizable(False, False)
        self.transient(app.root)
        f = tk.Frame(self, padx=14, pady=12)
        f.pack(fill="both")
        tk.Label(f, text="Spielordner (Naruto x Boruto Storm Connections):", anchor="w").grid(row=0, column=0,
                                                                                          columnspan=3, sticky="w")
        self.v_dir = tk.StringVar(value=app.cfg.get("game_dir", ""))
        ttk.Entry(f, textvariable=self.v_dir, width=60).grid(row=1, column=0, sticky="we")
        ttk.Button(f, text="Wählen ...", command=self.pick).grid(row=1, column=1, padx=4)
        ttk.Button(f, text="Suchen", command=self.find).grid(row=1, column=2)
        self.v_auto = tk.BooleanVar(value=app.cfg.get("auto_check", True))
        ttk.Checkbutton(f, text="Beim Start automatisch nach Updates suchen", variable=self.v_auto).grid(
            row=2, column=0, columnspan=3, sticky="w", pady=(10, 0))
        self.lbl_mod = tk.Label(f, text="", anchor="w")
        self.lbl_mod.grid(row=3, column=0, sticky="w", pady=(12, 0))
        self.b_mod = ttk.Button(f, text="", command=self.toggle_mod)
        self.b_mod.grid(row=3, column=1, columnspan=2, sticky="we", pady=(12, 0))
        ttk.Button(f, text="Spieldateien prüfen", command=self.verify).grid(row=4, column=1, columnspan=2,
                                                                             sticky="we", pady=(6, 0))
        bb = tk.Frame(f)
        bb.grid(row=5, column=0, columnspan=3, sticky="e", pady=(14, 0))
        ttk.Button(bb, text="Speichern", command=self.save).pack(side="left", padx=4)
        ttk.Button(bb, text="Abbrechen", command=self.destroy).pack(side="left")
        self.update_mod()
        nh_ui.dark_window(self)

    def pick(self):
        d = filedialog.askdirectory(parent=self, title="Spielordner wählen", initialdir=self.v_dir.get() or None)
        if d:
            self.v_dir.set(os.path.normpath(d))

    def find(self):
        d = core.find_game_dir()
        if d:
            self.v_dir.set(d)
        else:
            messagebox.showinfo(TITLE, "Spiel in den Steam-Bibliotheken nicht gefunden.", parent=self)

    def update_mod(self):
        try:
            st = core.Game(self.app.cfg["game_dir"]).state()
        except core.NHError:
            self.lbl_mod.config(text="Ninja Heroes: Spielordner fehlt")
            self.b_mod.config(text="Mod an/aus", state="disabled")
            return
        if not st.get("files"):
            self.lbl_mod.config(text="Ninja Heroes: nicht installiert")
            self.b_mod.config(text="Mod an (installieren)", state="normal")
        elif st.get("enabled"):
            self.lbl_mod.config(text=f"Ninja Heroes: AN ({st.get('version')})")
            self.b_mod.config(text="Mod aus (Original-Spiel)", state="normal")
        else:
            self.lbl_mod.config(text=f"Ninja Heroes: AUS ({st.get('version')})")
            self.b_mod.config(text="Mod an", state="normal")

    def save(self):
        d = self.v_dir.get().strip()
        if d and not core.valid_game_dir(d):
            messagebox.showerror(TITLE, f"In diesem Ordner liegt kein {core.GAME_EXE}.", parent=self)
            return
        self.app.cfg.update(game_dir=d, auto_check=bool(self.v_auto.get()))
        core.save_cfg(self.app.cfg)
        self.app.refresh_version()
        self.destroy()

    def toggle_mod(self):
        a = self.app
        if a.w.busy:
            return
        if core.game_running():
            messagebox.showerror(TITLE, "Das Spiel läuft - bitte erst beenden.", parent=self)
            return
        g = a.game()
        st = g.state()
        if st.get("files") and st.get("enabled"):
            if not messagebox.askyesno(TITLE, "Ninja Heroes ausschalten? Das Spiel wird auf die Original-Dateien "
                                              "zurückgesetzt. Dein Spielstand bleibt erhalten.", parent=self):
                return
            a.status("Schalte Ninja Heroes aus ...")

            def job():
                g.disable(a.w.progress, a.w.log)

            def done(_):
                a.diff = None
                a.refresh_version()
                a.status("Ninja Heroes ist aus. Das Spiel startet im Original.")
                if self.winfo_exists():
                    self.update_mod()
            a.w.run(job, done, "Original-Spiel wird hergestellt")
        else:
            man = g.local_manifest() if st.get("files") else None
            if man and (not a.man or a.man.get("version") == man.get("version")):
                a.install(lambda: self.winfo_exists() and self.update_mod(), man)
            elif a.man:
                a.install(lambda: self.winfo_exists() and self.update_mod())
            else:
                a.check(then=lambda: a.diff and a.install(lambda: self.winfo_exists() and self.update_mod()))

    def verify(self):
        a = self.app
        man = a.man or a.game().local_manifest()
        if not man:
            messagebox.showinfo(TITLE, "Noch kein Update bekannt - erst nach Updates suchen.", parent=self)
            return
        a.status("Prüfe Spieldateien ...")

        def job():
            return a.game().differences(man, lambda i, n, t: a.w.progress(i, n, f"prüfe {t}"))

        def done(diff):
            a.man, a.diff = man, diff or None
            if diff:
                a.ui.set_label("upd", "Update installieren")
                a.status(f"{len(diff)} Dateien weichen ab - 'Update installieren' repariert sie.")
            else:
                a.game().mark_current(man)
                a.status("Alle Ninja-Heroes-Dateien sind in Ordnung.")
        a.w.run(job, done, "Spieldateien werden geprüft")


class DevWindow(tk.Toplevel):
    """Nur für den Entwickler: Update aus dem Projekt bauen und bei GitHub veröffentlichen."""

    def __init__(self, app):
        super().__init__(app.root)
        self.app = app
        self.title("Entwickler: Update hochladen")
        self.geometry("680x520")
        f = tk.Frame(self, padx=12, pady=10)
        f.pack(fill="both", expand=True)
        cfg = app.cfg
        proj = cfg.get("dev_project") or self.guess_project()
        self.v_proj = tk.StringVar(value=proj)
        self.v_repo = tk.StringVar(value=cfg.get("repo", ""))
        self.v_tok = tk.StringVar()
        self.v_ver = tk.StringVar(value=self.guess_version(proj))
        r = 0
        for label, var, extra in (("Projektordner", self.v_proj, "pick"), ("GitHub-Repository (name/repo)", self.v_repo, None),
                                  ("GitHub-Schlüssel", self.v_tok, "tok"), ("Version", self.v_ver, None)):
            tk.Label(f, text=label, anchor="w").grid(row=r, column=0, sticky="w")
            e = ttk.Entry(f, textvariable=var, width=52, show="*" if extra == "tok" else "")
            e.grid(row=r, column=1, sticky="we", pady=2)
            if extra == "pick":
                ttk.Button(f, text="...", width=3, command=self.pick).grid(row=r, column=2)
            if extra == "tok":
                self.lbl_tok = tk.Label(f, text="gespeichert" if core.get_token(cfg) else "fehlt", fg="#9a9080")
                self.lbl_tok.grid(row=r, column=2, padx=4)
            r += 1
        tk.Label(f, text="Was ist neu?", anchor="w").grid(row=r, column=0, sticky="nw")
        self.t_notes = tk.Text(f, height=4, width=52)
        self.t_notes.grid(row=r, column=1, columnspan=2, sticky="we", pady=2)
        r += 1
        bb = tk.Frame(f)
        bb.grid(row=r, column=0, columnspan=3, sticky="we", pady=6)
        ttk.Button(bb, text="Speichern", command=self.store).pack(side="left", padx=2)
        ttk.Button(bb, text="Update hochladen", command=self.publish).pack(side="left", padx=2)
        ttk.Button(bb, text="Spiel als installiert übernehmen", command=self.seed).pack(side="left", padx=2)
        r += 1
        self.t_log = tk.Text(f, height=12, state="disabled", bg="#f4f4f4")
        self.t_log.grid(row=r, column=0, columnspan=3, sticky="nsew")
        f.columnconfigure(1, weight=1)
        f.rowconfigure(r, weight=1)
        nh_ui.dark_window(self)

    @staticmethod
    def guess_project():
        p = os.path.join(os.path.expanduser("~"), "Desktop", "NSUNS4 Engine", "ninja_heroes")
        return p if os.path.isfile(os.path.join(p, "install.py")) else ""

    @staticmethod
    def guess_version(proj):
        try:
            txt = open(os.path.join(proj, "NOTIZEN.md"), encoding="utf-8").read()
            v = re.findall(r"^## (v\d+[a-z]?)\b", txt, re.M)
            return v[-1] if v else ""
        except OSError:
            return ""

    def pick(self):
        d = filedialog.askdirectory(parent=self, title="Projektordner (mit install.py)")
        if d:
            self.v_proj.set(os.path.normpath(d))
            self.v_ver.set(self.guess_version(d))

    def add_log(self, text):
        self.t_log.config(state="normal")
        self.t_log.insert("end", text + "\n")
        self.t_log.see("end")
        self.t_log.config(state="disabled")

    def store(self):
        cfg = self.app.cfg
        cfg["dev_project"] = self.v_proj.get().strip()
        cfg["repo"] = self.v_repo.get().strip().strip("/")
        if self.v_tok.get().strip():
            core.set_token(cfg, self.v_tok.get())
            self.v_tok.set("")
        core.save_cfg(cfg)
        self.lbl_tok.config(text="gespeichert" if core.get_token(cfg) else "fehlt")
        self.add_log("Einstellungen gespeichert")
        return cfg

    def publish(self):
        cfg = self.store()
        a = self.app
        ver, notes = self.v_ver.get().strip(), self.t_notes.get("1.0", "end").strip()
        if not re.fullmatch(r"[A-Za-z0-9._-]+", ver or ""):
            messagebox.showerror(TITLE, "Version fehlt oder enthält Leerzeichen/Sonderzeichen.", parent=self)
            return
        if not messagebox.askyesno(TITLE, f"Update {ver} aus\n{cfg['dev_project']}\nbei GitHub ({cfg['repo']}) "
                                          "veröffentlichen? Alle Spieler bekommen es danach.", parent=self):
            return
        import nh_dev

        def job():
            return nh_dev.publish(cfg["dev_project"], cfg["repo"], core.get_token(cfg), ver, notes, core.own_exe(),
                                  a.w.progress, a.w.log)

        def done(man):
            a.man, a.diff = man, None
            a.status(f"Update {ver} veröffentlicht.")
            a.refresh_version()
        a.status(f"Lade Update {ver} hoch ...")
        a.w.run(job, done, "Update wird hochgeladen")

    def seed(self):
        """Entwickler-PC: Spiel wurde per install.py gemoddet -> Stand + Originale für Mod an/aus übernehmen."""
        cfg = self.store()
        a = self.app
        import nh_dev

        def job():
            files = nh_dev.collect(cfg["dev_project"], os.path.join(core.home_dir(), "staging"))
            man = {"format": core.FORMAT, "version": self.v_ver.get().strip() or "lokal", "files": files}
            g = a.game()
            diff = g.differences(man)
            if diff:
                raise core.NHError(f"{len(diff)} Dateien im Spiel entsprechen nicht dem Projekt - erst install.py")
            # Cache fuellen, damit 'Mod an' ohne Netz geht
            for e in files:
                src = os.path.join(core.home_dir(), "staging", e["sha256"])
                if not g.cached(e):
                    import shutil
                    shutil.copyfile(src, g.cache(e["sha256"]))
            fresh = nh_dev.seed_dev_game(cfg["dev_project"], g.dir, man, a.w.log)
            g.mark_current(man)
            return fresh

        def done(fresh):
            a.refresh_version()
            a.status("Spiel als installiert übernommen." if fresh else "Stand aktualisiert (war schon übernommen).")
        a.w.run(job, done, "Stand wird übernommen")


def selftest():
    """--selftest: Entwickler-Weg ohne Fenster prüfen (Inhalte sammeln + mit Spiel vergleichen)."""
    import nh_dev
    out = []
    try:
        cfg = core.load_cfg()
        game = cfg.get("game_dir") if core.valid_game_dir(cfg.get("game_dir")) else core.find_game_dir()
        proj = cfg.get("dev_project") or DevWindow.guess_project()
        files = nh_dev.collect(proj, os.path.join(core.home_dir(), "staging"))
        man = {"format": core.FORMAT, "version": "selftest", "files": files}
        diff = core.Game(game).differences(man)
        out.append(f"Dateien {len(files)}, abweichend {len(diff)}, Spiel läuft {core.game_running()}")
        out.append("OK" if not diff else "ABWEICHUNG")
    except Exception:
        out.append(traceback.format_exc())
    with open(os.path.join(core.home_dir(), "selftest.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")


def main():
    if "--selftest" in sys.argv:
        return selftest()
    root = tk.Tk()
    try:
        ico = os.path.join(getattr(sys, "_MEIPASS", os.path.dirname(os.path.abspath(__file__))), "nh.ico")
        if os.path.isfile(ico):
            root.iconbitmap(ico)
    except tk.TclError:
        pass
    App(root)
    root.mainloop()


if __name__ == "__main__":
    main()
