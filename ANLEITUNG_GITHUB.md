# Ninja Heroes auf GitHub – Schritt für Schritt

Ziel: Spieler laden einmal den Launcher, danach kommen alle Updates automatisch.
So funktioniert es: Du lädst ein Update im Launcher hoch, und der Launcher macht daraus ein **GitHub-Release**
(`manifest.json` + alle geänderten Dateien + neuer Launcher). Die Launcher der Spieler fragen dort nach.

---

## 1. GitHub-Konto (einmalig)

1. https://github.com öffnen → **Sign up** → Konto anlegen und die E-Mail bestätigen.

## 2. Repository anlegen (einmalig) – ERLEDIGT

1. Oben rechts **+** → **New repository**.
2. **Repository name**: `Ninja-Heroes-Mod-Storm-Connections`.
3. **Public** wählen. Das ist wichtig: Bei „Private“ können die Launcher der Spieler nichts herunterladen.
4. Kein Häkchen bei „Add a README“ setzen (README ist schon im Ordner).
5. **Create repository**.
6. ERLEDIGT: `JustArmandoTV/Ninja-Heroes-Mod-Storm-Connections` ist fest im Launcher eingetragen (14.12.2026).

## 3. Quellcode hochladen (dieser Ordner)

Am einfachsten mit **GitHub Desktop** (https://desktop.github.com):

1. Installieren und mit dem GitHub-Konto anmelden.
2. **File → Add local repository…** → diesen Ordner `Ninja Heroes GitHub` wählen.
   Kommt „this directory does not appear to be a Git repository“, dann auf **create a repository** klicken
   und danach **Create repository**.
3. Links unten bei „Summary“ z. B. `Ninja Heroes v89` eintragen → **Commit to main**.
4. Das Repository gibt es schon (Schritt 2). Deshalb **nicht** „Publish repository“, sondern:
   **Repository → Repository settings… → Remote** → bei „Primary remote repository (origin)“
   `https://github.com/JustArmandoTV/Ninja-Heroes-Mod-Storm-Connections.git` eintragen → **Save**.
5. Oben auf **Push origin** (bzw. „Publish branch“) klicken.

Ohne Programm geht es auch: Auf der Repository-Seite **„uploading an existing file“** anklicken und den
**Inhalt** des Ordners hineinziehen (nicht den Ordner selbst) → **Commit changes**.

Später, nach neuen Versionen, schickt dir der Entwickler (ich) einen neuen Stand in diesen Ordner. Dann in
GitHub Desktop **Commit** → **Push origin**.

## 4. GitHub-Schlüssel für den Launcher (einmalig)

Der Launcher braucht einen Schlüssel, um Releases anlegen zu dürfen.

1. GitHub → oben rechts Profilbild → **Settings** → ganz unten links **Developer settings**
   → **Personal access tokens** → **Fine-grained tokens** → **Generate new token**.
2. **Token name**: `Ninja Heroes Launcher`, **Expiration**: z. B. 1 Jahr.
3. **Repository access**: **Only select repositories** → `Ninja-Heroes-Mod-Storm-Connections`.
4. **Permissions → Repository permissions → Contents: Read and write**. „Metadata: Read-only“ wird automatisch gesetzt.
5. **Generate token**. Den Schlüssel (beginnt mit `github_pat_`) sofort kopieren; GitHub zeigt ihn nur einmal.

**Den Schlüssel nirgends hinschreiben und nicht im Chat schicken.** Er kommt nur in den Launcher (Schritt 5),
der ihn verschlüsselt (Windows-DPAPI) speichert.

## 5. Update hochladen (bei jeder neuen Version)

Voraussetzung: Die neue Version ist auf deinem PC installiert (`install.py` „fertig: normal“), und das Spiel ist zu.

1. `Ninja Heroes Launcher.exe` (Desktop) starten.
2. **Strg + Umschalt + E** drücken. Das Fenster „Entwickler: Update hochladen“ öffnet sich.
3. Ausfüllen:
   - **Projektordner**: `…\Desktop\NSUNS4 Engine\ninja_heroes` (ist meist schon eingetragen)
   - **GitHub-Repository (name/repo)**: `JustArmandoTV/Ninja-Heroes-Mod-Storm-Connections`
   - **GitHub-Schlüssel**: den Schlüssel aus Schritt 4 einfügen
   - **Version**: z. B. `v89` (wird aus NOTIZEN.md vorgeschlagen)
   - **Was ist neu?**: kurzer Text für die Spieler
4. **Speichern**: Der Schlüssel wird verschlüsselt gespeichert; danach steht „gespeichert“ neben dem Feld.
5. **Nur beim allerersten Mal:** **„Spiel als installiert übernehmen“**. Damit weiß der Launcher, dass dein Spiel
   schon gemoddet ist, und Mod an/aus funktioniert.
6. **Update hochladen** → mit **Ja** bestätigen. Der Launcher sammelt alle Mod-Dateien (ca. 335 MB beim ersten Mal,
   später nur Geänderte) und lädt sie mit dem Launcher selbst als Release hoch. Das dauert je nach Leitung einige Minuten.
7. Am Ende steht im Fenster **„Update v89 veröffentlicht“**. Auf GitHub siehst du es unter **Releases**.

## 6. Was Spieler tun

- Einmal `Ninja Heroes Launcher.exe` aus deinen **Releases** herunterladen (oder du schickst sie ihnen).
- Der Launcher meldet beim Start „Update … verfügbar“ → **Update installieren** → **Spielen**.
- Gibt es einen neuen Launcher, fragt er selbst nach und tauscht sich aus.

---

### Wichtig

- **Public** ist Pflicht für die Updates (Schritt 2).
- Der Schlüssel gehört nur in den Launcher. Ist er doch einmal irgendwo gelandet: auf GitHub unter
  Fine-grained tokens **Delete** und einen neuen anlegen.
- Liegt neben einem Launcher der Ordner „Ninja Heroes Paket“, installiert dieser Launcher aus dem Paket statt von
  GitHub (für den Test-PC ohne Internet). Für normale Updates den Ordner entfernen.
