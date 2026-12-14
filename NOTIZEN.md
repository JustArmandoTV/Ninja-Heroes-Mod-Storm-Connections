# Ninja Heroes – Notizen (Storm Connections, Assets aus Storm 4)

Ziel: Open-World-Coop/PvP-Map in Connections mit Storm-4-Assets, alles nativ.
Schritt 1: neuer Hauptmenü-Punkt **„Ninja Heroes“** mit Storm-4-Abenteuer-Hintergrund.

## Entscheidungen (2026-11-29)
- Position: Geschichte → Besondere Geschichte → **Ninja Heroes** → Freier Kampf → Online-Kampf → Sammlung
- Hintergrund: Storm-4-Hauptspiel-Abenteuer (`CCD_STAGE_MODESEL_ADV`, Naruto-Animation `modesel_adv00_*00`), nicht Road to Boruto
- Logo: aus nativen Buchstaben vorhandener Logos zusammensetzen
- EXE-Änderungen: nur über Proxy-DLL neben `NSUNSC.exe` (EXE bleibt unverändert)

## Pfade
- Connections: `D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS`
- Storm 4: `C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4`
- Tools: `Desktop\Naruto Storm Impact\tools` (cpk_list, cpk_extract, xfbin_dump, …) – funktionieren mit Connections

## Menü (Flash) – `data/ui/flash/OTHER/modesel/modesel.gfx` (lose Datei)
- Klasse `script.modesel.all_nut`, Enum `SELECT_GAME_MODE_*`:
  HISTORY 0, SPECIAL_STORY 1, FREE_BATTLE 2, NETWORK 3, COLLECTION 4, NET_FES 5 (= SELECT_MAX), DICTIONARY, SUB_MENU, SPECIAL_CHALLENGE, RETURN, NUM
- Hoch/Runter: `m_select = (m_select ± 1 + SELECT_MAX) % SELECT_MAX` → Reihenfolge = Enum-Reihenfolge
- `ChangeGameModeLabel(i)`: setzt `all_modesel.mc_mode` auf Label `story`/`collect`/`network`/`freebtl` (`adv2` für R2B-Variante)
- Übergabe an EXE: `SetSelectModeBack(i)` (Hintergrund wechseln), `SetSelectMode(i)` + `SetEnterSelect(true)` (Modus starten)
- Logos: `modesel/<lang>/modesel_txt.gfx` + `modesel_txt_I1..IE.xfbin` (dataRegion)

## Hintergrund (3D) – Aufbau
- Jeder Menüpunkt = eigene Stage in `data/stage/StageInfo.bin.xfbin`:
  `CCD_STAGE_MODESEL_HIS/STR/BAT/NET/COL` → Objekte aus `data/stage/modesel_nsa.xfbin` (data1.cpk)
- Storm 4 identisch: `CCD_STAGE_MODESEL_ADV` → `modesel00_stage.xfbin`: `modesel_adv00_stage` + `modesel_adv00_ptc`
  (Storm-4-Datei: `patch/12/data.cpk` → `data/stage/modesel00_stage.xfbin`, StageInfo: `data/stage/WIN64/StageInfo.bin.xfbin`)
- Stage-IDs sind Hash-Werte (HIS 0x648e062a, STR 0x7c4d7a68, BAT 0xfdf5284b, NET 0xb176dfc6, COL 0xf9aa4ef0)

## Naruto + Kamera
- `data/ui/max/modesel/modesel00_r01.xfbin` (data3.cpk): Kamera/Anm `modesel_{his,spe,fbt,net,col}01_{ent,in,loop,out}`
- `modesel00_r00.xfbin` (Storm-4-Datei, in Connections noch vorhanden, aber ungenutzt) enthält `modesel_adv00_{ent,in,loop,out}00`
- Beide benutzen Naruto `c\2nrt\max\2nrtbod1.max` → Storm-4-Animation passt auf den Connections-Naruto

## EXE (NSUNSC.exe, RVAs)
- Stage-Tabelle Modus → Stage-Hash: `.data 0x200fd80` (u32 × 5: HIS, STR, BAT, NET, COL), danach 12 Byte Nullen
- Anzahl Modi: `.data 0x200fbf4` = 5 (Schleifen in 0x79b360, 0x79beae, 0x79bf33, 0x79cf5e, 0x79cf84 laden alle Stages vor)
- Hintergrund wechseln: 0x79c820(this, mode, flag) → Stage-Hash aus Tabelle, Naruto 0x561960(naruto, mode, phase)
- Naruto-Animation 0x561960: Name = `0x1882b10 + mode*0x200 + phase*0x80` (phase 0 ent, 1 in, 2 loop, 3 out),
  Datei immer `modesel00_r01.xfbin`; Lookup 0xae7b60(datei, name), Abspielen 0x12b0c70, danach 0x561240
- Platz hinter der Namenstabelle reicht NICHT für einen 6. Modus (bei 0x1883658 beginnt ein String) → DLL-Hook nötig
- Stage-ID-Registrierung (Lua/XML-Konstanten): 0xabf050 (`CCD_STAGE_MODESEL_*` mit double-Werten)
- `SetSelectModeBack`-String 0x18f8288, verwendet bei 0x78255b

## Umsetzungsplan Schritt 1
1. Daten: Storm-4-Abenteuer-Objekte (`modesel_adv00_stage`, `_ptc`, Texturen) als neue Stage-Datei in Connections; neuer StageInfo-Eintrag `CCD_STAGE_MODESEL_ADV`
2. Daten: `modesel_adv00_*00` (Kamera/Licht/Anm) in `modesel00_r01.xfbin` übernehmen
3. Flash: neuen Enum-Wert/Eintrag nach SPECIAL_STORY in `modesel.gfx`, Label + Logo „Ninja Heroes“
4. DLL: Modus-Anzahl 5→6, Stage-Tabelle um ADV erweitern (Index-Verschiebung beachten!), Naruto-Animationsnamen für neuen Modus, Auswahl-Aktion (vorerst nichts / Platzhalter)
5. Test im Spiel nach jedem Schritt

## Stand Schritt 1 (Daten) – gebaut, noch nicht im Spiel getestet
- Formate geprüft: xfbin-Version 0x79 (Chunks 121/122) und StageInfo-Version 1010 (Eintrag 0x130, Objekt 0xb0) in beiden Spielen gleich
- Stage-ID = CRC-32/BZIP2 vom StageInfo-Namen (`STAGE_MODESEL_HIS` → 0x648e062a) → neuer Eintrag `STAGE_MODESEL_ADV`
- CPKs sind `Sorted: 1` → keine neuen Dateien anhängen, nur vorhandene ersetzen (cpk_patch)
- `tools/xfbin_lib.py`: xfbin lesen/schreiben (byte-genauer Roundtrip geprüft), Seiten aus anderer xfbin übernehmen
- `build_stage.py` → `build/`: modesel_nsa.xfbin (+34 Storm-4-Seiten, ~19 MB), StageInfo (+STAGE_MODESEL_ADV), r01 (+4 Seiten adv00-Kamera/Naruto)
- `build_test.py` → `build_test/`: Testvariante ohne DLL – „Geschichte“ zeigt Storm-4-Abenteuer (Namen getauscht)
- `install.py [test|restore]`: patcht data1.cpk/data3.cpk (Sicherung *.orig)

- **Test 2026-11-29 (Testvariante): funktioniert perfekt** – Storm-4-Abenteuer-Bühne, Kamera und Naruto laufen in Connections
  (aktuell eingespielt: Testvariante! Vor/mit der DLL wieder `python install.py` = normale Variante)

## Schritt 2: Menüpunkt + DLL – eingespielt 2026-11-29, noch ungetestet
- EXE-Ablauf: Flash-Rückruf-Objekt (0x782030, Nr. in args+0x30): +0x10 SetSelectMode, +0x14 SetSelectModeBack,
  +0x18 Enter, +0x1c Closed, +0x20 Opened, +0x24 StartClose. Update 0x890fb0: ändert sich +0x14 →
  0x79c820(bg, alt, 4) + 0x79c820(bg, neu, 1); bei Enter switch(+0x10) 0..9, Wert 5 = NetFes
- Naruto-Phasen in 0x561960: 0 ent, 1 in, 3 loop, 4 out; Namenstabelle wird an 6 lea-Stellen benutzt (r15 = Basis)
- Logo-Frames in `modesel/<lang>/modesel_txt.gfx` (mc_mode): ult_adv=I4 (grünes Storm-4-„Abenteuer“, ungenutzt!),
  freebtl=I6, network=I8, collect=IA, story=IC, adv2=IE (Besondere Geschichte über all_modesel_b)
- messageInfo Connections: Eintrag 48 Byte (crc, ?, Zeiger Sprecher-Schlüssel, Sprecher, Text …), Text bei +24
- Native Texte: `Eptitle_03` = „Ninja Heroes“, `Eptext_03` = „Ein Spiel namens "Ninja Heroes" …“ (Lauftext)
- `build_modesel.py` → `build/ui/.../modesel.gfx`: NH = 20 im Flash, NhNav/NhOk neu, Logo vorerst Frame `ult_adv`
- `dll/ninjaheroes.c` → `dll/XInput9_1_0.dll` (x86_64-w64-mingw32-gcc): Stage-Tabelle[5]=ADV, Anzahl 6,
  neue Animations-Tabelle, Rückruf 20→5. Log: `ninjaheroes.log` neben NSUNSC.exe
- OK auf Ninja Heroes tut vorerst nichts
- Test 1: Absturz im Scaleform-Interpreter (exe+0xdfcb1d, Stapel-Unterlauf) → Fehler im Hoch/Runter-Bytecode
  (fehlendes getlocal_0 vor callproperty NhNav) + max_stack zu klein. Behoben.
- **Scaleform prüft Bytecode nicht!** Vor jedem Einspielen `tools/avm2_stackcheck.py` laufen lassen und
  Meldungen gegen das Original vergleichen (Original hat ~180 harmlose Meldungen; nur neue zählen)
- Crash-Dumps: `%LOCALAPPDATA%\CrashDumps\NSUNSC.exe.<pid>.dmp` (Kontext aus exception.ThreadContext lesen)

- **Test 2 (nach Fix): „Pure Perfektion“** – Menüpunkt, Hintergrund, Navigation funktionieren

## Schritt 3+ (Planung 2026-11-29) – Inhalte siehe INHALT_NINJA_HEROES.md
- Storm-4-Abenteuer: Bereichs-Stages `sa02`–`sa81` (AdvStageInfo, 81 Stage-IDs, 69 Dateien) fehlen in Connections komplett;
  Kampf-Stages `sd*`/`si*` größtenteils vorhanden. Params in `data/rpg/param` (S4: patch/12/data.cpk, sim/data2.cpk)
- Gebiets-/Ortsnamen: S4 `MapNameParam`, `WorldMapParam`, `advUiMapNameParam` (Schlüssel map_icon_*/map_telop_*)
- S4-Abenteuermodelle `data/adv/A*bod1` (A2 = Shippuden-Figuren, A1hak/A1zbz/A1kmm …) – für Kinder gibt es KEINE
  Abenteuermodelle → Bewegung der Kinder in der Welt muss anders gelöst werden (zu untersuchen)
- Grüne Logo-Buchstaben nativ: nur n, e, r, a, o → Nutzer will Logo bunt gemischt aus nativen Buchstaben

## Logo „Ninja Heroes“ – eingespielt 2026-11-29 (ungetestet)
- `logo/build_logo.py` (Quellen-PNGs aus Scratchpad: clogo_png = Connections-Modus-Logos, work/ui_png = Storm 4):
  „Ninja“ = ganzes Wort aus Storm-4-„Ninja World Tournament“ (freebtl_msg/eng/I15, Kerne mit x0 < 295, W beginnt 299),
  H/r/s aus rotem „Historia especial“ (esmx IE), o/e frei stehend aus rotem „Specjalna opowieść“ (pol IE;
  im spanischen Logo überlappt das r das o). Anordnung 1 (Ninja links oben), Ninja-Höhe 0,69 × H
- `build_logo_tex.py`: DXT5-Daten in `modesel/<15 Sprachen>/modesel_txt_I4.xfbin` (Kopf bleibt) → dataRegion.cpk
- `install.py logo` spielt nur das Logo ein (Sicherung dataRegion.cpk.orig)
- Großes N gibt es im Pinsel-Stil der Modus-Logos NIRGENDS (Connections + Storm 4, alle lat. Sprachen)
- v2 (Nutzer: s komisch, zu verpixelt): s jetzt aus „especial“ (spa IE); jeder Buchstabe wird nur EINMAL
  aus der Quelle skaliert (vorher doppelt), Vergrößerung mit leichtem Nachschärfen;
  eigener BC3-Kompressor `tools/bc3.py` (PCA + Least Squares; Farbe 33,0 dB statt 28,7 dB bei Pillow,
  Alpha 52,5 statt 40,4 dB, exakte 0/255-Alpha, keine falsch sichtbaren Pixel). „Ninja“-Quelle ist nur
  228×142 px groß (auch in Connections nicht größer) → wird 1,9× vergrößert, bleibt etwas weicher

## Charakterauswahl / Szenen (Recherche 2026-11-29)
- `data/ui/max/select/characterSelectParam.xfbin` (data3.cpk): ver 1001, 352 Einträge à 0x140 ab +0x10:
  +0x00 Zeiger „Kürzel+Kostüm“ (z. B. 3nrt15), +0x08 Seite, +0x0C Platz, +0x10 Kostüm-Nr., +0x18/+0x28/+0x30 Texte
  (Name c_cha_*, Kostümname, Zubehör), danach viele Floats (3D-Vorschau/Kamera)
- **Seite 5 = Kinder**: 1nrt, 1ssk (2 Plätze), 1skr, 1sik, 1tyo, 1ino, 1nej, 1roc, 1ten, 1kib, 1sin, 1hnt, 1gar, 1knk,
  1tmr, 1zbz (Zabuza), 1hak (Haku) → ohne Haku/Zabuza 16 Plätze
- Laden: Start-Ladetabelle 0x72e70 (einmal beim Spielstart) → Filterung für Ninja Heroes muss zur Laufzeit (DLL)
- Demo-Dateien `ui/max/trial_e3|trial_je/characterSelectParam.xfbin` liegen im Archiv, werden aber nicht benutzt
- Szenen-Registry {u64 ID, Erzeuger, Name} in .data → `scene_ids_conn.json` (430 Szenen)
  z. B. 0x7 GameModeSelect, 0x80 Title, 0x145 ccSceneAdventure, 0x146 AdvSetup, 0x149 AdvCharacterSelect,
  0x150 AdvSelectMenu, 0x154–0x159 AdvStartMenu*, 0x15a AdvTodo, 0x175 FreeBattleRoot, 0x176 FreeBattleCharacterSelect
- **Die Storm-4-Abenteuer-Engine (Szenen) ist in der Connections-EXE noch vorhanden** → Schritt 4 = Daten zurückholen
- Szenenwechsel: 0x109e840(SzenenManager = [0x2335cd8], SzenenID) (Beispiel 0x91c99a: Freier Kampf → 0x176)
- RTTI-Helfer: `rtti_vtables()` in scratchpad/re/cexe.py (Vtable über COL), Konstruktoren über Vtable-Verweise

## Mess-DLL (Durchstich Vorbereitung) 2026-11-29
- DLL protokolliert Szenen (0x109e840 Wechsel, 0x109d460 Stapel, 0x109e640 Zurück) + Flash-Rückrufe mit Aufrufstelle
- generisches `hook_prefix` (Sprungbrett, liefert Rücksprungadresse als 4. Argument) – offline getestet (scratchpad/hooktest)
- Ablauf Freier Kampf (Lauf 1): Modus 2 → 0x3 BattleModeSelect (von 0x89199d) → 0x175 FreeBattleRoot (von 0x8773fc) → ABSTURZ
- **Absturz exe+0x94592c = Spielfehler, NICHT der Mod**: identisch schon am 27.11. (vor Ninja Heroes).
  Zufallsauswahl 0x945760 (Liste [mgr 0x21d7490]+0x158, 5 Einträge, Freischaltung 0x2274c38) macht rand()%0.
  Vermutlich Anime-Song-BGM (zeitlich nah an data_dlc/ANNIMEOP vom 27.11.). DLL sichert ab (0 → „nichts gefunden“)
- Hauptmenü-Modus → Szene: 0 → 0x16c HistoryBoardRoot, 1 → 0x163 EpisodeBoardRoot, 2 → 0x3 BattleModeSelect,
  3/5 → 0xb Network, 4 → 0x1b7, 7 → 0x8 SubMenu, 8 → 0x1d8 SpecialChallenge, sonst → 0x80 Titel

- Lauf 2 (mit Absicherung): kein Absturz. Freier Kampf: 0x3 → 0x175 FreeBattleRoot (von 0x8773fc) → 0x170 Begin →
  0x172 Main → zurück 0x7 (von 0x87751e). Training: 0x3 → 0x18b PracticeRoot → (zurück 0x185) → 0x189 Main.
  Charakter-/Stage-Auswahl sind KEINE eigenen Szenen-Wechsel, sie laufen in der Root-Szene
- Versuch 1 (eingespielt): OK auf Ninja Heroes → Flash SetSelectMode(20) → DLL: 2 + Merker → Wechsel 0x3 wird zu
  0x149 ccSceneAdvCharacterSelect umgeleitet. `hook_prefix_ex(..., rewrite_edx)` schreibt das Szenen-Argument um

- Versuch 1 Ergebnis: Absturz exe+0x67935f – AdvCharacterSelect braucht Abenteuer-Verwalter [0x21934d0]
  (Getter 0x58afe0 = [0x21934d0]+0x338, ohne Prüfung). Anlegen: 0x5795a0 (idempotent, ccAdvManager.cpp, 0x210f8 Byte).
  Wird u. a. von BattleModeSelect-Init (0x8788b0), EpisodeBoardRoot (0xb1d1c0), HistoryBoardRoot, ccSceneAdvRoot aufgerufen
- ccSceneAdventure (0x145) = abgeleitet von ccSceneAdvRoot (Vtable 0x1926fd8; Init 0x86cfd0 legt Abenteuer-Verwalter,
  advBtlSelParam, ccUiCharacterSelect3DModel, Aufgabenlisten an). Betreten 0x86be70: Parameter-Objekt, +0xC = Ziel-Unterszene
  (0x149..0x184 per Sprungtabelle 0x86c490/0x86c480), dann Stapel AdvSetup 0x146 mit Parameter (0x109d3e0(req, id, param, 0))
- 0x109e840(mgr, id) erzeugt Auftrag OHNE Parameter (0x109d330(req, id, 0)) → für 0x145 nicht ausreichend
- 0x146 AdvSetup wird auch in 0xb1bc80 (Besondere Geschichte / EpisodeBoard) abgefragt → Abenteuer-Teile sind aktiv in Gebrauch
- OK auf Ninja Heroes vorerst wieder gesperrt (NH_OK_BLOCKED = True); DLL-Umleitung bleibt drin, greift nur nach OK

- **Besondere Geschichte nutzt AdvCharacterSelect nativ**: 0x163 EpisodeBoardRoot → 0x164 Select → Stapel 0x165 Play →
  0x14a Demo / 0x153 AdvStandDemoStageLoad → 0x15d CommonBattleSetup → **0x149 AdvCharacterSelect** →
  0x15e CommonBattleLoad → 0x15f CommonBattleRoot (Kampf) → … → Stapel 0x147 EpisodeResult
- Property-Store [0x2335ce8], Nachschlagen 0x10b0130(store, name) → Knoten, [+8] Halter, [Halter+0x10] Objekt.
  AdvCharSel setzt BattleSelectParam+0x59c = 1 und nutzt Block ab +0x340
- Mess-DLL v3: Speicherabzüge von BattleSelectParam/advBtlSelParam bei 0x149 / 0x15e / 0x15f → nh_abzug_*.bin im Spielordner

- Abzüge Besondere Geschichte (Mecha-Naruto gewählt): **BattleSelectParam+0xF0 = gewählte Figur** (characode-Index 1-basiert,
  4mnr = 212 = 0xd4). characode.bin: u32 Anzahl, dann 8-Byte-Kürzel → `characode.txt`
- AdvCharacterSelect = normale Charakterauswahl mit allen Seiten, nur 1 Spieler („Bestätigen“)
- **ccCharacterSelectParamManager** = [0x21d7538] (ccGame statisch bei 0x21d0880, +0x6cb8). Create 0x528c40 kopiert Einträge
  (0x140) in Heap-Objekte → Hauptvektor +0x30/+0x38/+0x40. Lookup **0x529400(mgr, Seite, Platz, Kostüm)** (immer Hauptvektor),
  0x529440(mgr, Kürzel). Zufall 0x5294d0 (Liste 2 bei +0x48/+0x60, wenn +0xd8 == 1). 0x529b10 baut aus advBtlSelParam
  (nur wenn vorhanden) – alle Property-Zugriffe der Auswahl sind null-geprüft
- **Durchstich v1 (eingespielt)**: OK → Modus 2 → Wechsel 0x3 umgeleitet: 0x5795a0 (Abenteuer-Verwalter), Hauptvektor →
  Kopien der Seite-5-Einträge ohne 1zbz/1hak (Seite 0) → 0x149. Nächster Wechsel: Roster zurück, BattleSelectParam+0xF0 lesen,
  `ninjaheroes_save.txt` (Spielordner) anlegen/ergänzen, Umleitung → 0x7 Hauptmenü. Offline getestet (hooktest/test3+test4)

- Durchstich v1 Ergebnis: Roster korrekt (22 Einträge = 16 Plätze + Kostüme), Absturz exe+0x74a2c3: Auswahl-UI 0x74a220 liest
  advBtlSelParam OHNE Null-Prüfung (+0x594/+0x598/+0x59C → UI +0xa4/+0xa8/+0xac)
- Wahl steht auch in **advBtlSelParam+0xF0**. Story-Werte +0x594=1, +0x598=2, +0x59C=1
- Property anlegen (wie EpisodeBoardRoot 0xb1d3ec): Objekt 0x1880 (Ctor 0x939260, Dtor 0x9393a0), Verweis 0x18
  (Vtable 0x1773e30: +8 = 1 → besitzt Objekt, +0x10 Objekt; Typ 0x2168de0), Halter 0x10 (Vtable 0x17731a0, +8 Verweis),
  Einfügen 0x217500(store, &aus, &{Hash 0x127c020(name), Halter}), Entfernen 0x10b0030(store, &Besitzer≠0, name).
  Spiel-Allokator 0x1272600(größe, datei, zeile)
- Durchstich v2 (eingespielt): zusätzlich advBtlSelParam anlegen/entfernen, Wahl aus +0xF0. Offline getestet

- Auswahl-UI 0x74a220 liest **BattleSelectParam** (nicht advBtlSelParam) ohne Null-Prüfung → DLL legt beide an
- Durchstich v3: kein Absturz, aber **Hauptmenü eingefroren** nach Umleitung auf 0x149 (Szene nie sichtbar)
- AdvCharSel-Zustände (Tabelle 0x1ffa840, je 0x28: Name, Betreten, Steuerung, Verlassen): 0 Load (0x677f90 baut UI,
  → 1), 1 FadeIn (→ 2 sofort), 2 Select, 3 ButtonConfig, 4 KeyConfig, 5 FadeOut, 6 Decide, 7 dictionary, 8 Cancel.
  Zustandsmaschine = [Szene+0x128] (+0x54 nächster Zustand). Szene betreten 0x679330 (setzt ggf. direkt Select)
- Diagnose-DLL: Zähler an 0x679330/0x679480/Load/Select/FadeOut + Wächter-Thread (1×/s ins Log)

- Diagnose-Lauf: Szene 0x149 läuft (Load 1×, dann Select ~60×/s), ist aber UNSICHTBAR → charsel.swf nicht geladen
- **Vorladen wie Story-Kampfablauf: 0xb04300** (über UI-Lader [Abenteuer-Verwalter]+0xc8, 0x579ec0 → 0xc0ff40 / 0x579f40):
  xcmn_header, xcmn_menu, freebtl_set, freebtl_msg_txt, charsel, option_button, freebtl_enter, vsload_nomal,
  bg_freebtl1, xcmn, xct_sasa1. Entladen 0xb043d0. Fertig-Prüfung 0xc0fa60(lader) (wie Hauptmenü 0x890443)
- DLL v5: Vorladen schon beim Bestätigen (SetSelectMode 20, ~2 s vor dem Szenenwechsel), Entladen beim Verlassen
- Offen: Nutzer meldet, dass die Hintergrund-Animation beim Bestätigen von Ninja Heroes nicht richtig abläuft

## Szenen-Manager = STAPEL (Analyse 2026-11-29, korrigiert frühere Annahme „WECHSEL“)
- [0x2335cd8]: Szenen bei mgr+0x50 + i*8, oberste Ebene mgr+0x40, ein offener Auftrag mgr+0x48 (neuer ersetzt alten)
- Aufträge (Typ bei req+0x18, Verarbeitung 0x109d5f0, Kern 0x109efc0):
  1 = **PUSH** `0x109e840(mgr,id)` (neue Ebene, Japan. Log „1つ下の階層に進めます“), 5 = **ERSETZEN** `0x109d460`,
  2 = **POP** eine Ebene mit Param (z. B. 0x678b10 aus AdvCharSel), 3 = **POP BIS** `0x109e640(mgr,id)`, 4 = alles bis Ebene 0
  `0x109e300(mgr,id)` = Szene im Stapel? (≠0). PUSH/POP BIS brechen ab, wenn die Ziel-ID schon im Stapel liegt
- Szenen-Vtable: 3 Init, 4 Update, 5 Beenden, **6 Betreten(Param)**, **7 Verlassen(Param)**. Param: +8 Auftragstyp,
  +0xC vorherige Szene, +0x10 Ziel. Betreten wird nach PUSH (neue Szene) UND nach POP (aufgedeckte Szene) gerufen;
  ein Auftrag, der in Betreten entsteht, wird sofort verarbeitet (0x109d6de)
- Freier Kampf: 0x7 Hauptmenü → PUSH 0x3 BattleModeSelect → PUSH 0x175. 0x3 Abbrechen = Blende + POP BIS 0x7
- **0x3 BattleModeSelect** (Vtable 0x1927b48): Betreten 0x877d10 setzt Hintergrund auf Modus 2 ([bg 0x21d7608]+0x158 = 2,
  Naruto/Bühne umschalten 0x877dc1..0x877e2c), Zustandsmaschine [Szene+0x128] neu ab Load, BG-UI („BattleModeSelectBg“),
  bei Typ 1 3D-Modell („ccUiCharacterSelect3DModel“). Init 0x8788b0 legt Abenteuer-Verwalter an, Beenden 0x878560 baut ab
  (inkl. 0x5794e0). Verlassen 0x878300 nur BGM-Stopp bei POP. Zustände 0x201f550: Load/fadeIn/Select/Decided/Cancel/…
- Direkter Weg (nativ vom Netzwerk 0x6d): ZM+0x7c = 1 → Load-Verlassen 0x876e50 PUSHt 0x175 (+0x80≠0) bzw. 0x18b,
  fadeIn 0x876eb0 überspringt Blende + Menü (0x808600) und aktiviert BG-UI + 3D-Modell
- AdvCharSel (0x149): Load-Steuerung 0x677f90 aktiviert 3D-Modell (0x7213e0/0x722110 mit 1), baut Charsel-UI 0x744800.
  FadeOut 0x6788e0 = gleiche Blende wie 0x3-Abbrechen (0x7817c0 + 0x7819d0, 3000), danach POP mit Param+0x18 =
  1 Bestätigt (Zustand 6) / 0 Abbruch (Zustand 8)
- Hauptmenü-Rückkehr: UI-Rückruf-Objekt bekommt +0x10/+0x14 = gespeicherter Hintergrund-Index (0x7822a0(ui, ZM+0x8c));
  Flash liest ihn per GetSelectMode (Rückruf 0) → nach Ninja Heroes wäre das 5 = NET_FES im Flash → DLL macht 20 daraus
- Bestätigungs-Animation = Phase 0 (`ent`) des SelectModeBack-Hintergrunds (0x79c820(bg, +0x8c, 0)), Szenenwechsel erst
  nach Animationsende (0x79be60). Längen: Connections ent 15 / in 9–15 / loop 90–149 / out 5–10 Frames,
  **Storm 4 adv00: ent 20 / in 110 / loop 15 / out 110** → Phasen-Bedeutung in Storm 4 evtl. anders (offen, Nutzer fragen)

## DLL v6 (eingespielt 2026-11-29): nativer Ninja-Heroes-Ablauf über 0x3
- OK auf NH: Flash 20 → EXE Modus 2, Zustand „bestätigt“ (kein Vorladen mehr, 0x3-Load lädt charsel usw. selbst)
- PUSH 0x3 → Zustand „Freier-Kampf-Umgebung“: Sprungbrett 0x877dc1 überspringt die Hintergrund-Umschaltung
  (Abenteuer-Hintergrund 5 bleibt, +0x158 bleibt 5); Haken Load-Verlassen 0x876e50 setzt ZM+0x7c/+0x80 = 1
- PUSH 0x175 (aus Load-Verlassen) → Kinder-Roster + BattleSelectParam/advBtlSelParam → **0x149 auf 0x3** (mit BG + 3D-Modell)
- 0x149 POPt → Haken 0x3-Betreten (Modus „überspringen“): Wahl lesen (+0xF0), Roster zurück, Eigenschaften weg,
  nur bei Bestätigt speichern, dann POP BIS 0x7 und Rest von Betreten überspringen (wie nativ 0x877db0).
  Rückfall (0x7 nicht im Stapel): Betreten läuft normal → Freier-Kampf-Menü
- Hook-Art HOOK_SKIP: Handler-Rückgabe ≠ 0 → `ret` vor der Original-Funktion
- Offline-Test scratchpad/hooktest6/test6.c: Freier Kampf unverändert, NH bestätigt/abgebrochen, Rückfall,
  GetSelectMode 5→20, Zustand zurücksetzen → ALLE TESTS OK. Alte Version: dll/ninjaheroes_v5_umleitung.c.bak

## Offen / zu prüfen
- Sind die xfbin-Chunk-Versionen (Model/Material/Texture) von Storm 4 und Connections gleich?
- Ist das StageInfo-Format in beiden Spielen gleich?
- Wo die EXE den Modus-Index in Szenenwechsel übersetzt (SetSelectMode) – neuer Index darf keine bestehenden Modi verschieben
- Wichtig: Enum-Werte 0–4 NICHT verschieben (EXE-Tabellen hängen daran). Wert 5 ist schon NET_FES →
  Ninja Heroes bekommt einen eigenen, freien Wert; die Reihenfolge im Menü wird in Flash über eine eigene Navigationsliste gelöst

## Test v6 (2026-11-29) + DLL v7
- v6 lief technisch durch (Sasuke 1ssk = 47 bestätigt, gespeichert, zurück ins Menü), sah aber aus, als hätte man das
  Hauptmenü nie verlassen: keine Blende, Hauptmenü-Bühne sichtbar, BG-UI aus (0x3-fadeIn im direkten Weg ruft
  0x71a310(bg, 0)). Protokoll: log_v6_test.txt, Abzüge abzuege/test_v6/
- Nutzer-Wunsch: Ladesequenz → Auswahl **wie Besondere Geschichte**, **native Ladeblende** (Connections-Ladebildschirm)
- Story-Aufbau: ccSceneCommonBattle 0x15c (Vtable 0x1991088, Schritte 0x15d/0x15e/0x15f aus Tabelle 0x1991070) legt
  BG-UI (ccUiBattleModeSelectBg = 3D bg_freebtl1 + freebtl_set.swf) und 3D-Modell an; ccSceneCommonBattleSetup 0x15d
  (Vtable 0x1991578: Init 0xb043d0, Update 0xb04210, Beenden 0xb04300, Betreten 0xb03e40) blendet den BG mit
  0x71a2a0 + 0x71a310(bg, 1) ein und PUSHt 0x149. 0x149-FadeIn (0x678170) blendet selbst ein (0x781830, 3000)
- Ladebildschirm: m_uiFlashLoading [0x21d74d8]: 0x794700(ui, 1) = Vollbild Tipps + Ladebalken (load_cmn/tips, lädt selbst),
  (ui, 4) = kleines Symbol; aktiv 0x794640, Ende 0x794150 (wartet, bis der Balken voll ist). 0x3-Load-Verlassen beendet nativ
- DLL v7: erstes 0x3-Betreten im NH-Ablauf → Ladebildschirm Typ 1; 0x149-Betreten (0x679330) → Ladebildschirm-Ende
  (Sicherung) + BG sichtbar. Speicherdatei: Figuren mit 2 Plätzen (1ssk) nur einmal. Offline-Test ALLE TESTS OK

## Test v7 (2026-11-29) + DLL v8
- v7: Auswahl sichtbar (Kinder, 3D-Modell), aber Hintergrund = verpixelter grüner Wald = **Storm-4-Hauptmenü-Bühne**
  (die echte BG-UI bg_freebtl1 ist ein goldenes Wellen-Bild, abzuege/bg_freebtl1_textur.png); Kopf „Freier Kampf“
  verdeckt obere Figuren; Klick-Animation „kaum abgespielt“. Protokoll log_v7_test.txt
- Hauptmenü-Zustände (Tabelle 0x2031a50): Enter → 0x1a AnimeWait → 0x1b Decide (0x891660): Modus 2 → FocusOut (Bühne bleibt),
  sonst → **0x1c FadeOut** (0x8916d0: Blende 3000; Steuerung 0x891700: Bühne entladen 0x79a850, dann PUSH je Modus:
  0 → 0x16c, 1 → 0x163, 3/5 → 0xb, 4 → 0x1b7). Rückkehr lädt die Bühne nativ neu (wie nach der Story)
- DLL v8: NH → EXE-Modus **1** (Story-Weg, Abblende + Bühne entladen), PUSH 0x163 → 0x3. +0x7c/+0x80 schon in der
  0x3-Load-Steuerung (0x876d10), sonst legt sie die Bühne neu an. Kopf: Sprungbrett 0x877024 → 0x8771c4 (wie in
  Netzwerk-Lobbys). Offline-Test ALLE TESTS OK. Offen: Klick-Animation (Storm-4-Phasen, evtl. out00 statt ent00)

## Schritt 4 – Abenteuer-Welt: Machbarkeit (Analyse 2026-11-29)
- Storm 4 ist installiert: `C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4` (NSUNS4.exe)
- Dateilisten aller CPKs: scratchpad lists/S4.txt (19610), lists/CO.txt (45717)
- Gebiete: Connections hat nur R2B-Gebiete sa82*/sa83*/sa85a (18 Dateien); Storm-4-Hauptspiel sa00–sa81 (69) fehlen
- 40 Storm-4-Parameterdateien fehlen in Connections (advStageAreaParam, advStageStartPoint, WorldMap*, advToDo,
  subEventParam, shopItemParam, advSuddenEvent*, fightingFestival* …); keine davon wird von der Connections-EXE genannt.
  Auch vorhandene R2B-Dateien (advStageAreaParamR2B, MapNameParam, advUiMapNameParam …) werden NICHT geladen
- **Lua-Befehle (Registrierung 0xabf050, 717 Stück): 516 sind leere Hüllen** (nur tolua-Argumentprüfung, z. B.
  ccChangeArea 0xaa1320, ccSetAdvPlayerOperate 0xab1280): Spielersteuerung, Gebietswechsel, Weltkarte, NPC/Mob-Verhalten,
  Läden im Gebiet, Nachrichten-/Auswahlfenster, Unterstützer, Kamera-Freilauf. Echt: Blenden-Abfragen, BGM/Umgebungston,
  Fortschritt, ccSetIsAdvStageDraw u. a.
- Keine Klassen für Feld-Spieler/Gebiete; vorhanden: ccAdvManager, ccAdvStage*/ccAdvStandDemo* (Stand-Demo = Gebiet +
  stehende Figuren + Kamera, nativ in Besonderer Geschichte 0x153), ccAdvMobObject, ccSceneShop (eigener Laden-Bildschirm),
  ccSceneAdvIa (= Interaktive Kampf-Animation, kein Freilauf)
- **Folge: Die Storm-4-Abenteuer-Welt mit freiem Laufen ist in Connections nicht mehr nativ vorhanden** → Nutzer entscheiden lassen
- **Entscheidung Nutzer: „Hub aus nativen Teilen“** – Storm-4-Orte als native 3D-Szenen (Stand-Demo-Art: Gebiet + Figuren +
  Kamera), Menüs für Reisen/Läden/Missionen/Kämpfe; kein freies Laufen
- Nächster Durchstich: nach der Auswahl Konoha (Storm-4-Gebiet sa11*) als Stand-Demo-Szene mit der gewählten Figur.
  Zu klären: Stand-Demo-Ablauf 0x14a/0x153 (advStaStageParam), Gebiet portieren (StageInfo + Stage-Datei wie bei MODESEL_ADV),
  Kinder-Modelle in der Stand-Demo

## Hub-Durchstich (2026-11-29) – native Stand-Demos
- Story-Gebiets-Szenen = **Stand-Demos**: `data/sta/dN|ads/<name>.xfbin` (Figuren-Animationen, Himmel …),
  `data/sta/sta_cmn/sta_cmn_<chara>.xfbin` (allgemeine Steh-Animationen, u. a. **1nrt, 1skr, 1ssk**, 2gar …),
  Skripte `data/sta/sta_script.xfbin` (226 Seiten, Lua 5.1 Bytecode „LuaQ“ 64-bit, je Szene `<name>` + `<name>_l`)
  mit nativen Befehlen: ccStartStandDemoMode, ccCreateCast(ByChunk), ccSetCameraByCoord, ccStartCamera,
  ccSetCastMotion(2)WithInterpolation, ccMoveDemoCast, ccTurnCast, ccScriptWait, ccEndStandDemoMode, Licht/Nebel/DOF …
- Gebiet je Szene: `data/adv/param/advStaStageParam.bin.xfbin` (ver 1000, 113 Einträge à 0x30: Name, Nr., bis 4 Stages
  als selbst-relative Zeiger), z. B. ads_s010_sta_020 → STAGE_SI00A
- Start nativ (0x572340): Eigenschaft „advDemoId“ (nucc-String, Vtable 0x1761658, std::string +0x18/+0x28/+0x30,
  Zuweisen 0xb2580, Registrieren 0x4ea3a0(store,&besitzer,name,obj)) → PUSH 0x14a ccSceneDemo
  (Vtable 0x1928b30, Zustände 0x20207e0: Load 0x87fa40 – Gebiet über Abenteuer-Verwalter+0x21070 0x1da510,
  PUSH 0x153 Gebiet laden, Ladebildschirm, Demo suchen 0x56e980 / abspielen 0x608010; Exec; End 0x87fe80).
  **End fordert keine Szene an** (Story-Ablauf übernimmt) → DLL: Update-Haken 0x880790, bei Zustand 2 POP BIS 0x7
- DLL v9 (eingespielt): nach Bestätigen der Auswahl → BG/3D aus, advDemoId = „ads_s010_sta_020“ (vorhandene
  Kinder-Szene als TECHNIK-TEST), PUSH 0x14a, am Ende Hauptmenü. Offline-Test ALLE TESTS OK
- Nächste Schritte: eigenes Hub-Skript (Lua) mit gewählter Figur, Storm-4-Konoha als Stage, Hub-Menü
- v9 Absturz exe+0x1273770 (Dump NSUNSC.exe.17108.dmp): 0x572780 (aus 0x14a-Exec) nutzt [Abenteuer-Verwalter+0x21070]
  (Stand-Demo-Gebiets-Verwalter) ohne Prüfung; der wird nur in der Story angelegt (0x86de20: 0x578df0 + 0x579100,
  beide „anlegen falls fehlend“). DLL v10 ruft beide vor dem Szenenstart auf (Abbau über 0x5794e0 beim Beenden von 0x3)
- v10 (log_v10_test.txt): kein Absturz, aber 0x14a schloss sich sofort (PUSH 0x153, direkt danach 0x3-Betreten mit
  vorher 0x14a) → 0x3 öffnete das Freier-Kampf-Menü. 0x153 Update (0x1dab90) POPt sich bei Zustand 1 über 0x109e330
- DLL v11 (Mess-Version): Protokoll für POP 0x109e330, 0x149-POP 0x678b10, 0x14a-Load 0x87fa40, 0x153-Zustand,
  0x14a-Zustand; Sicherung: kommt 0x14a vorzeitig zu 0x3 zurück → POP BIS 0x7 statt Freier-Kampf-Menü
- v11 Messung (log_v11_test.txt): 0x153 nach 1 Bild fertig (POP 0x1dac69), 0x14a Load→Exec→End im selben Bild,
  0x14a POPt sich selbst bei End (0x880790: Zustand 2 → POP mit Param 0x109d100) → 0x3. Ursache: die Gebiets-Tabelle
  liest 0x1d9ae0 nur aus dem Datei-Speicher (0x58b590), ohne Story waren die Dateien nicht geladen
- Story lädt in ccSceneAdvRoot (0x86dda0): 0x5798a0 (Film-Params, Liste 0x1fe7310 → Lader Verwalter+0x18),
  0x579920 (Liste 0x1fe7350–0x1fe73a0: st_e_emt, stageFilter, staFadeParam, rpg_script, **sta_script**, staParam,
  advProgress, **advStaStageParam**, missionParam → Lader +0x58), 0x579910 (advCommonParam → +0x18).
  Fertig-Prüfung 0x127ca80(lader). Entladen 0x579e50 / 0x579ef0
- DLL v12: Bestätigen → Unterverwalter + diese 3 Ladeaufträge + Ladebildschirm, Zustand „Hub-Dateien laden“;
  0x3-Update-Haken (0x878490) wartet auf beide Lader (max. 30 s), dann advDemoId + PUSH 0x14a. Offline-Test OK
- v12 (log_v12_test.txt): Dateien in 203 ms geladen, 0x14a → 0x153 Zustand 0 (Load) hängt, Ladebalken bei 90 %.
  0x153-Zustände (Tabelle 0x1f851b0): Load (Betreten 0x1da7b0: Eintrag 0x1d98c0, je Stage 0x6075a0(lader, hash),
  lader = 0x607e90(Demo-Spieler [0x21d7490]+0x238)), Steuerung 0x1da8d0 wartet auf 0x607230(lader) =
  Lader+0x18 && 0x10b2ab0(+0xb0) && Lader+0x58 && 0x936c60 && (+0xac ? 0x735700([0x58b570()]+0x20)) && 0x51c3f0(0x58b570())
  (0x58b570 = [Verwalter-Zeiger 0x21934d0]+0x20f38)
- DLL v13: Messung jeder Bedingung 1×/s im Protokoll („Diagnose 0x153 wartet“)
- v13 (log_v13_test.txt): „kein Lader (0x607e90)“ → Demo-Spieler [0x21d7490]+0x238 hat kein Gebiets-Set (+0x20, legt
  0x608010 beim Abspielen an). Szenen-Verzeichnis [0x21d7490]+0x230 (Suche 0x56e980(db, name)) wird von
  0x56e950 aus data/rpg/staParam.xfbin aufgebaut – das macht ccSceneAdvRoot nach dem Laden (0x86df10):
  0x518150([gm]+0x228), 0x56e950([gm]+0x230), 0x579620, 0x579600, 0x5756f0(Verwalter+0x338)
- DLL v14: diese Nachbereitung nach dem Laden + Prüfung „Szene im Verzeichnis“ vor PUSH 0x14a. Offline-Test OK
- **v14 (log_v14_test.txt): Szene läuft!** Dateien 78 ms, Szene im Verzeichnis, 0x153 lädt Gebiet ~1 s, 0x14a Exec 30 s,
  End → 0x14a POPt sich selbst → 0x3-Betreten (vorher 0x14a) → DLL POP BIS 0x7 (normales Ende, kein Fehlerfall)

## Eigene Hub-Szene (2026-11-30)
- Szenen-Verzeichnis `data/rpg/staParam.xfbin` (data1): ver 1000, 114 Einträge à 0x18 {Name, 1, Unterstruktur}
  Unterstruktur 0x28 {Pfad _l.lua, Pfad .lua, 0,0,0}; das Skript wird nach dem DATEINAMEN des Pfads aus
  `sta_script.xfbin` (sim/data2) geholt (0x606890). `test_sta` → st99_test3 (Entwickler-Test)
- Skripte: Lade-Skript `<name>_l` (ccLoadFile …), Haupt-Skript `<name>`; Chunk-Inhalt = u32 BE Länge + Lua 5.1 Bytecode
  (gestrippt). Kamera: ccSetCameraByCoord(Auge xyz, Ziel xyz, FOV, Roll); Blickrichtung ccMoveDemoCastDirection Gierwinkel
  = atan2(dy, dx) in Grad; Blende ccSetFade(-1, Bilder, von, bis) (1 = schwarz); Warten ccScriptWaitStartFrame(0) +
  ccScriptWait(n) + ccSuspendScript()
- Kinder-Steh-Animationen nur in data/sta/ads/ads_s010_sta_020.xfbin (1nrt, 1skr, 1ssk, 2kks); sta_cmn_<code> = Augenglanz
- Werkzeuge: `tools/luagen.py` (Lua-5.1-Schreiber, byte-genauer Roundtrip mit nativen Skripten), `build_hub.py`
  (Einträge anhängen mit Roundtrip-Prüfung; neue Seiten in sta_script) → build/data/…; install.py spielt zusätzlich
  staParam + advStaStageParam (data1) und sta_script (sim/data2.cpk, .orig-Sicherung) ein
- Szenen nh_hub_1nrt / nh_hub_1skr / nh_hub_1ssk: Figur auf STAGE_SI00A (Bildaufbau der nativen Kamera), Licht wie
  ads_s010_sta_020, einblenden, 10 s stehen, ausblenden, Ende → Hauptmenü. DLL v15 wählt nach Figur (46/48/47),
  andere Kinder → nh_hub_1nrt (Ersatz)

## Storm-4-Konoha als Hub-Gebiet (2026-11-30)
- Gebiets-Zuordnung (Connections `data/stage/AdvStageInfo.bin.xfbin`, Musik-Kennung je Stage): **sa70 = Konoha (Storm-4-Hauptspiel,
  ADV_konohagakure)**, sa80/82/83 = Neues Konoha (R2B, ausgeschlossen), sa11 = Suna, sa36 = Kumo, sa34 = Schildkröteninsel,
  sa16 = Ame. Connections' AdvStageInfo enthält ALLE Storm-4-Gebietseinträge noch, nur die Dateien fehlen
- STAGE_SA70A_AREA01 braucht sa70a, sa70z (Himmel), sa70h, sa70i, lensFlare/oprism_lensFlare (vorhanden); Objekte sa70a_area01*,
  Hauptstraße entlang +Y (x≈0, y 0–5700), Häuser links x −2500…−1300, rechts 1800…2300 (Koordinaten aus nuccChunkCoord, BE-Floats)
- **Eigenes Patch-Archiv**: das Spiel bindet `sim:data/patch/<101..171>/{common,sound,movie}.cpk` ein (0x631994, Ordnernamen
  0x590150, Patch-Stand 13) → `data/patch/171/common.cpk` mit neuen Dateien. Werkzeug `tools/cpk_new.py` (Kopf-UTF der Vorlage
  in place geändert, TOC neu, Dateien CC2-verschlüsselt, Lese-Gegenprobe). install.py kopiert es, restore entfernt es
- advStaStageParam: bis zu 4 Stages je Szene → nh_hub_*: STAGE_SA70A_AREA01 + STAGE_SA70Z_SKY01; Figur bei (0, 2000, 0),
  Kamera (60, 1680, 125) → (0, 2000, 100), FOV 35
- DLL v16: Sicherung – hängt 0x153 (Gebiet laden) > 45 s, zurück ins Hauptmenü
- Test (log_hub2_crash.txt, Dump NSUNSC.exe.13216.dmp): Absturz in CRI-TOC-Auswertung (0x117ffb4 „TocInfo“, Spaltensuche
  0x14ec2e8 → strcmp mit NULL): Text-Tabelle meiner TOC begann mit einem Spaltennamen bei Position 0; CRI liest Position 0
  als NULL. Neu: `cpk_new.toc_utf()` schreibt die TOC exakt wie das Original („<NULL>“, „CpkTocInfo“, Spalten, Zeilen-Texte,
  Größe auf 8) – Gegenprobe: TOC von sim/data2.cpk (4110 Einträge) byte-gleich nachgebaut
- **Test 2026-11-30: „Konoha mit Figur“ – Storm-4-Konoha (sa70a Bereich 1) läuft als Hub-Szene mit der gewählten Figur.**
  Patch-Archiv data/patch/171/common.cpk wird vom Spiel eingebunden (Gebiet ~1 s geladen), kein Absturz
- Nächste Schritte: Hub bleibt offen + Hub-Menü (Reisen, Laden, Missionen, Kampf, Figur wechseln); übrige Kinder
  (Steh-Animation fehlt nativ); weitere Konoha-Bereiche/Orte; Level/EP-Anzeige

## Freilauf (Wunsch Nutzer 2026-11-30) + Ladekorrektur
- Nutzer: Laufen/Rennen wie Storm-4-Abenteuer, Boden-/Wandkollision, Gebietswechsel und NPCs aus Storm 4; bietet an,
  andere Naruto-Spiele herunterzuladen. Storm-4-CODE ist nicht übertragbar → Storm-4-DATEN + eigene Steuerung in der DLL
- Bausteine: ccMoveDemoCast → Implementierung **0x5b9c90(name, x, y, z, a, b)** (Lua-Hülle 0xaae690); Hüllen für Richtung
  0xaae860, Animation 0xab3d50, Kamera 0xab2c40/0xabca30 (Implementierungen noch zu bestimmen); Stick über eigenes XInput
- Animationen: Kinder haben KEINE Storm-4-Abenteuer-Modelle (nur A1hak/A1zbz/A1kmm/A1fir… und Erwachsene A2/A3/A4);
  jedes Kind hat in `data/spc/<code>bod1c.xfbin` u. a. nut0 (stehen), run1 (rennen), jmp0/jmp1, lan0 → für alle 22 Kinder
  nutzbar (auch für das Stehen der übrigen Kinder im Hub). Gemeinsame Kinder-Animationen `1cmnbod1.xfbin` (Reaktionen)
- Ladekorrektur (DLL v17): zur Auswahl nur noch das kleine Lade-Symbol (Typ 4) statt Tipps-Ladebildschirm (der lag über der
  schon laufenden Auswahl: wählbar, BG zu früh); Bild bleibt nach der Hauptmenü-Abblende schwarz bis 0x149 einblendet
- Weitere Implementierungen: Richtung 0x5b9e10(name, rx, ry, rz, i, i), Animation 0x5bc070(name, datei, anim, i64),
  Kamera 0x5b8580(auge xyz, ziel xyz, fov, roll), StartCamera 0x5b8fe0(i), Blende 0x5c3080(farbe, bilder, von, bis),
  Warten 0x5c5770(bilder) → Skript-Läufer [[0x21d7490]+0x238]+0x28 …, EndStandDemoMode 0x571ac0 (auch im 0x14a-End),
  DeleteCast 0x5b99d0, CreateCastByChunk 0x5b98f0, LoadFile 0x5bf160
- **Freilauf Schritt 1 (DLL v18 + Szenen für alle 15 Kinder)**: nh_hub_<code> mit <code>bod1c (nut0), Skript wartet
  2 000 000 Bilder; DLL im 0x14a-Update (Zustand Exec, ab Bild 75): Tastatur (WASD/Pfeile, Shift gehen, Q/E Kamera,
  Backspace verlassen, nur bei Fokus) + XInput (linker Stick, rechter Stick, Back); bewegt Figur (9 bzw. 3,5 pro Bild),
  Blickrichtung, Animation nut0/run1 (Überblenden 6), Kamera 360 hinter der Figur. Rand: Straßen-Rechteck
  x −950…950, y 150…5550, Boden z = 0. Verlassen: Ausblenden 30 Bilder, dann 0x14a-Zustand End → nativ zurück

## Ganz Konoha wie Storm 4 + Storm-4-Kollision (DLL v19, 2026-11-30)
- Nutzer (Storm-4-Bild 1: Platz, Straße, Hokage-Felsen, NPCs, Minimap): „nicht mal richtig Konoha, nur ein kleiner Teil“.
  Ursache: nur STAGE_SA70A_AREA01 (Tor-Bereich, y −2000…6000) geladen, Straße endete nach ~60 m
- **Storm-4-Konoha = 5 Gebiete hintereinander entlang +Y** (`data/rpg/param/WIN64/advStageAreaParam.bin.xfbin`, S4
  launch/dataRegion.cpk; Eintrag 0x48: Name, int Karte, Kasten 6 float, 4 Nachbar-Namen): AREA01 y −2000…6000, 02 …16000,
  03 …31000, 04 …39500, 05 …49500 (x ±7000). Jedes Gebiet hat die vier anderen als Nachbarn → **Storm 4 lädt immer alle 5**.
  Karte 1 = SA70B (2 Gebiete), 2 = SA70C, 3 = SA70X, 4 = SA70Y (Varianten). Wechselpunkte: advStageAreaChangePointParam (0x14: Karte, x y z, Grad)
- **Gebiets-Anker** (nuccChunkCoord, 42 Byte BE: Position, Drehung Grad, Skalierung, 1.0, u16): Clump `sa70a_dmy` mit
  sa70a_dmy_area01 (0,0,0), 02 (0,10000,−375), 03 (0,24000,−375), 04 (−150,36000,425), 05 (0,44500,1150); die Objekte jedes
  Gebiets hängen daran (AdvStageInfo-Objekt Felder 0x10/0x18). Hokage-Felsen `sa70a_area05_art001` (Gesichter) x −6600…7400,
  y ≈ 55 000, z 51…109 m – vom Torplatz ~545 m entfernt
- **Startpunkt per Minimap-Abgleich** (S4 `data/ui/flash/OTHER/map_sm/tex_map/map_sa70a.xfbin` = PNG 1024² im Binary-Chunk;
  Korrelation mit der Minimap aus Bild 1): Bild 1 = Platz hinter dem Tor, Blick die ganze Hauptstraße hinauf → Figur (0, 1000, 0),
  Blick 90°, Kamera 450 hinter/125 hoch → Ziel 100 hoch, FOV 35 (aus Bild 1 geschätzt: Kamera ~1,3 m hoch, ~5 m hinter Figur)
- **AdvStageInfo** (Connections data1, Chunk `advStageInfo`, ver 1010, Eintrag 0x130, Objekt 0xB0) – Zeigerfelder je Eintrag:
  0x00 Name, 0x08, 0x10, 0x20 Dateien (Anz. 0x18), 0x30 Objekte (Anz. 0x28), **0x118 L1 (Anz. 0x110, je 0x10) und 0x128 L2
  (Anz. 0x120)** = Nachbar-/Wechsel-Stages (z. B. AREA03 → SA70B/SA70C). Parser 0xa7bce0 (gleich für StageInfo), Umrechnung
  0x1094170 = `feld + rel` (auch bei 0!), ccStageInfo-Objekt 0x180 je Eintrag, Schlüssel = CRC32 (MSB-first, Tabelle 0x1b91b70)
  des Namens, Abfrage GetAdvStageInfoData 0xa7bb70 / GetStageInfo 0x58b360 (erst Abenteuer, dann Kampf)
- Grenzen: advStaStageParam-Leser 0x1d9ae0 liest 4 Stage-Felder; nativ genutzt bis 3 Stages und bis 22 Objekte je Eintrag
  (Kampf-Stages bis 146, z. B. STAGE_SI50E). → build_hub.py `adv_add_entries`: **STAGE_NH_KONOHA_B = AREA02+03 (22 Objekte),
  STAGE_NH_KONOHA_C = AREA04+05+SKY01 (17)**, Dateiliste/Einstellungen von AREA02 bzw. AREA04, L1/L2 leer (wie AREA01).
  Szenen nh_hub_* laden STAGE_SA70A_AREA01 + B + C (47 Objekte). Prüfung: alle 100 alten Einträge inhaltlich gleich,
  keine CRC-Kollision unter 102 Abenteuer- + 181 Kampf-Namen
- **Kollision aus Storm 4** (`tools/gen_konoha_col.py` → `dll/nh_konoha_col.h`): nuccChunkModelHit (BE: u32 Netze, u32 Dreiecke,
  je Netz u32 Anzahl, u32 Flags, 2×u32, dann Dreiecke 9 float); je Gebiet _hit_ground/_chara/_camera/_shadow
  (Gebiet 02 hat keine, 01 reicht bis y 16 040). Weltlage = Anker + lokal. Boden 1590, Wände (chara, |nz|<0,7) 1314, Kamera 1470
- `dll/nh_col.h` (offline getestet, gleicher Code in DLL): Boden = höchste Fläche ≤ z+45 (Brücken ok), Wände = 2 Taster
  (40/110 cm) + Radius 30 → Gleiten an der Wand (ab 20 % Tempo, sonst stehen), Achsen einzeln; Fallen mit Schwerkraft
  (> 40 cm tiefer); Kamera-Sichtlinie gegen hit_camera (rückt heran, weich zurück). Kosten ~6 µs/Bild
- DLL v19 Freilauf: Höhe folgt dem Boden (Torplatz 0 → Straße −375 → Hokage-Platz +1336), Figur dreht weich (18°/Bild),
  Kamera dreht beim Vorwärtslaufen langsam mit (±50°), Renn-Animation nur bei echtem Vorankommen, Position alle 10 s im Log
- Tests (`tests/`, siehe tests/LIESMICH.txt): `test_col.c` (415 Bodenpunkte = Python, Weg Tor → Hokage-Platz 10/10, Wände, 300 000 Zufallsschritte
  ohne Wanddurchgang), `test_ablauf.c` (ganzer DLL-Ablauf inkl. Freilauf mit nachgebauten Spielfunktionen) – alles OK.
  Eingespielt und gegengelesen (alle Dateien byte-gleich). **Im Spiel noch ungetestet**
- Noch offen aus Bild 1: NPCs (S4-Modelle data/rpg/amen01bod1, awma…, ctnn… in S4 sim/data2), Minimap (map_sa70a in
  Connections data3 noch vorhanden), Gebietswechsel in Gebäude/SA70B/SA70C

## v19-Test (2026-11-30): „nichts geändert“ – Ursache gefunden, v20
- Nutzer-Bild: nur Tor/Mauer/Häuser, Boden schwarz (Pixel exakt 0/0/0 = gar nichts gezeichnet, nicht mal Nebel);
  Nutzer: „nicht Abenteuer-Konoha, sondern Teil von Konoha aus dem Story-Ende (Sasuke geht)“ = der Torbereich
- **Ursache 1 (sicher): eine Stand-Demo zeigt nur die AKTIVE Stage.** ccStartStandDemoMode (0x572780, bei 0x5729f3)
  ruft selbst ccChangeStage-Implementierung 0x5c4bc0(erste Stage aus advStaStageParam, 0, n, 0) mit
  n = 0x1e1c10(info) ? 1 : 0 auf → nur AREA01 aktiv, B/C (v19) bzw. SKY01 (v18) nur geladen, nie gezeigt
- Native Abenteuer-Szenen (z. B. d2_c010_s010_sta_010, R2B-Konoha SA82B): direkt nach Start
  `ccChangeStage(CCD_STAGE_X, false, 1.0, true)`, `ccSetAdvStageOffset(x,y,z,rx,ry,rz,1.0)`, Licht-Block
  (ccSetBgPlAmbient, ccSetEffAmbient, ccSetBrightnessRate, ccSetContrastRate, ccSetLightColor, ccSetShadowSettings,
  **ccInitShadow**, ccInitFog, ccSetColorConvIndex/ccInitColorConv, ccInitGlare, ccInitSoftFocus, ccInitDof,
  ccSetEnableLensFlare, ccSetShadowSettings #2), **ccSetZRange(100, 500000)** (Sichtweite 5 km), ccEnableLightDirection;
  am Ende ccEndStandDemoMode, ccDeleteCast, **ccClearStage**
- Lua-Bindungen (Registrierung 0xabf050, Muster `lea r8,[fn]; lea rdx,[name]`): ccLoadStage 0xaad3c0 → 0x5bf8c0 =
  **`ret 0` (leer!)**, ccChangeStage 0xaa19d0 → 0x5c4bc0(id, b, n, b2), ccClearStage 0xaa1fb0 → 0x5c4df0,
  ccEnableLoadAdvMob 0xaa4ae0 → 0x5bed30, ccSetAdvStageOffset 0xab16f0 → 0x5c5320 (Matrix), ccSetCameraByCoord 0xab2c40
- **Stage-Kennung = CRC32 (MSB-first, wie 0x127c020) des Namens** als vorzeichenlose Zahl: 277 von 278 CCD_STAGE_-
  Konstanten in der EXE passen (Ausnahme CCD_STAGE_NONE = 0xFFFFFFFF) → eigene Stages per Zahl ansprechbar
  (STAGE_NH_KONOHA = 0xde78e705 = 3732465413.0). Suche per Kennung: 0xa7bb30 (Abenteuer), 0xa7bc00 (Kampf)
- Stage-Plätze: Stand-Demo-Verwalter 0x610040() → [+0x90] Instanz, 8 Plätze (Kennungen +0x150), 0x5ddf10 legt eine
  Stage in einen freien Platz (Objekte über 0xa84030 → 0xa7fc30, gleicher Code wie Kampf-Stages mit bis 146 Objekten);
  mit Schalter n∈{1,2} zusätzlich 0x1deed0 (Storm-Kollision aus `_hit`, überspringt sa82z/sa83z)
- Boden-Shader: S4-Boden 0x7f010 (4 Texturen, 2 UV) gibt es auch in R2B-Stages (21×) → unterstützt; Material-Format
  0x53 ebenfalls (17× in sa82). Nur der Fluss nutzt S4-eigene Shader (0x7f006/0x3f003/0x3f002); Connections-EXE hat
  988 DXBC-Shader (S4: 978); Suche über alle 209 Connections-Stages: 0x7f006 in 32 Dateien (sd01d, sd04b …),
  0x3f003 in 11, 0x3f002 in 38 (u. a. modesel_nsa) → Fluss-Shader werden unterstützt, Fluss bleibt drin
- **v20**: AdvStageInfo **ein** Eintrag STAGE_NH_KONOHA = alle 47 Objekte von AREA01–05 + SKY01 (Vorlage AREA01);
  advStaStageParam → [STAGE_NH_KONOHA]; Szenen-Skript wie native R2B-Szene (ccChangeStage mit Zahl, Offset 0, Licht-
  Block, ZRange, Ende mit ccClearStage); Blenden schwarz 0xFF000000 (vorher -1 = weiß); DLL: Ausblende schwarz,
  beim Szenen-Ende ccClearStage (0x5c4df0) nach ccEndStandDemoMode, Diagnose-Log der Stage-Plätze
  („Stage-Diagnose … Plätze …“ muss beim Freilauf-Start de78e705 im ersten Platz zeigen)

## v20-Test + Endlos-Laden (2026-12-05) → v21
- v20 im Spiel: ganz Konoha sichtbar (Boden, Himmel, Straßen, Fluss, Hokage-Gebäude), Stage-Diagnose de78e705 aktiv,
  Nutzer lief Tor → Hokage-Platz. Aber: „es fehlen sehr viele Gebäude“ (dunkle Schatten-Flecken am Boden)
- **Endlos-Laden beim Start**: eine andere KI hatte am 01.12. data1.cpk neu geschrieben (Log endete nach
  ccSceneGameRoot). Behoben durch install.py (baut jedes Archiv aus *.orig neu). Gegenprobe: Inhaltsverzeichnisse von
  data1/2/3 gleich Original, Stichproben gleich, ersetzte Dateien gleich Build; Spielstart bis Titelbildschirm geprüft.
  (Ihre Testschalter NH_TEST/NH_MAP/NH_KEEP_OBJ in build_hub.py sind ohne Umgebungsvariable wirkungslos; die Annahme
  „SA70A = leere Story-Variante“ war falsch – die Häuser kommen über Platzhalter, siehe unten.)
- **Platzhalter-Häuser**: Clumps sa70a_areaNN_dmy01..05 (Datensatz nutzt je Gebiet dmyNN = vollständigste Gruppe)
  enthalten Koordinaten `sa70a_area03_dmy_house67_01` usw.; die Modelle liegen in der Bibliothek sa70z.xfbin
  (83 Häuser sa70z_houseNN/house_objNN, dentyu, Bäume). Aufbau beim ccChangeStage-Schalter 1: 0x1deed0 → 0x1df5c0:
  „_dmy“ entfernen, die ersten strlen(Stage-Kürzel) Zeichen durch Bibliothekskürzel ersetzen, ab letztem „_“
  abschneiden → `sa82z_house67`; Bibliothek aus Tabelle 0x17b4020 {"data/stage/sa82z.xfbin","sa82z"} (bzw. sa83z, wenn
  Kürzel „sa83“ enthält). Stage-Kürzel = Name ohne „STAGE_“, klein (0x58c640/0x58c270) → muss 12 Zeichen haben
- **v21**: Stage heißt STAGE_SA70A_AREA90 (Kürzel sa70a_area90, 12 Zeichen; CRC 0x766fc649, keine Kollision);
  DLL biegt beim Hub-Start (nh_set_stage(NH_DEMO)) die Tabelle auf „data/stage/sa70z.xfbin“/„sa70z“ um und beim
  Zurück ins Menü (NH_OFF) wieder auf das Original (nur wenn die Tabelle die erwarteten Originalzeiger hält)

## v22 (2026-12-05): Laufen wie Ninja-Welt-Turnier (Storm Revolution), Kamera
- Nutzer: Karte vollständig sichtbar (v21 Häuser ok). Wunsch: normale Laufanimation für alle Kinder aus Storm Revolution
  (Ninja-Welt-Turnier), dann Kamera und NPCs
- Storm Revolution liegt unter C:\Program Files (x86)\Steam\...\NARUTO SHIPPUDEN ULTIMATE NINJA STORM REVOLUTION;
  Archive data/sim/*.cpk mit maskierter TOC (cpk_list.decrypt_utf), Dateien ab 0x800+FileOffset, NICHT verschlüsselt,
  große Dateien „geteilt“ (inneres CPK mit ITOC, Teile CRILAYLA) → tools/rev_cpk.py (extract / extract_bytes)
- Turnier heißt intern „Fighting Festival“ (data/rpg/fesmot*.xfbin = nur Schienen-Angriffe). Die Freilauf-Bewegungen
  der Kinder liegen in **data/rpg/1cmnbod1r.xfbin**: 1cmnnut0/wlk0/run0/jmp1/lan1/trn0… je _m/_f, Anm-Version 121,
  Ziel-Clump 1cmnbod1 (alle 184 verwiesenen Knochen/Teile gibt es in Connections data/spc/1cmnbod1.xfbin)
- v22: Datei ins Patch-Archiv, Ladeskript lädt sie, Start-Animation 1cmnnut0_m/_f; DLL fl_anim: stehen/gehen
  (Shift oder leichter Stick)/rennen, Mädchen 1skr 1ino 1hnt 1ten 1tmr → _f. Kamera 480 cm hinten, 160 cm hoch,
  Ziel 105 cm (leicht von oben)
- NPC-Vorarbeit: Revolution hat Konoha-Bewohner data/rpg/kmen01-04, kwma01-04, kboy/kgir, ksyn, ktnn, kgnn (je
  bod1 + getrennte Haar-Clumps hair_a/b/c, Zusammenstellung über mobLooksInfo) und Bewegungen in rmobbod1.xfbin
  (xmen/xwma/xsyn/xold nut/spk/wlk am Skelett rcmn00bod1, xboy an rcmn01bod1; Tiere rcat/rdog/rbrd …)

## v23 (2026-12-05): weiße Puppe behoben
- v22-Test: Figur erschien als weißer Block-Dummy. Ursache: Stand-Demo-Figuren nehmen den Clump der Animation; die
  Revolution-Bewegungen hängen am gemeinsamen Skelett 1cmnbod1 → dessen Dummy-Körper wurde gezeichnet
- tools/retarget_motion.py: je Kind eine Kopie data/rpg/nh_<code>mot.xfbin, Clump/Anm/Knochen 1cmn → <code>
  (Knochen nur, wenn die Figur sie hat: 82–84 von 184; fremde Kleidungsknochen bleiben auf 1cmnbod1, das geladen wird
  → jeder Verweis auflösbar, geprüft mit check()). Animationen heißen jetzt z. B. 1nrtrun0_m, DLL fl_anim entsprechend
- Gebäude: alle Hausplätze der genutzten dmy-Gruppen haben ein Bibliotheksmodell; in den übrigen Varianten nur ein
  zusätzliches Haus (Gebiet 3, house09 bei Welt −3110/25630, nur in dmy04). Leere umzäunte Grundstücke mit Brettern =
  Wiederaufbau, auch in Storm 4

## v24 (2026-12-05): Konohamarus Turnier-Lauf, kindeigenes Stehen, Tempo, F9-Markierung
- v23-Test: Figur gestreckt und ohne Kopf (gemeinsame 1cmn-Bewegungen bringen Knochenlängen und Modell-/Material-
  Spuren eines anderen Skeletts mit). Nutzer: Konohamaru nehmen (einzige Turnierfigur in Kindergröße); Lauf zu
  schnell animiert, Tempo zu langsam; Gebäude fehlen weiterhin
- Revolution: data/rpg/2knkbod1r.xfbin (Konohamaru Turnier: nut0, run0, run1, jmp, lan, spk, kein Gehen);
  data/rpg/<kind>bod1r.xfbin je Kind mit eigenem <kind>nut0 (direkt an die Figur gebunden, alle Verweise in
  Connections vorhanden; Temari braucht data/spc/1tmracc1.xfbin für 1tmrfan2)
- tools/kid_motion.py: subset() (nur 2knkrun0 + Seite 0), retarget(): Clump und vorhandene Knochen 2knk → Kind,
  Animationen eindeutig <kind>nh…, Modelle/Materialien/fremde Knochen bleiben bei Konohamaru; Connections'
  data/spc/2knkbod1.xfbin wird mitgeladen (alle 208 Verweise dort vorhanden) → check() alles auflösbar
- Patch-Archiv: + 15 × <kind>bod1r.xfbin, 15 × nh_<kind>run.xfbin. DLL: stehen <kind>nut0, rennen <kind>nhrun0,
  immer 12 cm/Bild (nur Renn-Animation vorhanden); F9 schreibt „MARKIERUNG F9: Position …“ ins Log
- Gebäude: Haus-Exemplare in dynamischen Listen (0xa80df0, keine Obergrenze); alle Hausplätze haben Modelle → Ort
  der Lücke per F9 vom Nutzer nötig

## v25 (2026-12-05): Figur beim Rennen sichtbar, Gebäude-Diagnose
- v24-Test: Stehen gut, beim Rennen verschwindet die Figur. Ursache: Die Modellliste im Anm-Clump-Block (nach den
  Knochen/Materialien) legt fest, welche Modelle gezeichnet werden; dort standen Konohamarus Modelle (2knk00t0 …),
  die an der Kind-Figur nicht existieren → nichts gezeichnet
- tools/kid_motion.py: anim_models() liest die Modelle der kindeigenen <kind>nut0 (Revolution), model_map() setzt
  jedes Konohamaru-Modell auf das gleichnamige Kindmodell (Rest auf übrige Kindmodelle). Konohamaru hat 8 Modelle:
  bei Sakura (Wimpern), Neji (Byakugan, sonst unsichtbar) und Temari (Fächer 2) fehlt beim Rennen je 1 Modell
- DLL: Diagnose-Haken 0xa80df0 (rdx = Haus-Info): protokolliert während des Hubs Texte/Zahlen jeder angelegten
  Platzhalter-Instanz („Haus N: …“, max. 1500) → mit F9-Markierungen fehlende Häuser zuordnen
- Tests: tests/test_ablauf.exe aus dem Ordner tests starten (Speicherdatei wird dort gesucht)

## v26 (2026-12-05): fehlende Häuser, Kinder-Knochenlängen beim Rennen
- Haus-Protokoll v25: je Gebiet genau die Häuser aus sa70a_areaNN_dmy01 angelegt (zweimal je 51). Bedeutung:
  areaNN_dmyMM = Häuser von Gebiet NN aus Gebiet MM gesehen (Fernsicht); dmy01 von Gebiet 03 nur 8 von 45 Häusern.
  Die Stage wählt für alle Gebiete …_dmy01 (Spielcode 0x1deed0/0x1df5c0, Sonderfälle nur für SA70D/SA80D/H/L)
- build_hub.full_house_sets(): in sa70a.xfbin Namen/Pfade tauschen …_dmy01 ↔ …_dmyNN (Gebiete 02/03/04) →
  „dmy01“ = volle Gruppe (02: 51, 03: 57, 04: 46 statt 42/13/2 Platzhalter). Nur area03 house09_01 (nur in dmy02plus) fehlt
- Strecken beim Rennen: Anm-Ortskurven (Kurve 0; 92× Format 5 konstant, 13× Format 6 mit Schlüsseln) tragen
  Konohamarus Knochenlängen. kid_motion.fix_bone_lengths(): Ort aus der kindeigenen <kind>nut0; bewegte Ortskurven
  (Becken-Wippen) = Lauf − Konohamaru-Ruhe (2knknut0) + Kind-Ruhe. Anm-Format siehe kid_motion.py (anm_parse/anm_build,
  verlustfrei geprüft). Kurvenkopf-Feld 4 = Datengröße (außer Sichtbarkeit)
- Storm 1: auf dem PC nicht vorhanden (Steam: Revolution, Storm 3 FB, Storm 4, Connections; PS3: Generations, 3 FB, Revolution)
- Storm-4-Abenteuerkamera: Klasse ccAdvCameraFree (NSUNS4.exe), Werte nicht als Datei vorhanden

## v27 (2026-12-05) – Fortfahren / Neu anfangen (Nutzer: „Ja/Nein-Abfrage“)
- Natives Ja/Nein-Fenster = ccUiFlashDialog, Aufbau wie Optionen „Ohne Speichern beenden“ (0x8e6af0):
  Speicher 0x1272600(0x220) → Ctor 0x810320(dlg, name, 0) → Text 0x813160(dlg, Nachrichten-Schlüssel, 1) → 0x812cd0(0)
  → [+0x1fc]=1 → 0x8114d0 → 0x810d90(0/1) → 0x8118a0 → Öffnen 0x8116a0. Fertig [+0x1d4]==3, Ergebnis [+0x1d0]:
  0 Ja, 1 Nein, -1 Zurück. Schließen 0x811870 + Vtable[0](dlg,1)
- Text advMainMenu_007 „Möchtest du diese Episode wirklich von vorn beginnen?“ (nativ): Ja = Figurenauswahl,
  Nein/Zurück = gespeicherte Figur (letzte Zeile gewaehlt= in ninjaheroes_save.txt). Ohne Speicherstand keine Abfrage
- Ort: Hauptmenü-Zustand Decide 0x891660 (HOOK_SKIP): nativ wartet er auf Menü zu (0x782ab0) + BG-Animation fertig
  (0x79bd80) → genau dann öffnet die DLL das Fenster und hält Decide an, bis es beantwortet ist → FadeOut nativ
- Fortfahren: 0x3-Load-Steuerung (jetzt HOOK_SKIP) lädt sofort die Hub-Dateien (nh_hub_prepare) und bleibt danach aus →
  0x3 bleibt in Load, 0x3-Update startet den Hub, Hub-Ende → POP BIS 0x7 (wie bisher). Kein Lade-Symbol (Vollbild-Laden)
- Nebenfund: „EpisodeContinue“ (0xb1b410) = „Weiter zur nächsten Episode?“ (NARUTOstory_System_004), passt nicht
- Offline-Test 7 (Nein/Ja/Zurück) + alle alten: ALLE TESTS OK. Installiert, im Spiel noch nicht getestet

## Test v27 (2026-12-05) + DLL v28
- v27: Hauptmenü blieb nach Bestätigen auf Narutos Pose stehen (Arme hinter dem Kopf), keine Abfrage. Ursache: Storm-4
  modesel_adv00_out00 ist eine Schleife (Anm-Kopf loop=1, 110 Bilder) → Fertig-Bit [anim+0x38] Bit 0 (0x560c08, nur
  Phase 0 + 0x12a3c00 fertig) kommt nie → Decide wartet ewig. Storm-4-adv00: ent00 20 / loop00 15 ohne Schleife,
  in00 / out00 Schleifen. Einen langen Abgang gibt es in Storm 4 nicht
- v28: Phase 0 = loop00 (Reaktion, 15 Bilder). Sicherung im Decide-Haken: Animation nach 240 Bildern nicht fertig →
  Bit selbst setzen ([bg 0x21d7608]+0xa0 → +0x38 |= 1) + Protokoll. Offline ALLE TESTS OK, installiert

## Test v28 (2026-12-05) + v28b: Renn-Animation repariert, Tempo
- Test v28: Ja/Nein-Fenster erscheint, kein Hänger mehr. Renn-Animation: Arme/Beine rutschen aus dem Körper; Animation
  und Laufen viel zu schnell
- Ursache Rutschen: Anm-Knochen-Indizes zählen ab Map-Eintrag 2 (0 Null, 1 die Animation; Clump-Index 0 = refs[2]).
  kid_motion._locs nahm refs[i] → jede Knochenlänge landete beim Nachbarknochen (Becken bekam Wirbelsäule usw.)
- Fix (tools/kid_motion.py): _bone_base (+2, geprüft am Clump), Ruhelagen aus den Skeletten skel_pos(data/spc/<code>bod1)
  (nuccChunkCoord: Ort 3f, Drehung 3f, Größe 3f): neu = alt − Konohamaru-Ruhe + Kind-Ruhe → 67 Knochen exakt Kindlänge,
  11 bewegte Ortskurven (Wippen) verschoben, 27 ohne Gegenstück bleiben
- Tempo: Lauf 2knkrun0 = 18 Bilder/Zyklus (0.3 s bei 60 Bildern/s), Konohamarus Fuß schiebt ~10 cm je Animationsbild
  (Bein-Vorwärtskinematik, scratchpad stride.py). slow_down(): Zyklus ×1.5 = 27 Bilder (Format 6/0xa Bildnummern
  gestreckt, 0x11-Quaternionen je Bild neu abgetastet, /16384). DLL FL_RUN 12 → 6 cm/Bild (Kinderbein ×0.84, ÷1.5)
- Offline-Tests ALLE TESTS OK (Freilauf-Test 800 Bilder), installiert

## Test v28b (2026-12-06): alle Gebäude da; Laufen zu langsam für die Animation → Tempo je Kind gemessen
- Rückmeldung: ALLE Gebäude sind da. Lauf-Animation schneller als das Vorankommen (Füße rutschen)
- Ursache: Schätzung 6 cm/Bild falsch – die Beinkette brauchte die Biped-Wurzel `<code>00t0` (trall → t0 → pelvis → spine
  → thigh → calf → foot) und FK mit konjugierter Quaternion (−x, −y, −z, w). Richtig gemessen (Fuß am Boden, nach ×1.5):
  ~11 cm je Bild, je Kind verschieden → DLL fl_run_speed() Tabelle je Kind (1nrt 10.8 … 1tmr 12.2, sonst 11.0)

## NPCs aus Storm 4 (2026-12-06)
- Quelle: Storm 4 `data/rpg/WIN64/advCommonParam.xfbin` (Patch 12): mobPlacementParam (Gruppen sa70a_area01–05, 234
  Einträge à 152 Byte: +0x38 Aussehen, +0x40 Animation, +0x58 Name, +0x60 Ort xyz Welt (z oben), +0x6c Drehung Grad),
  mobLooksParam (527 × 0x50; Eintrag zu Name i beginnt bei T+0x50·(i+1): +0x18 Modell, +0x20 Animationsdatei,
  +0x38 → Teile: +0x08 Körper-Clump, +0x10 Farbe 0–2, +0x18 → Haar (Datei, Clump, Farbe, Kopfknochen), +0x48 Familie)
- Konoha: 136 Menschen (10 Platzhalter bei 0,0,0 weggelassen). 81 mit Connections-Modell (data/sta/sta_mob/sta_mob_mdl:
  sta_<fam>_0<Farbe+1>bod1, sta_<fam>hair_<x>0<Farbe+1>; Familien kboy/kgir 01–02, kmen/kwma 01–04),
  55 nur in Storm 4 (ktnn, kgnn, stnn, smen, swma, ksyn, ctnn, atnn) → 13 Storm-4-Modelldateien data/rpg/<fam>bod1.xfbin
  unverändert ins Patch-Archiv (gleiches Format; Farbe nur Variante 0 – Storm-4-Textur enthält 3 Bilder, Auswahl
  macht die Storm-4-Laufzeit)
- Nicht dabei: Tiere (Katzen, Hunde, Vögel, Hasen), Gegenstände (Töpfe, Kisten, Papier, Schilder), Speicherpunkte,
  Story-Figuren (rguy, r2sai, r2knk, r2tmr, rebs, rizm, rktt, raob)
- Connections-Weg (wie R2B-Szenen d2_c010_s010_sta_010): Lade-Skript ccLoadFile(sta_mob_mdl, Storm-4-Modelle,
  data/rpg/nh_mob_konoha.xfbin); Haupt-Skript ccCreateAnmObjectWithPosRotScale(Objekt, Datei, Anm, x, y, z, rx, ry, rz,
  Größe) je NPC (Ort/Drehung = Storm-4-Platzierung, rz = Winkel), Ende ccDeleteAnm. Testschalter NH_NO_MOB=1 = ohne NPCs
- `tools/mob_crowd.py` baut je NPC eine Anm-Seite (Aufbau wie sta_mob_<gebiet>.xfbin: Null, Anm, Clump+Coords+Material+
  Model je Clump, Page, Index; Extra-Verweise je Eintrag, Clump-Verweis mit Modellnamen):
  - Körperknochen = Storm-4-Kurven x{men,wma,boy,old,syn}bod1r unverändert (Storm 4 bindet rcmn00/rcmn01 auch nur
    über den Namen), Format 8 (Euler) → 0x0a; Zusatzknochen (head01, spine_01, …) = Ruhelage
  - Modellknoten „ body“ und Haar wie nativ gebacken: Haarwurzel = Welt(head01) je Bild, Haar-Modellknoten und
    „ body“ = Umkehrung der Elternwelt (Welt = Objekt). kgnn01 hängt „ body“ an trall statt pelvis → deshalb gebacken
  - Material-Einträge (23 Kurven) wie nativ
- Konventionen (am nativen sta_sa82a_area01_m00 nachgerechnet, Haarwurzel = FK(head01) auf 0,1 cm): gespeicherte
  Quaternion q, FK mit konj(q); Format 8/Coord-Euler → q = Rz(−z)·Ry(−y)·Rx(−x); Kurvenkopf Feld 4 = Datenlänge
  (außer Format 11); Format 0x10 = 3×int16 (6 Byte, kid_motion KEY_SIZE korrigiert); Ort-Kurven n+2 Schlüssel
  (letzter Bild −1), Drehung n+1. Querverweise zwischen Clumps in den Koord-Paaren gibt es nativ (7khm), nicht genutzt
- Storm-4-Steh-Animationen schauen bei Drehung 0 nach −Y; aus Gesprächsgruppen geschätzt Blick = Drehung − 90°
  → rz = Storm-4-Winkel (im Spiel prüfen: Gesprächspaare müssen sich ansehen)
- Prüfung offline: alle 136 – Körperknoten/Haarknoten Welt = Objekt (< 0,04), Haar am Kopf (< 0,06); einige Storm-4-
  Animationen sind Sitzen (Kopf ~60 cm) bzw. stehen erhöht (xmennut16 Füße +57 cm) – so in Storm 4 autoriert
- Größe: nh_mob_konoha.xfbin 9,3 MB, Storm-4-Modelle ~4 MB; Patch-Archiv 173,6 MB (48 Dateien). Installiert,
  im Spiel noch nicht getestet. Risiko: 136 Anm-Objekte gleichzeitig (Speicher/Leistung) → Abhilfe NH_NO_MOB=1

## Test NPCs v29 (2026-12-06) → v29b
- Rückmeldung: einige NPCs fehlen, komische Skelette, manche haben „Bälle oder Besen“; Laufen ganz leicht schneller,
  Animation deutlich langsamer; Menüs (Karte, Pause) sollen kommen
- Ursache NPC-Fehler: konstante Drehungen (Format 0x0a) hatten nur 1 Schlüssel. Nativ IMMER 2: Bild 0 + Abschluss
  Bild −1 (sta_mob: 509 von 509). Das Spiel liest sonst hinter der Kurve weiter → zufällige Drehung von trall (ganzer
  NPC verdreht/im Boden = „fehlt“), Becken (Skelett) und Haarknochen (Zöpfe/Dutts wie Bälle/Besen). Fix mob_crowd._cq
- Geprüft: alle Verweise der 136 NPC-Seiten lösen in sta_mob_mdl/Storm-4-Modellen auf; keine Obergrenze für
  Anm-Objekte (ccCreateAnmObjectWithPosRotScale 0xaa27f0 → 0x534be0 → 0x60baa0: wachsende Liste mgr+0x158).
  Drehwinkel-Argumente in Grad, Reihenfolge z, y, x (0x12818f0/0x12818a0/0x1281850)
- Tempo: RUN_SLOW 2.0 (36 Bilder je Zyklus), DLL FL_RUN_GAIN 1.08 (Füße rutschen dadurch etwas – gewünscht).
  Offline ALLE TESTS OK. Patch-Archiv installiert; DLL konnte nicht kopiert werden (Spiel lief) → install.py erneut

## Storm-4-Abenteuer-Menü + Karten (Wunsch 2026-12-06, Entscheidung: Storm-4-Menü mit Karte, Speichern/Hauptmenü,
## Optionen, Gegenstände/Missionen; Vollbild-Karte UND Minimap)
- Storm 4: data/ui/flash/OTHER/map_l (Vollbild-Karte, tex_area/area_01–17), map_sm (Minimap, tex_map/map_sa70a…),
  adv_field, adv_todo, xcmn_menu
- Connections-EXE enthält noch: Pfade map_sm/tex_map/map_sa70a.xfbin …, adv_field/adv_field.swf, xcmn_menu.swf;
  Klassen ccUiFlashAdvStartTop (vtable 0x18f22b8, ctor 0x732810 – kein direkter Aufrufer), ccUiFlashAdvCmnHud
  (ctor 0x72de90, erzeugt in ccAdvUiManager 0x51b710), ccUiFlashAdvItemPalette, ccUiFlashAdvStartMenuTutorial
  (ccSceneAdvStartMenuTutorial 0x6817c0), ccUiFlashPauseMenuBackToFreeMove (vtable 0x18ffaf8, ohne Aufrufer),
  ccSetBattlePauseMenuSelectToFreeMoveInfo. → nächster Schritt: prüfen, ob StartTop/Karten-Code vollständig ist
- 2026-12-06: v29b-DLL eingespielt (Spiel war zu), Patch-Archiv + DLL byte-gleich im Spielordner
- Befund Menüs:
  - ALLE Storm-4-Abenteuer-gfx liegen in Connections lose unter data/ui/flash/OTHER/ und sind byte-gleich mit
    Storm 4: map_sm.gfx, map_l.gfx, adv_field.gfx, adv_todo.gfx, map_sw.gfx, …
  - Die Bilder (tex_map/map_sa70a, tex_area, Icons) liegen in data3.cpk
  - map_sm.gfx = Minimap UND Storm-4-Startmenü: RequestOpen/RequestClose, RequestLoadMiniMap, SetPlayerPos/
    SetPlayerDirc, ChangeExpansionMap/RequestOpenExpansionMap (große Karte), CreateIconListMenu/SetMenuText/
    SetMenuNum/SetCloseMenu (Symbol-Menü), SetMapName
  - map_l.gfx = Weltkarte (SetCurrentArea, SetCursX/Y, advMainMenu_040)
- Spielcode:
  - Eine Steuerklasse für map_sm gibt es NICHT mehr. Nur die Bildtabelle ist noch da: 0x1886050, Stage → map_sm/tex_map,
    sa70a–d → map_sa70a; benutzt von 0x584180 ← 0x583f90 ← ccAdvStageLoadState 0x5831f0
  - ccUiFlashAdvStartTop gehört zu start_top.swf und ist nicht die Karte
- Noch registrierte Storm-4-Abenteuer-Szenen (Szenen-ID → Erzeuger):
  - 325 ccSceneAdventure
  - 336 SelectMenu
  - 337 Shop
  - 340 StartMenuEvent
  - 341 StartMenuMemory
  - 342 NingEdit
  - 343 StartMenuItemList
  - 344 Collection
  - 345 StartMenuTutorial
  - 346 Todo
- Plan:
  1. DLL lädt map_sm.gfx als eigenes Flash-Objekt (wie Ja/Nein-Fenster v27) → Minimap mit Spielerposition/-richtung
  2. Start → große Karte + Symbol-Menü (map_sm). Menüpunkte:
     - Gegenstände → Szene 343
     - Missionen → 346 (Todo)
     - Optionen → Connections-Optionen
     - Speichern/Hauptmenü → Speicherdatei + Hub beenden
     - Karte → map_l

## Minimap – Stand 2026-12-06 (noch NICHT eingebaut/getestet)
- Lua ccSetIsCreateMap / ccSetAreaInMoveWorldMap / ccUpdateMapEventIconState sind in Connections leere Stubs → DLL muss selbst
- EXE-Flash-Bausteine (ccUiFlash.cpp):
  - Lader anlegen 0x72b8d0(name) (0x80 Byte, Ctor 0xc0f4f0); Datei anfordern 0xc0fb10(lader, pfad, 0); geladen? 0xc0f9a0(lader, pfad)
  - UI-Objekt: 0x1272600(0x60,…) + Basis-Ctor 0x72b060; Film anlegen 0x72b870(ui, &handle, pfad, 1, 4, 0), handle danach
    mit 0xea5e70 freigeben; Film entladen 0x72bb50(ui, pfad), dann Vtable[0](ui, 1)
  - AS aufrufen: 0x72c5d0(ui, pfad, "_root.all_nut", funktion, ergebnis*|0, args*, n); ohne Argumente 0x72c350(ui, pfad, obj, fn)
  - GFx-Value 0x30 Byte: +0/+8 = -1, +0x10 ObjIface 0, +0x18 Typ (3 int, 5 Number=double, 6 String=char*), +0x20 Wert;
    Ctor 0x106460, Dtor 0x106500
  - Pfad wie nativ: "data/ui/flash/FLASH_PLAT/map_sm/map_sm.swf" (adv_field nutzt dieses Muster)
- map_sm.gfx (all_nut legt sich selbst an und ruft RequestOpen): Aufrufe RequestLoadMiniMap("sa70a") → tex_map/map_sa70a.xfbin,
  SetStageLtPos(-30000, 54000), SetStageLt2RbLength(60000·√2 = 84852.8), SetXRightVector(true), SetYDownVector(true),
  jedes Bild SetPlayerPos(x, y) und SetPlayerDirc(grad, 0). Konoha-Bild 1024² passt: x=0 → Bildmitte, Hokage-Gebaeude oben
- Storm-4-Hilfsfunktionen (GetMiniMapScale, GetDircOnMap, …) lieferte die S4-EXE → fehlen → `build_map_sm.py` patcht
  IsSplitStage → false und SetPlayerDirc → rotation = 1. Argument. Gebaut: build/ui/flash/OTHER/map_sm/map_sm.gfx,
  Stapelpruefung der geaenderten Methoden ok (Rest-Meldung in 450 ist identisch zum Original)
- Pfeil-Drehung vermutlich 90 − Figur-Blick (falls Pfeil bei 0 nach oben zeigt) – im Spiel pruefen
- **DLL v30 (eingespielt 2026-12-06, im Spiel noch ungetestet)**: Hub-Zustand Load → mm_request (Lader "NinjaHeroesMiniMap",
  bleibt bestehen); ab Freilauf aktiv (Bild 75) Film anlegen, warten bis GetSelect eine Zahl liefert (= all_nut da), dann
  SetStageLtPos/SetStageLt2RbLength/SetX/YVector/RequestLoadMiniMap("map_sa70a"); jedes Bild SetPlayerPos(x, y) +
  SetPlayerDirc(90 − Blick, 0); Hub-Ende vor ccClearStage → mm_free. Anfangsbytes der 8 EXE-Funktionen werden geprüft.
  Offline-Test: Ablauf mit Attrappen ok. install.py kopiert map_sm.gfx (Original in original/map_sm.gfx, restore setzt zurück).
  Log-Zeilen "Minimap: ..." in ninjaheroes.log. Sicherung: dll/ninjaheroes_v30.c.bak
- **Test v30 (Nutzer-Bild)**: Minimap-Rahmen, Pfeil und Anzeigen da, aber Kartenbild leer → Storm 4 lädt das Bild nativ
  vorher über den Datei-Lader (Tabelle 0x1886050: "data/ui/flash/FLASH_PLAT/map_sm/tex_map/map_sa70a.xfbin"). v31 fordert
  es mit an und legt den Film erst an, wenn beides geladen ist.

## Startmenü (DLL v31, 2026-12-06, im Spiel ungetestet)
- Storm-4-Startmenü = start_top.gfx; die EXE hat noch die komplette Klasse **ccUiFlashAdvStartTop** (vtable 0x18f22b8,
  ohne Aufrufer): Ctor 0x732810, [3] Update 0x7332e0, [4] Init 0x732c60(obj, auswahl, oberste, ohne_hilfe), [5] Schließen
  0x732be0, [0] Dtor 0x732920. Rückruf-Objekt [obj+0x50] (Flash ruft GetSelect/SetNext/GetDispTop/SetDispTop/OutHeader/
  SetClosed/CreateReturnWindow/IsOpenMemory/IsOpenShinobi50): +0x10 Auswahl, +0x14 oberste Zeile, +0x18 SetNext (−1),
  +0x1c SetClosed, +0x24/+0x28 Erinnerungen/Shinobi50 (0 = ausgeblendet), +0x38 Ergebnis Zurück-Fenster (Ja = 0)
- Einträge (start_top-AS): eventcheck_000, [advStartMenu_014 Erinnerungen], [sub_outline_00140 Shinobi50], item_list_003,
  item_list_000, collection_000, advStartMenu_015; Select-Taste → natives Fenster advsystem_000 (Zurück zum Hauptmenü)
- DLL: start_top.swf wird mit der Minimap vorgeladen; Controller-Start oder Tab öffnet, Figur steht solange; Ja im
  Zurück-Fenster → Hub verlassen (wie Back). Gewählte Punkte schließen das Menü vorerst nur (Log "Punkt N gewaehlt")
- Offen: Funktionen der Punkte (Karte/Gegenstände/Missionen/Optionen), Vollbild-Karte, Speichern

## DLL v32 (2026-12-06) – Minimap-Bild + Überspringen-Dialog
- ~~Kartenbild fehlt in Connections~~ FALSCH (v32-Irrtum): `map_sa70a.xfbin` liegt in Connections `launch/data3.cpk`
  (identisch mit Storm 4). Die v32-Kopie im Patch-Archiv ist in v33 wieder raus. Echte Ursache siehe v33.
  DLL wartet seit v32 nur noch auf map_sm.swf (nicht auf das Bild).
- **„Diesen Film wirklich überspringen?“ über dem Startmenü:** Hub = Stand-Demo. ccDemoCtrl 0x5bdc20 läuft, solange die
  Überspringen-Taste (Start/Tab) gedrückt ist, zählt `[ctrl+0x310]` hoch (0x5bdf2e) und öffnet ab 2 s Gesamt-Haltezeit
  den Dialog (`[ctrl+0x2f8]`, Ctor 0x7df1a0). Zähler wird nur nach dem Dialog zurückgesetzt → Drücken sammelt sich.
  ctrl = `[[[0x21d7490]+0x238]+0x28]` (= ccGame+0x238). DLL setzt den Zähler im Hub jedes Bild auf 0 (`demo_noskip`).

## v33 (2026-12-06) – Test v32: Karte leer, Minimap blieb im Hauptmenü, Text zu hoch
- **Karte leer – echte Ursache:** `RequestLoadMiniMap` ruft `InitJumpList` (Schnellreise-Liste) → `GetPlaceName` /
  `CalcMiniMapScale`→`GetMiniMapScale` (EXE-Function-Variablen, fehlen in Connections) → Ausnahme bricht die Methode VOR
  `addEventListener(COMPLETE, OnLoaded)` ab → `m_isLoaded` bleibt false, Bild wird nie skaliert/verschoben (man sah nur
  die leere obere linke Bildecke). `build_map_sm.py` Patch 3: `m_isPermitJump = false`, kein `InitJumpList`.
  Kartenbild 1024², LT (-30000, 54000), 60000 breit: Hub-Start (0, 1000) liegt am Haupttor unten – passt.
  Weitere fehlende Function-Variablen nur bei Tasten in UpdateMiniMap (R-Stick hoch → RequestChangeExpansionMap,
  R1 → RequestCallEventWindow): brechen nur das eine Bild ab.
- **Minimap blieb im Hauptmenü:** Hub endet über `nh_bms_onenter` (0x14a schließt sich bei End selbst), nicht über den
  End-Zweig von `nh_demo_update` → `mm_free` lief nie. Jetzt `nh_set_stage(NH_OFF)` → `nh_hub_ui_free()` (st_close +
  mm_free) auf jedem Weg.
- **Menütext zu hoch:** `build_start_top.py`: `txt_menu` (smb_font, Pivot links-mitte) im Sprite `smb_menu_5` per
  PlaceObject3-Matrix 9 px (180 Twips) tiefer. Bühne 1920x1080. Lose Datei, `install.py` sichert/stellt `original/start_top.gfx`.
- Offen: Menü-Navigation mit Controller „langsam/verzögert“ – Menü nutzt native `GetPadRepeat`/`GetPadPress`
  (ExternalInterface), Ursache unklar. Startmenü zeigt „Tutorial“ (Tutorial-Buch steht auf NICHT drin).

## Items / Läden – Entscheidungen 2026-12-06
- Items + Ryo in der **eigenen Ninja-Heroes-Speicherdatei** (nicht im Connections-Spielstand).
- Item-Liste **wie Storm 4**: drei Reiter Gebrauch / Wichtig / Materialien, Storm-4-Items, native Symbole/Texte.
- **Startpaket** (einige Items + etwas Ryo beim ersten Hub-Start), danach Kauf im Werkzeugladen (Storm-4-NPC).
- Befund: Szene 343 ccSceneAdvStartMenuItemList ist in Connections ein Stummel (Select-Zustand = `ret`), die
  Steuerklasse für start_item.gfx fehlt. start_item.gfx braucht Function-Variablen auf _root.all_nut:
  GetWindowStringItem, GetWindowStringPossNum, GetListString{Use,Imp,Mat}Item, Get{Use,Imp,Mat}ItemNum/Data,
  GetItemIconData, SetDecide, SetSelectItemIndex, SetClosed, SetNewStateOff, SetSelectMode, SetErrorEnter.
  Nachbau wie ccUiFlashAdvStartTop::Init (0x732c60): Handler-Objekt (Vtable [0] Dtor, [1] Call(this, p):
  p+0 Rückgabe-GFxValue, p+0x20 Argumente (je 0x30), p+0x30 UserData=Index; Zahl setzen 0x10d7c0(ret, double)),
  Funktionswert 0xea5d00(film, &val, handler, index), Objekt 0xea5d40(film, &val, "_root.all_nut"),
  Member setzen iface->vt[0x28](iface, data, name, &val, isDispObj). film = Knoten in [ui+0x30] (std::map, Schlüssel
  0x127c020(swf-Pfad), Wert +0x30).
- Läden: ccSceneShop (337) + Shop-UI-Klassen existieren in Connections; S4 shopItemParam.bin.xfbin fehlt in Connections
  (S4 launch/dataRegion.cpk WIN64, patch/12: shopItemParamR2B).

## DLL v34 – Item-Liste (2026-12-06)
- Startmenü → „Item-Liste“ (SetNext 2) öffnet die native `start_item.swf` (Storm-4-Item-Menü, 3 Reiter). Die DLL legt die UI selbst an
  (0x72b060/0x72b870), setzt die 18 Function-Variablen auf `_root.all_nut` (0xea5d00 + SetMember) und ruft `Initialize(0)` auf.
- Daten: `dll/nh_items_gen.h` (von `build_items.py` aus Connections-ItemInfo, nur Storm-4-Kennungen): 88 Items
  (Gebrauch 49, Wertvoll 19, Materialien 20). Namen/Texte nativ aus dem Nachrichtensystem (c_bat_xxx).
- Inventar in `ninjaheroes_save.txt`: `startpaket=1`, `ryo=`, `item.KENNUNG=Anzahl` (andere Zeilen bleiben erhalten).
  Startpaket einmalig: Wundsalbe ×3, Gute Wundsalbe ×1, Kraftmahlzeit ×1, Material 001 ×2, 1000 Ryo.
- Schließen (SetClosed) → UI frei, Startmenü öffnet wieder (`g_st.reopen`).
- Offline-Test `tests/test_items.c`: ALLE TESTS OK. Installiert: DLL md5 e7dbb5fc4c…. **Noch nicht im Spiel getestet.**
- Offen: Werkzeugladen-NPC (Szene 337 ccSceneShop, Sortiment aus S4 shopItemParam), Ryo-Abzug.

## DLL v35 – Item-Liste Platzhalter (2026-12-06)
- Test v34: Minimap mit Karte OK. Item-Liste öffnet sich, zeigt aber nur Platzhalter („4.▮▮▮▮▮“ in den Reitern, „W“ in den Zeilen),
  alle Reiterleisten sichtbar → `Initialize` lief nicht durch (sie blendet mc_list_03..07 aus, bevor sie Daten holt).
  Log dazu fehlte (Spiel danach neu gestartet → Log überschrieben).
- Vermutung: Initialize zu früh (1 Bild nach Anlegen), `all_list` noch null → TypeError beim ersten getChildByName.
- v35: warten bis `_root.all_nut.all_list` ein Objekt ist (mind. 2 Bilder), dann registrieren + Initialize.
  Diagnose: jeder Rückruf beim 1. Aufruf geloggt („Items: Flash ruft …“), danach `m_useItemString` gelesen
  (Typ 6/46 = Initialize lief). CCD_ADV_START_MENU = 0 bestätigt. DLL md5 64c408bfcd….

## DLL v36 – Diagnose Item-Liste (2026-12-06)
- Test v35: weiterhin Platzhalter. Log: Initialize(0) nach 2 Bildern aufgerufen, aber **kein einziger Rückruf** („Flash ruft“ fehlt),
  m_useItemString danach Typ 0. Im Screenshot fehlen mc_list_03..07 → Initialize lief bis ~Offset 196 und brach beim ersten
  Rückruf GetListStringUseItem ab (Funktions-Var vermutlich null).
- Gegen nativen Code geprüft (ccUiFlashAdvStartTop::Init 0x732c60, Rückruf 0x732980): 0xea5d00(film,&fv,handler,userdata),
  SetMember vt[5](iface,data,name,&fv,isDObj), Freigabe 0x106500 = iface vt[2] – alles identisch. Parameterblock: +0 ret,
  +0x20 args (Wert bei +0x20), +0x30 userdata bestätigt. Native Filmanlage nutzt aber 0x72b8a0(ui,&h,pfad,1,0) statt 0x72b870(…,1,4,0).
- 0x72c5d0: (ui, pfad, obj, fn, ergebnis*, args*, n), n wird 0 wenn args NULL; ruft iface vt[6] (Invoke).
- v36 loggt: SetMember-Erfolg, zurückgelesener Typ (GetMember vt[4]), Probeaufruf GetListStringUseItem, und vor/nach Initialize
  m_inputPad / m_useItemString / m_mode / mc_list_03.visible. DLL md5 148c3b8ce5….

## DLL v37 – Item-Liste: Funktionen kommen an (2026-12-06)
- Log v36: SetMember 18/18 ok (Funktionswert Typ 0x48, all_nut 0x4a), zurückgelesen = Funktion, Probeaufruf GetListStringUseItem
  landet in der DLL und liefert Typ 0x46 (Zeichenkette). Initialize läuft (mc_list_03.visible true → false).
  → Registrierung ist NICHT das Problem. m_inputPad/m_useItemString per GetMember nicht lesbar (interne Namespaces).
- 0x72b8a0 = 0x72b870 mit festem 3 statt 4 (Ebene) – irrelevant.
- Texte: smb_font.SetText → m_fontSymbolCtn[mc_txt] (smb_font2).SetText → TextField `txt` (m_font).text.
- v37 loggt: Rückrufe aus Initialize (Bitmaske nach Probeaufruf zurückgesetzt), gelieferter Reitertext, und liest
  `all_list.mc_list_00.txt_list.mc_txt.txt.text` sowie den Titel `all_item.mc_title.mc_txt_own.txt_own.mc_txt.txt.text` direkt.
  DLL md5 6c525e4282….

## v38 – Ursache Item-Platzhalter gefunden: falsche xcmn_list-Bibliothek (2026-12-06)
- Log v37: Initialize blendet mc_list_03 aus, ruft aber nie GetListStringUseItem → Abbruch dazwischen.
- start_item.gfx ist in Storm 4 und Connections **identisch** (md5 6d2dfdd4…), importiert `..\xcmn_list\xcmn_list.swf`.
  Connections' xcmn_list wurde umgebaut: nut_list mit mc_list_00..10, **ohne mc_cursol_t/b**, Leisten mit mc_txt_list (+ mc_icon)
  statt txt_list. Storm 4s nut_list: mc_list_00..07 + mc_cursol_t/b (xcmn_menu.nut_cursor_m), Leiste txt_list/mc_new/mc_check.
  → `getChildByName("mc_cursol_t").visible` = TypeError; die 2 Extraleisten unten im Screenshot = mc_list_08..10.
- Fix (nativ): `build_start_item.py` – Storm-4-xcmn_list.gfx unverändert als `OTHER/xcmn_list/xcmn_lis4.gfx`, in start_item.gfx
  nur Importpfad `xcmn_list.swf` → `xcmn_lis4.swf` (1 Byte, ABC unverändert). start_top behält die Connections-Bibliothek.
  Importe der S4-Bibliothek (icon_checkbox, xcmn_font, icon_new, xcmn_menu) gibt es in Connections.
- install.py: installiert/stellt wieder her start_item.gfx + xcmn_lis4.gfx (Backup install_v4.py.bak). DLL v38 loggt zusätzlich
  mc_cursol_t.visible. md5: DLL 53df9473…, start_item.gfx 370453b5…, xcmn_lis4.gfx 14502540….
- Offen: ob das Spiel eine NEUE lose Datei lädt (bisher nur vorhandene ersetzt). Falls nicht: ins Patch-Archiv oder andere Lösung.

## v39 – Absturz beim Öffnen eines Reiters (2026-12-06)
- Test v38: Storm-4-xcmn_list wird geladen (neue lose Datei funktioniert!), mc_cursol_t gefunden, Initialize läuft komplett
  (GetListString Use/Imp/Mat). Beim Wählen eines Reiters: GetUseItemNum, SetSelectMode, GetWindowStringPossNum, GetUseItemData
  → **Absturz** c0000005 bei exe+0xe5c8da (mov rax,[r15]; r15 = [rbp+0x50] – sieht nach GFx-Speicherbereinigung aus).
  Eintrag in der Windows-Ereignisanzeige 14:27:51. GetItemIconData wurde nicht mehr erreicht.
- Geprüft: Vorbelegung leerer Werte (-1/-1 wie nativ 0x177b6d0), Setter 0x1a6780 (Typ 6 unverwaltet) / 0x10d7c0 (Typ 5) wie nativ.
  Nachrichteneintrag: Name + Beschreibung (z. B. 'Wundsalbe' / '<color red>Minimal Gesundheit</color> …').
- v39 loggt it_fill schrittweise (Elementtyp, Item, Name, Länge der Beschreibung, „it_fill fertig“) und das Ende jedes
  Daten-Rückrufs → nächster Absturz zeigt, ob er in unserem Code oder danach im Flash/der Engine passiert. DLL md5 cb43ead2….

## Test v39 + Storm-4-Vergleich (2026-12-06)
- Item-Liste: Reiter zeigen jetzt Texte (Items/Wertvoll/Materialien). Wahl „Wertvoll“ (leer) → GetImpItemNum, SetErrorEnter,
  SetDecide → **Absturz 14:40:07 bei exe+0x79959e** (rcx = [0x21d7608]+0x2f8, Verwalter fehlt). Aufrufkette: 0x780720 =
  ExternalInterface **ScriptUnloadXfbin** (registriert bei 0x5870a; 0x780950 = ScriptIsLoadedXfbin) → 0x7998f0 → 0x799580.
  Der Xfbin-Skriptlader-Verwalter [0x21d7608] existiert im Hub nicht. Vermutlich auch Absturz 1 (0xe5c8da) über die Symbol-Lader.
  → Lösung offen: Verwalter bereitstellen oder Handler in der DLL absichern (bei [0x21d7608]==0 nichts tun / selbst laden).
- Storm 4 nennt die Reiter „Verbrauchs-Item“, „Schlüsselitem“, „Ninja-Schatz“ (unsere Schlüssel item_list_012/015/020 falsch).
- Vergleichsliste Storm 4 ↔ Ninja Heroes: siehe Antwort an den Nutzer 2026-12-06 (Kopfzeile „Hauptmenü“/„Item-Liste“ + Ryo-Anzeige,
  Hintergrund-Unschärfe, Minimap/Zähler im Menü ausblenden, Kamera tiefer/flacher, Begleiter, Minimap-Symbole, NPC-Symbole).

## v40 – Item-Absturz abgesichert, Reiternamen, Kamera (2026-12-06)
- ScriptUnloadXfbin (0x780720) / ScriptIsLoadedXfbin (0x780950): HOOK_SKIP-Vorschalthaken (Prolog 48 89 5c 24 10), überspringen,
  wenn [0x21d7608] (Hauptmenü-Hintergrundobjekt, im Hub null) null ist. Log einmalig „Items: Script…Xfbin ohne Verwalter“.
  ScriptLoadXfbin (0x77ff40 → 0x7ec490) prüft selbst auf null. Erster Absturz (0xe5c8da) evtl. andere Ursache – im Test beobachten.
  **KORREKTUR v43:** Zuordnung war um einen Eintrag verschoben. Richtig: 0x780720 = ScriptLoadXfbin, 0x780950 = ScriptUnloadXfbin,
  0x780500 = ScriptIsLoadedXfbin, 0x77ff40 = PopScrollHelp (siehe v43). Die beiden Haken schützen also Laden/Entladen – passt.
- Nachrichten per CRC: 0x10b73a0(mgr [0x2335d20], crc) → Eintrag +0x10 Name (Feld a), +0x18 Text (Feld b) (= 0x109b080).
  Reiter wie Storm 4: 0x7350a1b2 „Verbrauchs-Item“ (b), 0xb6654ee6 „Schlüsselitem“ (b), 0xca49ecf1 „Ninja-Schatz“ (a).
  Weitere: 0x1bd4f630 „Item-Liste“, 0x1256cd5e „Sieh dir Items an, die du besitzt.“, 0xeb04c7e3 „Du hast keine Items.“
- Kamera: aus Storm-4-Bild ausgemessen (Horizont ~21 %, Füße ~62 %, Kopf ~40 % der Höhe, FOV waagerecht 58):
  FL_CAM_DIST 600→950, FL_CAM_H 280→260, FL_CAM_TH 115→90 (~10° statt ~15° Neigung). build_hub.py CAM_EYE (0,50,260),
  CAM_TGT (0,1000,90) (Backup build_hub_v40.py.bak). test_ablauf nutzt jetzt die Konstanten.
- md5: DLL 83e7a126…, common.cpk 07485de7….
- Offen aus Vergleich: Kopfzeile + Ryo-Anzeige, Hintergrund-Unschärfe, Minimap/Zähler im Menü ausblenden, Pergament rechts erst
  nach Reiterwahl, Begleiter, NPC-/Minimap-Symbole, NPC-Dichte, Schriftgröße der Leisten.

## v41 – Ursache Item-Absturz: falscher Interface-Index (2026-12-06)
- Test v40: Xfbin-Absicherungen gepatcht. Absturz 15:05:39 bei exe+0xe5c8dd (gleiche Funktion 0xe5c760 wie Absturz 1),
  direkt in GetUseItemData, noch **vor** der ersten it_fill-Logzeile → in arr_size.
- Nativ (0x785b70, liest itemName aus einem Flash-Array): **GetElement = Objekt-Interface vt[12] (+0x60)**
  (iface, data, idx, &out); GetMember vt[4] (+0x20), SetMember vt[5] (+0x28), Release vt[2]. Unsere Annahme vt[9] GetArraySize /
  vt[11] GetElement war um 1 verschoben (vt[9] trifft etwas anderes → Absturz in der AS3-Laufzeit).
- v41: GetElement über vt[12]; keine Größenabfrage mehr: m_ItemInfo hat immer 7 Einträge, m_itemLoader genau m_itemNum
  (= unser Get*ItemNum = inv_count). DLL md5 aca3260d….
- Kamera v40 im Test noch nicht bewertet (kein Screenshot).

## v42 – Item-Liste läuft ohne Absturz, Namen fehlen (2026-12-06)
- Test v41: kein Absturz. it_fill füllt 3 Einträge (Elementtyp 0x48, Feld 0x49), GetItemIconData 3 Lader, SetClosed → zurück
  ins Startmenü, Hauptmenü-Rückkehr ok. Aber Name/Beschreibung leer: 0x10b7460(mgr, "c_bat_148") findet nichts, obwohl
  msg_key("item_list_012") funktioniert und c_bat_148 in der deutschen messageInfo steht (crc 0xd3c61e7f = „Wundsalbe“).
- Hash 0x127c020 = CRC-32 nicht gespiegelt (Polynom 0x04c11db7, Start/Ende ~0) → `nh_crc` in der DLL (getestet).
- v42: Ausweichkette Schlüssel → CRC (0x10b73a0); beim 1. leeren Item Diagnosezeile „Text fehlt“ mit beiden Eintragszeigern,
  msg_key-Ergebnis und Gegenprobe Reiter-Eintrag. Vermutung: Itemtexte in einer im Hub nicht geladenen Nachrichtenbank.
  DLL md5 siehe build_log_v42 / install.
  **KORREKTUR v43:** work/msg_ger/messageInfo ist **Storm 4s** deutsche Datei (20147 Einträge, beginnt e9 03), nicht Connections.
  Connections' msg_ger.xfbin (NUCC, 28358 Einträge) hat die Storm-4-Itemtexte (c_bat_*), shop_117 und c_bat_633 gar nicht.

## v43 – Item-Liste: Storm-4-Texte fest, Regeln exakt wie NSUNS4.exe (2026-12-06)
- Test v42 (Nutzer: „Es fehlen alle Items und Text fehlt auf der linken Seite“): Log zeigt alle Text-Abfragen leer
  (Eintrag Schlüssel/CRC = 0), Reiter 1 mit 3 Items gefüllt, aber ohne Namen. Ursache: Texte fehlen in Connections (s. o.).
- Storm-4-Code ausgelesen (NSUNS4.exe, Abbild scratchpad s4img.bin):
  - Überschriften 0x62e11b: item_list_012 (b) „Items“, shop_035 (b) „Anzahl“ (v42 hatte falsch „Anzahl im Besitz“),
    shop_117 (b) „Verbrauchs-Item“, item_list_023 (b) „Schlüsselitem“, c_bat_633 (a) „Ninja-Schatz“.
  - Listen: 0x62d884 Verbrauch = **nur Art 2**; 0x62d164 Wertvoll = Art 1 (und 3, gibt es nicht); 0x62d580 Material = Art 4.
    **Kampf-Items (Art 0) stehen in Storm 4 nicht in der Item-Liste.** Eintrag 0xa0 Bytes: +0 Kennung, +8 Name (Feld a),
    +0x10 Anzahl, +0x18 Bild, +0x50 isFileName, +0x58 Beschreibung (Feld b), +0x90 isNew, +0x94 isUse.
  - Bild 0x73340c: Art 2 nach m48 (0 up_atk1, 1 up_dif1, 2 up_ckr1, 4 up_sts2, 5 up_atk1), Art 1 key_item,
    Art 4 Datei icon_item2/mtr_<(m48-600)/10>_<Spalte>.xfbin, Art 0 duel_item/<Schlüssel>.xfbin. („ning“ in v34–v42 war falsch.)
  - Material-Beschreibung = c_bat_613 (b) mit <string 1 /> Form (c_bat_665/663/664/666 a, Spalte 5 c_syu_00 b) und
    <string 2 /> Metall (c_bat_662/661/660/659 a = Bronze/Vollsilber/Vollgold/Platin); Ersetzer 0xab9600 („<string %d />“).
  - isUse: Art 2 = 1, Briefe (LETTER_ITEM_) = 1. **Wir lassen isUse = 0**: bei 1 ruft OK SetDecide + DisablePad und wartet auf
    das Spiel (EnablePad) → Liste würde hängen, solange „Benutzen“ nicht eingebaut ist.
- build_items.py (Backup build_items_v42.py.bak) schreibt Name/Beschreibung/Überschriften als UTF-8 (Oktal-Folgen, Gegenprobe)
  in nh_items_gen.h und prüft: Name/Text vorhanden, kein <string> übrig, Bildmarke existiert in icon_item (Connections UND S4),
  Metall/Form passen zum Namen. 77 Items: Liste 0/1/2/3 = 29/9/19/20; weggelassen BATTLE_ITEM151–161 (c_char_*, kein S4-Name),
  COSTUME_MATERIAL_021–025.
- DLL: it_call 0–4 = NH_TXT_*, it_fill nimmt NH_ITEMS[].name/.desc; Nachrichten-Hilfsfunktionen entfernt.
  Diagnose: nach GetItemIconData im nächsten Bild „Items: Zeile k: visible/Bild“ für mc_bar_00..02 und .mc_item.
- ExternalInterface-Tabelle (Registrierung 0x56f30) je Eintrag {Hash +0, Flag +4, Name +8, Funktion +0x10}:
  PopScrollHelp 0x77ff40, ScriptLoadXfbin 0x780720 (→ 0x7998f0 mit [0x21d7608]), ScriptUnloadXfbin 0x780950
  (→ 0x79c1b0 mit [0x21d7608]), ScriptIsLoadedXfbin 0x780500 (nur [0x21be8c0], sicher). Haken-Namen/Log korrigiert.
- **Offen:** Material-Bilder (Datei-Symbole) laden im Hub nicht, weil ScriptLoadXfbin ohne [0x21d7608] übersprungen wird →
  Material-Zeilen ohne Bild (Name/Anzahl/Text ok). Lösung braucht den Xfbin-Verwalter im Hub. „Benutzen“ noch nicht eingebaut.
- Tests: test_items (neu: Tabellenprüfung, Überschriften, Verbrauch/Material-Füllung, Zeilen-Diagnose), test_ablauf, test_col:
  ALLE TESTS OK. Build ohne Warnung. Installiert: DLL md5 8fe6c977…, start_item.gfx 370453b5…, xcmn_lis4.gfx 14502540…
  (unverändert). Backups: ninjaheroes_v43pre.c.bak, nh_items_gen_v42.h.bak, test_items_v42.c.bak, XInput9_1_0_v42.dll.bak.

## v44 – Kamera näher, eigene Menütexte, Startabfrage, Kopfzeile „Hauptmenü“, Unschärfe (2026-12-06)
Nutzerwünsche (Test v43, 3 Bilder): Kamera viel zu weit weg; Menü-Hintergrund leicht verschwommen; Kopfzeile „Hauptmenü“
wie Storm 4; Startfenster „Wie möchtest du Ninja Heroes spielen?“ mit Neues Spiel / Fortfahren + Rückfrage „Fortschritt wird
gelöscht“; Startmenü-Texte Ereignis-Details → Ninjas, Sammlung → Team-Formation, Tutorial → Erhöhen; laufende NPCs; Kostüm
im Hub. Neue Freigabe: Designs/Texte aus Storm 4, Revolution, Storm 1, Naruto Online nutzen; Positionen frei, solange es
nativ wirkt.
- **Kamera:** FL_CAM_DIST 950 → 600, Höhe 260 → 205, Ziel 90 → 100 (Neigung bleibt ~10°, Horizont ~21 %, Figur ~1,6× größer).
  build_hub.py CAM_EYE (0, 400, 205), CAM_TGT (0, 1000, 100) (Backup build_hub_v44pre.py.bak).
- **Text-Schicht (DLL):** Nachrichten-Suche 0x10b7460(mgr, Schlüssel) (Prolog 40 53 48 83 ec 20) und 0x10b73a0(mgr, crc)
  (Prolog 48 8b 49 18 44 8b d2) mit neuem Hakenmodus **HOOK_RET** (test rax,rax; jz; ret). Eigener Eintrag (+0x10 a = "",
  +0x18 b = Text) nur solange `g_msg_scope` passt: NH_MSG_START (Startmenü offen), NH_MSG_ASK / NH_MSG_ASK2 (Startabfrage).
  Weitere Nachschlage-Wege geprüft: alle 53 Verweise auf den Verwalter [0x2335d20] gehen über diese zwei Funktionen
  (bzw. Bank-Verwaltung 0x10b5c80/0x10b5e10/0x10b6eb0/0x10b7540/0x5a1bb0 – keine Menütexte).
  - start_top: Menüpunkte per ExternalInterface MessageConvert (0x77fd40 → 0x109b0c0 → 0x10b7460) bzw.
    MessageConvertParam (0x77fdb0 → 0x109b200); Hilfezeile SetScrollHelpId mit scrollHelpMsg
    [eventcheck_001, advStartMenu_008, advMainMenu_014, item_list_005, item_list_002, collection_002, tutorial_check_012].
  - Texte: eventcheck_000 „Ninjas“, collection_000 „Team-Formation“, advStartMenu_015 „Erhöhen“; Hilfe eventcheck_001
    „Sieh dir deine Ninjas an.“, collection_002 „Stelle dein Team zusammen.“, tutorial_check_012 „Erhöhe die Werte deiner
    Ninjas.“ (Hilfetexte von mir im Storm-Stil formuliert – Funktionen der drei Punkte noch offen).
- **Startabfrage:** ccUiFlashDialog 0x813160 holt die Knopftexte sofort über 0x109b0c0("MSG_Yes"/"MSG_No") → Bereich vor dem
  Anlegen setzen. Fenster 1 (advMainMenu_007 → „Wie möchtest du Ninja Heroes spielen?“, Knöpfe „Neues Spiel“ (0) /
  „Fortfahren“ (1), Zurück = Fortfahren). Neues Spiel → Fenster 2 (gleicher Schlüssel → „Möchtest du Ninja Heroes wirklich von
  vorn beginnen?\nDein bisheriger Fortschritt geht verloren.“, Ja/Nein nativ). Nein/Zurück → wieder Fenster 1.
  Ja → Figurenauswahl mit `g_nh_reset_pending`; erst bei **bestätigter** Figur `nh_reset_progress`: ninjaheroes_save.txt →
  ninjaheroes_save_alt.txt (eine Sicherung), Items/Ryo neu (Startpaket), dann neue Datei. Abbruch der Auswahl = nichts gelöscht.
  Ohne Haken (EXE passt nicht) erscheinen die nativen Texte (Episode/Ja/Nein) – Ablauf bleibt gleich.
- **Kopfzeile:** ccUiFlashAdvStartTop::Init (0x7331ed) sucht Eigenschaft „xcmn_header“, ruft Initialize(1) 0x760850,
  SetTitle(4) 0x75f9a0, SetMoney(Ryo, 0) 0x760290 (r8≠0 = nur merken), InAnm 0x75f0a0; OutAnm 0x75f5c0. Im Hub fehlt das
  Objekt → DLL legt es wie 0x3 an (0x877105): 0x98 Byte, Ctor 0x75ec50, Film 0x75f1c0(kopf, 5) (Schlüssel „xcmn_header“
  [0x200c600], Datei data/ui/flash/FLASH_PLAT/xcmn_header/xcmn_header.swf, wird mit dem Minimap-Lader angefordert),
  Freigabe 0x75efd0 + Vtable[0](kopf,1) (Vtable 0x18f4950, [3] Update 0x760a40 – nicht nötig, wir rufen direkt).
  xcmn_header SetTitle(int): Titel 4 = ../msg_head/LANG/head_start.xfbin (Storm 4 und Connections gleich) =
  natives Connections-Schriftbild „Hauptmenü“ (msg_head/ger/head_start.xfbin, PNG 384×106 geprüft).
  Einblenden bei jedem Öffnen des Startmenüs (wie Storm 4 Init), Ryo = Ninja-Heroes-Ryo (inv_load vorher), Ausblenden wenn
  Startmenü/Item-Liste zu; bleibt beim Wechsel Startmenü → Item-Liste stehen.
- **Unschärfe:** Storm 4 SetAdvBlur 0x4e2554 (Regler [[0x15e76b8]+0xfc98]+0xa8), Werte im Abenteuer 0x48da60:
  (0, 50, 50, 20, 0.8, 2.0, 0.0, 0, 50); Erinnerungs-Menü 0x5a2f00: (0, 50, 50, 20, 1.0, 2.0, 0.0, 0, 20); aus = InitAdvBlur 0.
  Connections hat denselben Regler (Felder +0x70…+0xd0, ein Feld weniger) als ccSetBlur-Kern **0x5c2740**(Typ, f1, f2, f3,
  f5→+0xd0, f6→+0xc8, Bilder→+0xb0/+0x90, Bilder→+0xb4/+0x94) im Stand-Demo-Verwalter 0x610040()+0xf0 (= Hub), aus über
  ccInitBlur-Kern **0x5c1310**(0, 0,0,0, 0,0) (sofort). DLL: an (0, 50, 50, 20, 0.8, 0.0, 0, 20) beim Öffnen, aus beim Schließen
  und am Hub-Ende. Prologe aller Kopfzeilen-/Unschärfe-Funktionen werden geprüft (FX_FUNCS), sonst aus.
- Tests: test_ablauf neu „0. Eigene Texte“ (HOOK_RET auf nachgebauten Suchen, Bereiche, CRC = Spieldatei), Startmenü prüft
  Texte/Kopfzeile (Init1;Title4;Money1000,0;In;Out;)/Unschärfe, Hub-Ende gibt Kopfzeile frei, Abfrage 7 mit Rückfrage
  (Nein → zurück, Ja → Auswahl, Abbruch behält Fortschritt), neu 8 „Fortschritt zurückgesetzt“. test_items, test_col: OK.
  ALLE TESTS OK, Build ohne Warnung. DLL md5 0b6537ba…. Backups: ninjaheroes_v44pre.c.bak, test_ablauf_v43.c.bak,
  XInput9_1_0_v43.dll.bak.
- **Offen:** laufende NPCs (Storm-4-Wegdaten + Lauf-Animationen, Anm-Objekte je Bild bewegen), Kostüm im Hub (gewählte
  Kostüm-Nr. aus der Auswahl → Modell-Datei; Roster-Eintrag +0x00 „Kürzel+Kostüm“, +0x10 Kostüm-Nr.), Funktionen der Punkte
  Ninjas/Team-Formation/Erhöhen, Item-Liste in eigener Gestaltung (neue Freigabe).
- Installation v44 (17:51–17:54:23): Spiel wurde zweimal **während** install.py gestartet → hing beim Laden (data1.cpk/
  data2.cpk halb geschrieben, alte DLL). Danach geprüft: DLL md5 0b6537ba… und common.cpk c8c174f5… gleich Build;
  staParam/advStaStageParam/AdvStageInfo (data1) und sta_script (data2) im Spielordner byte-gleich mit build/.
  **Merke:** install.py dauert ~3–4 min – Spiel erst nach „fertig: normal“ starten.

## v45 – Laufende Bewohner wie Storm 4 (2026-12-06)
Nutzerwunsch (Bild 2): „NPCs, die um die Map frei herumlaufen“ – zuerst vor dem Kostüm.
- **Storm-4-Daten** (advCommonParam.xfbin, Patch 12), Gebiet sa70a_area01:
  - `moveMobAreaNum` (56 Byte je Gebiet): +0x30 Anzahl Läufer **60**, +0x34 davon auf Laufwegen **25**
    (NSUNS4.exe 0x4f6cb4: zu erzeugen = +0x30 − vorhandene; Laufweg-Läufer solange vorhandene < +0x34)
  - `mobLoiteringRootParam` (76 Byte je Laufweg): +0x00 12× int (−1), +0x30 Punkt A, +0x3c Punkt B (Welt cm, z oben),
    +0x48 Winkel. Konoha: 25 Laufwege entlang der Hauptstraße (Y 3–371 m)
  - `mobLooksListParam` (72 Byte): +0x30 Aussehen, +0x38 Laufanimation, +0x40 **Tempo in cm je Bild** (an den Füßen
    nachgemessen: xmenwlk00 2,8 ↔ 3,0; xwmawlk00 ~2 ↔ 3,0; xboywlk00 1,4 ↔ 2,0; xboywlk03 ~10 ↔ 8–10 (rennende Kinder);
    xoldwlk00 0,93 ↔ 1,0), 46 Aussehen (kmen/kwma/kboy/kgir/ktnn/kgnn/ksyn/rold…) – alle mit vorhandenen Modellen baubar
  - Navigationsnetz `data/navimesh/WIN64/nav_mesh_sa70a_area01.bin.xfbin` (S4 launch/dataRegion.cpk, 1,2 MB):
    Recast/Detour („VAND“ v7), Kopf 2,1,153 Kacheln + dtNavMeshParams (orig −162.4/−5.76/−453.0 m, Kachel 14,4 m),
    153 Kacheln / 564 Polygone, danach Tile-Cache (Hindernisse, nicht gebraucht). **Netz (x,y,z) m = Welt (X, Z, −Y)/100**
    (aus den Grenzen eindeutig; alle 50 Laufweg-Endpunkte liegen auf dem Netz, Höhe ±0,35 m). Ganz Konoha.
  - Storm-4-KI: ccAdvThinkMoveMob / ccAdvThinkMoveRootManager (0x20ff4c baut Punktpaare i≠j) – in Connections nur
    Reste (ccSetEnableMoveMob, Navmesh-Pfadformat), die Lauf-KI fehlt.
- **Umsetzung:**
  - `tools/navmesh.py`: Detour-Kacheln lesen (Polygone, innere Nachbarn, Kachelränder wie connectExtLinks: Seite 0/2/4/6,
    gleiche Randkoordinate, Überlappung, Höhe ≤ 0,9 m; 558/563 Randkanten verbunden), Detail-Dreiecke für genaue Höhe,
    Teilnetze (45; Hauptnetz 299 Polygone, Endpunkte auf Inseln rasten bis 5 m aufs Hauptnetz ein), A* + Trichter.
  - `tools/mob_walk.py`: 25 Pendler A→B→A, 35 freie Rundgänge über 5 zufällige Laufweg-Endpunkte (≥ 15 m Abstand),
    Aussehen gleichverteilt aus mobLooksListParam, fester Startwert 7004; Wege an Rampen/Treppen unterteilt, bis die
    Netzhöhe ≤ 25 cm vom geraden Verlauf abweicht (1106 Punkte, zusammen 21,3 km). Erzeugt `dll/nh_walk_gen.h`.
  - `mob_crowd.build(..., walkers)`: Läufer-Anm-Seiten nh_walk_00–59 mit der Storm-4-Laufanimation (läuft auf der
    Stelle: trall konstant 0), gleicher Bau wie stehende NPCs (Hilfsfunktion `make`). nh_mob_konoha.xfbin 10,5 MB,
    196 Menschen (60 laufend), 14 Storm-4-Modelldateien. Hub-Skript legt sie am Startpunkt an, löscht sie am Ende.
    Testschalter NH_NO_WALK=1 (nur stehende).
  - DLL: Kerne der Skriptbefehle **ccSetAnmPosition 0xab1d20 → 0x5359c0(name, x, y, z)** und **ccSetAnmRotation
    0xab1f90 → 0x535a70(name, rx, ry, rz)** (Grad; beide: 0x610060 Stand-Demo aktiv, Verwalter 0x610040, Objekt per
    Namens-CRC 0x60ddd0 → Liste +0x170/+0x178, Knoten [obj+0x70] +0x40 Ort, +0x4c Drehmatrix; Rz/Ry/Rx 0x12818f0/
    0x12818a0/0x1281850). Prologe geprüft. Ab Bild 2 der Hub-Szene (auch beim Einblenden und bei offenem Menü):
    Tempo je Bild, Drehung = Laufrichtung + 90° (Storm-4-Bewohner blicken bei 0° nach −Y; Konvention wie Spieler
    atan2), höchstens 6°/Bild, Tempo × cos(Restwinkel) → Wenden mit Schritten; an Ecken anhalten statt überschießen.
    Höhe = Storm-4-Kollisionsboden: ab letzter Höhe + 45 cm, sonst ab Netzhöhe + 1 m (Netz liegt ~20 cm über dem Boden
    und glättet Treppenabsätze zu Rampen – bis 1,3 m Unterschied auf Absätzen, Kollision ist maßgeblich wie beim Spieler).
    Log: „Laeufer: 60 Bewohner laufen los“, „Laeufer: N von 60 Anm-Objekten gefunden“, alle 30 s Ort von nh_walk_00.
- Weitere Script-Kerne gefunden (nicht genutzt): ccMoveAnm 0xaad600, ccTransformAnm 0xab1ad0, ccSetAnmScale 0xab2200,
  ccSetAnmMotionForWaitFrame 0xabd5e0.
- Tests: test_ablauf „Laeufer“ (nachgebaute Ort/Dreh-Kerne): 60 Läufer, ab Bild 2 jedes Bild, nie schneller als
  Storm-4-Tempo, Blick = Laufrichtung (Toleranz Wende), alle am Kollisionsboden, 1094/1106 Wegpunkte ≤ 60 cm vom Boden
  (Rest Treppenabsätze), 0/1046 Wegabschnitte mit Wand. tests/dbg_walk.c: 20 000 Bilder × 60 ohne Fehler.
  test_items, test_col OK.
- Bekannt/offen: Läufer gleicher Animation starten im selben Schritttakt (Anm startet bei Bild 0; Phasenversatz
  bräuchte verschobene Kurven); keine Ausweich-KI (Läufer gehen durch den Spieler/einander); Storm-4-Läufer-Auswahl
  vermutlich gewichtet/zufällig zur Laufzeit – hier fest. Backups: ninjaheroes_v45pre.c.bak, build_hub_v45pre.py.bak
  (= Stand v44), tools/mob_crowd_v44.py.bak, tests/test_ablauf_v44.c.bak.
- Installation v45 (18:26–18:30:11, Spiel war zu): ALLE TESTS OK (test_ablauf mit Läufern, test_items, test_col), Build
  ohne Warnung (build_log_v45.txt). DLL md5 f8eeb99b… (Backup XInput9_1_0_v44.dll.bak = 0b6537ba…), common.cpk
  fe6ae224… – beide im Spielordner gleich Build; staParam/advStaStageParam/AdvStageInfo (data1) und sta_script (data2)
  im Spielordner byte-gleich mit build/. install_log_v45.txt: „fertig: normal“.
- **Im Spiel zu prüfen:** ninjaheroes.log „Laeufer: 60 Bewohner laufen los“ und „Laeufer: N von 60 Anm-Objekten gefunden“
  (N muss 60 sein); Läufer bewegen Beine (Anm-Zustand +0x54/+0x64 friert Animation nicht ein?), Blick in Laufrichtung,
  Füße am Boden (Treppen!), Bildrate mit 196 Anm-Objekten.

## Wünsche nach Test v45 (2026-12-06) – Entscheidungen
- Test v45: Läufer ok (Log „60 von 60 Anm-Objekten gefunden“). Neue Punkte vom Nutzer:
  1/5. Kostüm wird im Hub nicht gezeigt; auch das am Charakter als Preset angelegte Zubehör (z. B. Schwert) soll sichtbar sein
  2. Minimap muss beim Pausen-/Startmenü geschlossen werden
  3. Gehen fehlt bei leicht gedrücktem Stick; Renn-Animation zu schnell, Fortbewegung zu langsam
  4. Lebensanzeige oben links wie im Duell; R2 = Sprint, verbraucht langsam Chakra, erst wieder bei vollem Chakra möglich
- Entscheidungen (Rückfrage): Anzeige = Porträt + Leben + Chakra (1P-Seite wie Duell, ohne Sturm/Erwachen/Unterstützer);
  Sprint = **Wechsel vom Ninja-Heroes-Rennen auf das Duell-Rennen der Figur** (eigene Kampf-Animation); Chakra voll → leer
  in **8 s** Sprint, Aufladen leer → voll in **4 s**; normales Rennen **Tempo +30 %, Animation −20 %**
- Befund Kostüm: Auswahl schreibt BattleSelectParam+0xF0 Figur, **+0xF4 Kostüm** (Test 17:57: 46/2 = „1nrt02“).
  playerSettingParam (0x40 je Eintrag): +0 Kennung, +4 Figur, +8 Kostüm, +0x10 Name „1nrt02“. 1nrtbod1.xfbin hat Clumps
  1nrtbod1 + 1nrtbod2 (1ssk 2, 1skr 3, sonst 1; Farben über <code>bod1_col2/_col3). Native Wege: Lua ccCreateCast 0xaa2b00
  → 0x5b96b0(Figur, Name, Kostüm) → Stand-Demo 0x60bf30 → Figur 0x5d3030(cast, {Figur, Name, Kostüm}); ccCreateCastAdvTournament
  0xaa2bf0 → 0x5b9790(Spieler, Team) liest BattleSelectParam[Spieler*0x250 + Team*0x70 + 0xF0/0xF4] selbst.
  Zubehör: data/accessory/*.xfbin + accessoryParam/accessoryExceptionParam/accessoryNotAttachParam (data1).

## v46 – Kostüm, Gehen, Sprint mit Chakra, Lebensanzeige wie Duell, Minimap im Menü zu (2026-12-06)
- **Kostüm (Punkt 1/5):** je Kostüm > 0 baut build_hub.py eine eigene Szene `nh_hub_<code>_<k>` mit
  `ccCreateCast(PL_ID, code, k)` wie die native Vorlage ads_s010_sta_020 (PL_ID = Figur-ID; Grundszenen bleiben
  ccCreateCastByChunk). Modell je Kostüm aus duelPlayerParam `<code>prm_bas` (+8×(k+1), leer = Grundmodell); das
  Ladeskript lädt zusätzlich `data/spc/<modell>bod1.xfbin`. 8 Kostüm-Szenen (23 Szenen gesamt): 1gar/1=1gax, 1knk/1=1knx,
  1nrt/2=opnr, 1sik/1=1six, 1ssk/1=1ssx, 1ssk/2+3=1ssy, 1tmr/1=1tmx (Kostüme ohne eigenes Modell → Grundszene).
  DLL: liest BattleSelectParam **+0xF4**, speichert `kostuem=N` hinter `gewaehlt=N` (alte Dateien ohne Zeile → 0),
  `nh_pick_hub_demo(figur, kostuem)` wählt die Szene aus `nh_costume[]` (dll/nh_motion_gen.h, von build_hub.py).
  **Zubehör (Schwert usw.) noch nicht** – Folgeschritt (accessoryParam/data/accessory).
- **Gehen (Punkt 3):** Revolution `1cmnwlk0_m` (Mädchen 1skr/1ino/1hnt/1ten/1tmr: `_f`) aus data/rpg/1cmnbod1r.xfbin
  je Kind umgebunden wie das Rennen, Knochenlängen an Connections 1cmnbod1, **WALK_SLOW 2.0**, neue Hilfe
  `kid_motion.add_models` (alle Kindmodelle in die Zeichenliste der Anim-Seite). Datei data/rpg/nh_<code>wlk.xfbin,
  Anim `<code>nhwlk0_m/_f` (78/72 Bilder je Zyklus). Leichter Stick (< 0,6) oder Shift = gehen.
  Tempo = Fußweg am Boden (Median der Standbilder, Schwelle 2,5 cm – mit 6 cm zählten Aufsetzbilder mit: 0,56 statt
  1,2 cm/Bild): 0,96 (1tyo) … 1,39 (1tmr) cm/Bild.
- **Rennen:** FL_RUN_GAIN 1.08 → **1.404** (+30 %), RUN_SLOW 2.0 → **2.5** (Animation −20 %). Füße rutschen dadurch
  sichtbar mehr (Tempo ≈ 2,2× Fußweg) – so gewünscht, ggf. nach Test nachjustieren.
- **Sprint (Punkt 4):** R2 (Trigger > 30) bzw. Strg. Animation = kindeigenes Duell-Rennen `<code>run1` aus
  data/spc/<code>bod1c.xfbin, Tempo = max(Fußweg Duell-Rennen, 1,3 × Lauftempo) (1nrt 23,5 cm/Bild). Chakra nach
  echter Zeit (QPC, dt ≤ 0,1 s): voll → leer in 8 s Sprint, leer → **gesperrt**, laden 4 s bis voll, dann frei.
  Zieht nur bei echtem Sprint (nicht an der Wand). Log alle 600 Bilder mit Bildern/s und Chakra.
- **Lebensanzeige (Punkt 4):** natives gauge_p.gfx unverändert (`data/ui/flash/FLASH_PLAT/gauge_p/gauge_p.swf`, über den
  Minimap-Lader vorgeladen). Ablauf wie EXE 0x7389e0: all_nut.Initialize(false) → 5 Function-Variablen auf
  all_nut.all_gauge_1p (eigener Handler wie 0x738130) → all_gauge_1p/all_life/all_ckr.Initialize →
  SetEnableKawarimiGauge/TeamGauge/AwakeGauge(false) → SetLifeRateNonDelay(1) → je Änderung SetChakraRateNonDelay.
  Porträt: 0x598420(tbl, figur, kostüm) (Eintrag +8, EXE-Typ 0 = Gesicht), Name 0x598660 (+0x18),
  tbl = [[0x21d7490]+0x20]; Kostüm ohne Bild → Grundfigur. Erwachen leer, Ausweich-Taste „btn_l2“, kein Leader.
  Menü auf: all_nut gotoAndPlay("out"), nach 30 Bildern SetVisible(false); zu: SetVisible(true) + gotoAndPlay("in").
- **Minimap (Punkt 2):** Menü auf → map_sm `RequestClose`, zu → `RequestOpen` (eigene Animationen beim Kartenwechsel).
- Tests: test_ablauf (Minimap zu/auf, gehen 30 Bilder = 30×FL_WALK, Sprint mit R2 + leichtem Stick = Duell-Rennen
  30×Sprinttempo, leer → normales Rennen; Laufstrecke 308 Bilder = alte Strecke), test_items (Kostüm speichern/laden,
  Szene je Kostüm, Lebensanzeige-Aufrufe + Rückrufe, Menü out/in, Chakra 8 s/4 s). Alle OK.
- Backups: dll/ninjaheroes_v45.c.bak. Build: build_log_v46.txt, Installation: install_log_v46.txt.
- **Im Spiel zu prüfen:** Kostüm-Modell + Animationen (Neuzuordnung auf Kostüm-Modell), Geh-Takt (WALK_SLOW),
  Log „Lebensanzeige: bereit … Gesicht '…', Name '…'“ und ob Porträt/Name erscheinen, out/in-Animation im Menü,
  Duell-Rennen läuft in Schleife, Bildrate („Bilder/s“).
- Installation v46 (Spiel war zu): install_log_v46.txt „fertig: normal“. DLL md5 85fc1d15…, common.cpk 66f511f7… –
  beide im Spielordner gleich Build.

## v47 – Absturz beim Gehen behoben, nur noch EINE Lebensanzeige (2026-12-06)
Test v46: „1: Es ist gecrasht. 2: Es wurden 2 Lebensanzeigen angezeigt … ganz wichtig, dass nur 1 angezeigt wird und
im Hauptmenü die Anzeige ausgeblendet wird.“
- **Absturz:** Windows-Ereignis APPCRASH c0000005 bei NSUNSC.exe+0x12aef20, ~5 s nach „Lebensanzeige: bereit“.
  Funktion 0x12ae730 (nuccAnm.cpp, Anim an Figur binden), Modell-Schleife: Modell-Objekt [+0x38] ungültig.
  Ursache: `kid_motion.add_models` (v46, Geh-Animation) hängte die 7 Kind-Modelle nur HINTEN an die Map-Liste der
  Seite (hinter nuccChunkPage/nuccChunkIndex) und trug keine **Extra-Verweise** ein. Das Spiel löst Anim-Index i über
  Extra-Eintrag i auf (Extra i = Map-Eintrag i+2; Extra-Anzahl = Map-Anzahl − 4; Seite endet immer mit Page, Index)
  → Index 186…192 lag hinter dem Extra-Ende (184) → Absturz beim ersten leichten Stick (Gehen).
  Fix: neue Map-Einträge VOR Page/Index, je ein Extra-Verweis (Name = Modellname), nuccChunkPage Map-/Extra-Anzahl
  und eigener Map-Index im Chunk-Kopf angepasst, Modell-Index = alte Extra-Anzahl + j.
  Neue Prüfung `kid_motion.page_ext_errors` (in `check`, also bei jedem Build für Gehen und Rennen): v46-Build hatte
  genau die 15 Geh-Dateien fehlerhaft, alle 316 anderen Anim-Seiten (Rennen, Bewohner, Storm-4) korrekt.
  (Ausnahme erlaubt: Extra-Anzahl 0 bei Anim ohne Verweise, Storm-4-Kamera sa70h/sa70i_campos_id16.)
- **Zwei Lebensanzeigen:** ABC gauge_p.gfx `all_nut.Initialize(b)`: `if (b == true) all_gauge_2p.visible = false`.
  v46 übergab false → 2P-Anzeige oben rechts blieb. Jetzt `Initialize(true)`; Log „2P-Anzeige sichtbar=0 (soll 0)“
  liest `_root.all_nut.all_gauge_2p.visible` zurück.
- **Hauptmenü (Startmenü mit Kopfzeile „Hauptmenü“) und Item-Liste:** st_step liefert für beide 1 → all_nut
  gotoAndPlay("out") (Bildmarken in 1, in_end 39, loop 40, out 41, end 65), nach 30 Bildern SetVisible(false);
  beim Schließen SetVisible(true) + "in". Beim Verlassen des Hubs hud_free (nh_hub_ui_free).
- Tests: test_items (nachgebaute ABC-Logik: 2P nur bei Initialize(true) aus, Rücklesen 1×), test_ablauf – beide
  ALLE TESTS OK. Backups: dll/ninjaheroes_v46.c.bak, dll/XInput9_1_0_v46.dll.bak, tools/kid_motion_v46.py.bak,
  tests/test_items_v46.c.bak. Build: build_log_v47.txt.
- Installation v47 (Spiel war zu): install_log_v47.txt „fertig: normal“. DLL md5 410b6a5a…, common.cpk 9af8655e… –
  beide im Spielordner gleich Build. Neue Prüfung über das ganze Patch-Archiv: 333 Anim-Seiten ok, 0 fehlerhaft.
- **Im Spiel zu prüfen:** leichter Stick (Gehen) ohne Absturz, Kopf/Augen/Haare beim Gehen sichtbar; nur EINE
  Lebensanzeige oben links (Log „2P-Anzeige sichtbar=0“); im Startmenü („Hauptmenü“) und in der Item-Liste
  ausgeblendet, danach wieder da.

## v48 – Andere Unschärfe, Sprint, Musik in Konoha, halb so viele NPCs ohne lange Hälse (2026-12-07)
Test v47 (2 Bilder): „1: Blureffekt im Hauptmenü ist komisch … 2: Sprint Fortbewegung zu langsam und Sprint-Animation
extrem schnell. 3: Ich möchte in Konoha die BGM. 4: Viel zu viele NPCs und manche haben komisch lange Hälse.
5: Laden betreten → kurz laden → Innenraum (Bild 2). Bau erstmal 1 bis 4, danach 5, später Kaufen im Laden.“
Entscheidungen (Rückfrage): Musik = Storm-4-Abenteuermusik **adv00**; Sprint = **Animation ⅓ Tempo, Fortbewegung +30 %**;
NPCs = **~100 (Hälfte)**.
- **Unschärfe (Hauptmenü):** vorher nur ccSetBlur. Jetzt wie die nativen Aufrufe: erst `ccSetBlurSamplingType(2.0)`
  (Kern 0x5c28e0 → Verwalter 0x610040()+0xf0, +0xcc/+0x84), dann `ccSetBlur(0, 50,50,20, 0.8, 1.0, 0, 20)` (Kern 0x5c2740,
  nur wenn 0x610060() wahr). Beim Schließen ccInitBlur + alten Sampling-Wert (+0xcc) zurück – ccInitBlur setzt ihn nicht.
- **Sprint:** eigene Datei je Figur `data/rpg/nh_<code>spr.xfbin`, Anim `<code>nhspr0` = Duell-`run1` (bod1c) per
  `kid_motion.subset` + neu `rename_anms` (run1 → nhspr0, Rest → <code>nhs…) + `slow_down ×3` (neu: Kurvenformat 0x10,
  3×int16 je Bild; Pad-Bytes je Kurve bleiben erhalten – 1hnt run1 hat Pad e383). 36–54 Bilder je Zyklus.
  Tempo = max(Duell-Rennen, 1,3 × Ninja-Heroes-Rennen) × 1,3 (1nrt 30,6 cm/Bild). Fuß gleitet etwas (gewollt: Anim ⅓,
  Tempo +30 %). Build prüft nur die Sprint-Seite (Extra-Regel + Verweise ⊆ kd ∪ eigene Definitionen).
  Seite 0 der Sprint-Dateien = unveränderte Duell-Seite 0 (1gar/1kib verletzen dort die Extra-Regel schon im Original,
  byte-gleich, wird nie abgespielt) → `ext_check_all`: 264 ok, 2 Meldungen nur diese Seiten.
- **Musik:** Storm 4 patch/12 BGM.acb Cue adv00 → Welle 61 → BGM.awb Id 1 (HCA 2 Kanäle 48 kHz, 75,1 s, Schleife
  9,1–75,1 s) wird als neues Stück **BGM_adv00 = Cue 217** in Connections `data/sound/Bgm/BGM.xfbin` (launch/sound.cpk,
  nuccChunkNub, unverschlüsselt) **eingebettet** (AwbFile in der ACB wie advSE/common) – adx2.cpk (1,2 GB) und
  StreamAwbHash bleiben unverändert. Neue Werkzeuge: `tools/acb_edit.py` (roh erhaltender @UTF-Editor, Rundlauf an
  BGM/advSE/common/BGM_DLC exakt; Kopf-Datenblöcke auf (Ende+32)&~31, AFS2 v2/4/2/32) und `tools/bgm_hub.py`
  (Kette wie BGM_stage69: Cue/Seq 217, Track/Synth/Welle 225, Ext 146; Spalten MemoryAwbId/Streaming/StreamAwbPortNo
  je Zeile; Name sortiert eingefügt). install.py: `SOUND_TARGETS` (sound.cpk, unverschlüsselt), restore inkl. sound.cpk.
  DLL: beim 1. Hub-Bild wie Ereignis 0x13 hinter ccAdvPlayStageBgm: Verwalter [0x21c8ca0], anderes Stück → Stopp
  0x936690(m,0), dann 0x933e00(m, 217, Platz 0, -1.0, Liste 0). Beim Verlassen/hud_free nur Stopp (Hauptmenü wählt
  seine Musik selbst, auch DLC-Liste). Log „Musik: BGM_adv00 (Cue 217) gestartet - vorher Cue …“.
- **NPCs:** `KEEP_EVERY = 2` in mob_crowd (jede 2. Stelle je Gebiet, „v48 ausgeduennt x66“) und mob_walk (Läufer nach
  Zufallsauswahl `[::2]`, die übrigen bleiben gleich) → **100 Menschen, davon 30 laufend**, 5,5 MB.
  **Lange Hälse:** Storm-4-Anim trägt Storm-4-Knochenlängen. Jetzt Wirbel/Hals/Kopf/Schlüsselbein/Arme/Hände/Finger =
  Ruhelage des Zielmodells + (Anim(f) − Anim(0)); Becken/Beine bleiben Storm 4 (Füße am Boden). Prüfung
  (neck_verify): alle 100 NPC-Anims, diese Knochen an Bild 0 = Modell 0,00 cm (vorher bis 6–7,5 cm daneben).
- Tests: test_items (Sprint 30–60 Bilder, Namen nhspr0/spr.xfbin) und test_ablauf (Unschärfe-Sampling 2.0 → zurück 1.0;
  Sprint ≥ 1,69 × Rennen; Musik 1× Stopp+Start Cue 217 beim Einblenden, kein Neustart, Stopp beim Verlassen) – beide
  ALLE TESTS OK. Backups: dll/ninjaheroes_v47.c.bak, dll/XInput9_1_0_v47.dll.bak, tools/kid_motion_v47.py.bak,
  build_hub_v47.py.bak, install_v47.py.bak, tests/test_ablauf_v47.c.bak, tests/test_items_v47.c.bak, mob_crowd/mob_walk-Backups.
  Build: build_log_v48.txt (exit 0).
- Installation v48 (Spiel war zu): install_log_v48.txt „fertig: normal“; sound.cpk.orig (305 MB) beim ersten Mal angelegt.
  DLL md5 e7857155…, common.cpk 444b0ead…, BGM.xfbin 78435fc0… – im Spielordner gleich Build (BGM aus sound.cpk zurückgelesen).
- **Im Spiel zu prüfen:** Unschärfe im Hauptmenü; Sprint-Gefühl; Musik adv00 in Konoha (Speicher-Welle in BGM.acb
  noch nie im Spiel gehört!) und ob die Hauptmenü-Musik nach dem Verlassen wieder kommt; NPC-Menge und Hälse.

## Wunsch „Ninja Battles“ (2026-12-07) – Entscheidungen (Schritt 1 gebaut als v54)
Nutzer (Bild aus Revolution „Netzwerkdoppelgänger-Status“): In Storm 4 springen manchmal NPCs herbei, die kämpfen wollen
→ neues System **„Ninja Battles“**: Gegner springen in die Welt und wieder weg, wenn sie lange nicht angesprochen werden.
Ansprechen → Status wie im Revolution-Bild (genau gleich). Kampf gegen sie → leveln. **200 ausgedachte Spielernamen**
mit immer verschiedenen Figuren und Effekten (z. B. Tempo-Boost, Abwehr-Boost). Jeder Sieg gibt Items (Ninja-Werkzeuge,
Salben zum Heilen) und Ryo. Abenteuer-Ryo getrennt von der Ryo-Zahl im normalen Spiel. Später: Ryo online hochladen.
- Entscheidungen (Rückfrage): **Reihenfolge: nach Laden-Innenraum (5) UND Kaufen im Laden**; Leveln = **Spieler-Stufe +
  Werte** (eigene Stufe, Werte wie Angriff/Abwehr/Chakra wirken in Ninja Battles); Kampfort = **Connections-Stage Konoha**,
  danach zurück an dieselbe Stelle im Hub; Effekte = **gelten für den Gegner** (mehr/stärker = schwerer, bessere Beute).
- Quellen gefunden: Storm 4 `launch/dataRegion.cpk` `data/rpg/param/WIN64/advSuddenEventParam.bin.xfbin` (SDN_ID_000…,
  Stage sa70 = Konoha / STAGE_SI00A / STAGE_SD03A …, Figur r2roc/r2kib/…, SDN_PAY_<FIG>_00) und
  `advSuddenEventRewardParam` (SDN_REWARD_BTL / _HARD / _VERY_HARD, LUNCH_…, TREASURE_…), patch/12 `advPastEnemy`
  (PAST_ENEMY_BATTLE_xx → c_bat_6xx) und `data/rpg/WIN64/battleParam.xfbin`. Revolution (CPK-Tabellen XOR 0x655f/0x4115,
  Lister: Naruto Storm Impact/tools/cpk_list.py): `data/ui/clone/clone_menu_r00.xfbin`, `clone_cmn_r00`,
  `clone_status_icon_r00`, `ger/clone_menu_text_r00`, `data/network/kagebunshinLvRec/WinPerRec/Dmy.bin.xfbin`,
  `data/ui/name/*/ger/name_kagebunsin_*` (Revolution-UI = altes xfbin-Format, für Connections als gfx nachbauen).
- Offen (später fragen): wie lange bis ein Gegner wegspringt, wie viele gleichzeitig, Ryo-/Item-Mengen, Startwerte.
- **Entschieden 2026-12-07 (nach v53, Nutzer „Erst Ninja Battles“):** Herausforderer bleibt **~1 Minute** stehen, dann
  springt er weg; **bis zu 3 gleichzeitig** in Konoha; Belohnung **knapp** (leicht ~200 Ryo + selten ein Item, schwer
  ~1.000 Ryo + 1 Item); Spieler-Stufe **1 bis 100**. Storm-4-Vorbild advSuddenEventRewardParam (11 Einträge à 64 Byte,
  je 4× {Art, Menge, Chance %} + 1× fest): BTL/BTL_HARD/BTL_VERY_HARD, LUNCH_* (Art 7 = 3000/5000/8000), TREASURE_*.
- **Entschieden für Schritt 1 (2026-12-07):** Du kämpfst mit **deiner Hub-Figur** (gewähltes Kind, keine Auswahl);
  Herausforderer können **alle Connections-Figuren** sein (Stehen im Hub je Figur prüfen); Ansprechen → **natives
  Ja/Nein „Kämpfen?“**, dann Kampf (Status-Bildschirm erst Schritt 3); **Niederlage: zurück an dieselbe Stelle, keine
  Belohnung, Gegner springt weg**. Reihenfolge: 1 Herausforderer+Kampf+Rückkehr → 2 Erscheinen/Wegspringen →
  3 Revolution-Status → 4 Namen/Figuren/Effekte/Beute/Stufen.

## v49 – Bandai-Warenhaus betreten (Punkt 5, 2026-12-07)
Wunsch (Bild 1/2): Vor dem Spieler ist ein Item-Laden; hineingehen → das Spiel lädt kurz → man ist im Laden (Storm-4-
Innenraum). Entscheidungen: **nur das Bandai-Warenhaus** (Storm 4 sa70g, Ortsname map_telop_029), **ohne Ortsnamen-Banner**.
Kaufen kommt danach, dann Ninja Battles.
- **Quelle:** Storm 4 `sim/stage2.cpk` `data/stage/sa70g.xfbin` (Innenraum, Texturen aus sa70z, das schon im Patch ist –
  alle 31 externen Texturen in sa70z geprüft). Connections hat den Eintrag STAGE_SA70G (sa70g + sa70z, Objekte sa70g,
  sa70g_hit), aber mit Nachbar-Liste Gebiet 04 → eigener Sammel-Eintrag **STAGE_SA70G_AREA90** (wie Konoha, Nachbarn leer).
- **Türen (Storm-4-Punkte):** Konoha `sa70a_dmy_area04` + `sa70a_area04_to_sa70g` = Eingang (328, 33033, 425),
  `..._from_sa70g` = Erscheinen draußen (158, 33033, 425), Blick 180. Laden `sa70g_to_sa70a_area04` = Ausgang (0, −725, 0),
  `sa70g_from_sa70a_area04` = Erscheinen (0, −600, Boden 2), Blick 90 (= auch sa70g_charpos_id16_dmy).
  Auslöser: Figur ≤ 45 cm (waagerecht) und ≤ 150 cm Höhe vom „to“-Punkt.
- **Kollision:** `tools/gen_shop_col.py` → `dll/nh_shop_col.h` (ModelHit im älteren Innenraum-Format: u32 Netze, u32 Dreiecke,
  je Netz Anzahl + Flags; Boden 32, Wände 34, Kamera 100). `dll/nh_col.h`: umschaltbare Datensätze `col_use(COL_SET_KONOHA /
  COL_SET_SHOP)`, Konoha-Ergebnisse unverändert. Begehbar nur x −235…186, y −705…−150 (+ Türgang bis −900), der
  **sichtbare Laden ist viel größer** (13 × 8 m, x −656…655, y −724…94, Decke ~303).
- **Kamera im Laden** (Entscheidung von mir, im Spiel prüfen): Storm-4-Bild = Blick schräg von der Türseite. Native
  `sa70g_campos_id16` (530, 50, 200, FOV 45, Blick nach Süden) ist eine Ereignis-Kamera, nicht die Laufkamera.
  Jetzt **Schiene an der Türwand**: Auge y −680, x = ½·Figur-x + 150 (−160…160, weich), Höhe 150 + ¼·Abstand (180…255),
  Blick auf die Figur (+95 cm), FOV 58. Steuerung relativ zur Blickrichtung (Figur zählt mind. 150 cm vor der Schiene →
  „vorwärts“ = in den Laden). Q/E und Mitdrehen aus. Vorschau-Renderer: scratchpad shop_view.py (nsengine.stage).
- **Ablauf DLL:** Tür erreicht → `g_area_next`, Ausblenden 30 Bilder (Musik läuft weiter), nach 32 Bildern 0x14a End →
  0x14a schließt sich selbst → `nh_bms_onenter` (vorher 0x14a): Oberfläche frei (Startmenü, Items, Unschärfe, HUD,
  Minimap), advDemoId weg, **Lade-Symbol (Typ 4)**, Rückgabe 1 → `nh_bms_update` startet die Szene des anderen Gebiets
  (Verzeichnis-Prüfung 0x56e980, sonst Hauptmenü). Szenenname `NH_HUB_DEMO` = nh_shop_<code>[_k] bzw. nh_hub_<code>[_k].
  Neue Szene: `fl_reset` setzt Tür-Startpunkt + Kollisionssatz; solange das Skript einblendet, stellt `fl_place` Figur,
  Blick und Kamera jedes Bild an den Tür-Punkt, sobald die Figur existiert (0x60de90); Lade-Symbol im 1. Bild beendet.
  Im Laden keine Läufer, Minimap = Konoha mit dem Laden-Eingang. `bgm_play`: Cue 217 läuft schon → kein Neustart.
  Back/„Zurück zum Hauptmenü“ im Laden wie bisher (Gebiet wird zurückgesetzt). Speichern merkt sich keinen Ort.
- **build_hub.py:** 23 Laden-Szenen `nh_shop_*` (staParam, advStaStageParam → STAGE_SA70G_AREA90, Skript + `_l`).
  Licht wie native Innenraum-Szene d4_c010_s020_sta_030 (STAGE_SA82H), ccSetZRange(10, 50000), Linsenreflex aus.
  Verkäuferin: `mob_crowd.build_area` (Storm-4-Platzierung shop_sa70g_17, Aussehen ksyn04) → `nh_shp_00` in
  `data/rpg/nh_mob_sa70g.xfbin` + Modell `data/rpg/rshpbod1.xfbin` (Steh-Anim rrshp1nut0, 60 Bilder) bei
  (−400, −428, 2), Drehung −30. `strip_anm_pages`: rshpbod1 ohne seine 5 Storm-4-Anims (verwiesen auf Requisite
  rbok01, fehlt in Connections) → nur noch celshade extern. Patch-Archiv: 82 Dateien, 174 MB.
- **Tests:** test_col 6 (Konoha-Tür erreichbar) + 7 (Laden: Boden, Ladentisch, Ausgang, 100 000 Zufallsschritte ohne
  Wanddurchgang) – ALLE TESTS OK. test_ablauf 9 (Konoha-Tür → Laden-Start (0, −600, 2) Blick 90, Kamera (150, −680, 194,5)
  → (0, −600, 97); keine Läufer; vorwärts = in den Laden; Ausgang → Konoha-Tür (158, 33033, 425) Blick 180; Musik ein
  Mal gestartet, nie gestoppt; Back → Hauptmenü) – ALLE TESTS OK. test_items OK. ext_check_all: 267 ok, 2 bekannte (v48).
  Backups: dll/ninjaheroes_v49pre.c.bak, build_hub_v49pre.py.bak, tests/test_ablauf_v49pre.c.bak (+ alle v48-Backups).
  Build: build_log_v49.txt (exit 0).
- Installation v49 (Spiel war zu): install_log_v49.txt „fertig: normal“. DLL md5 d637213b…, common.cpk 8289cc10… –
  im Spielordner gleich Build.
- **Im Spiel zu prüfen:** Ladezeit/Bild beim Wechsel (nur Lade-Symbol – falls kurz etwas anderes aufblitzt: Vollbild-Laden
  wie beim Hub-Start); Laden-Licht; Kamera-Gefühl; Verkäuferin sichtbar hinter der Theke; Rückkehr an die Konoha-Tür;
  Musik läuft durch.
- **Test v49 (Nutzer):** Wechsel Konoha ↔ Laden klappt mehrfach (Log: Tür, Lade-Symbol, Musik läuft weiter, richtige
  Startpunkte). Einziger Punkt: „beim Betreten des Ladens ist die Kamera an der falschen Position“ → v50.

## v50 – Laden-Kamera wie das Storm-4-Bild (2026-12-07)

- **Ursache:** v49-Kamera war meine Schätzung („Blick schräg von der Türseite“) – Auge an der Türwand (150, −680, 194),
  nur ~1,7 m schräg über der Figur. Das Storm-4-Bild 2 des Nutzers (images/29.webp) zeigt etwas anderes.
- **Ausgemessen:** Bild mit dem sa70g-Modell überlagert (scratchpad shop_match.py: flach schattiertes Modell halb
  durchsichtig über dem Bild; shop_pnp.py: Strahl-Treffer → 3D-Punkte, kleines Levenberg-Marquardt ohne scipy).
  8 Punkte (Vase, Kartenschrank-Ecke, 2 Zylinder oben/unten, Lampe, Grammophon) allein lassen Abstand ↔ FOV offen
  (Lösung landet hinter der Ostwand); mit den 2 kleinen Kisten auf dem Tisch (x 218…278, y −224…−192, oben z 99 – im
  Bild die zwei hellen „Hocker“ vorne) eindeutig: **Auge (490, 14, 187), Gier −140°, Neigung −4,6°, FOV 47,6 waagerecht**,
  Rest 7,9 px. Überlagerung passt inkl. Schriftrollen-Tisch, Pflanze (rechts vorne), Gitter, Masken, grüner Matte.
  Naruto steht im Bild bei (7, −485) (Füße 10,5° unter, 6° links der Bildmitte), Kopf ~166 hoch.
- **Neue Laden-Kamera** (`fl_camera_shop`, build_hub `shop_camera`, gleiche Formel): Auge fest in der Nordost-Ecke
  (490, 14), 185 über dem Boden; Gier = Richtung zur Figur − 6°; Neigung so, dass die Füße immer 10,5° unter der
  Bildmitte liegen; FOV 47,6. An der Bildstelle (7, −485) genau Storm 4 (Blick −140,07°, Neigung −4,42°). Nördlich von
  y −485 rutscht das Auge an der Ostseite mit nach Süden (0,6 × Weg), sonst stünde die große Pflanze (x 108…229,
  y −156…−20, bis 187 hoch) vor der Figur (fest: 105 von 506 Prüfpunkten verdeckt, mit Rutschen 0; scratchpad
  shop_occ.py, Vorschau shop_v50_views.png). Steuerung relativ zur Blickrichtung (vorwärts = vom Bild weg). Start an der
  Tür (0, −600): Kamera (490, 14, 187) → (−61,5, −545,4, 149,2), Blick −134,6°. Skript-Startkamera mit FOV 47,6.
  `g_fl.cam_ex`, `fl_shop_cam_x/h` entfernt.
- **Tests:** test_ablauf 9 neu: Startkamera, 6 Bilder vorwärts (Richtung −134,9° ≈ Blick −134,6°, weg von der Kamera),
  Storm-4-Bildstelle (Kamera → (−42,51, −431,78, 133,36), Blick −140,07°), Nordhälfte (−100, −250) → Auge y −127,
  Ausgang nach 30 Bildern – ALLE TESTS OK. test_col, test_items OK. (Teleport-Falle: (−200, −200) liegt an der Wand
  x −199…−185 neben der Theke – dort steckt die Figur fest.)
  Backups: dll/ninjaheroes_v50pre.c.bak, build_hub_v50pre.py.bak, tests/test_ablauf_v50pre.c.bak. DLL md5 fc0e2c7b….
- Build: build_log_v50.txt (exit 0, alle nh_shop_*-Skripte neu). Installation (Spiel war zu): install_log_v50.txt
  „fertig: normal“; DLL fc0e2c7b…, common.cpk cbd27fc5… – im Spielordner gleich Build.
- **Im Spiel zu prüfen:** Bild beim Betreten = Storm-4-Bild 2 (Figur links vor dem Gitter, Theke + Verkäuferin rechts,
  Pflanze rechts vorne); Steuerung mit der schwenkenden Kamera; Nordhälfte (Kamera rutscht mit).
- **Test v50 (Nutzer):** „Passt, weiter“ – Laden-Kamera ok.

## Kaufen im Bandai-Warenhaus – Entscheidungen (2026-12-07)
- **Storm-4-Daten:** Bandai-Warenhaus = Ladentyp `CCD_SHOP_OTHER_TYPE_BANDAI` (Skript cmn_open_shop, Texte town_shop_0002
  „Kramladen-Mitarbeiter: Willkommen!“ / town_shop_0003 „Danke, und komm bald wieder!“). Ortsbeschreibung 7299: „Dieses
  Geschäft verkauft Spezialwerkzeuge, die im Werkzeugladen nicht zu bekommen sind.“ Ninja-Schätze „können im
  Bandai-Warenhaus gegen ein Item eingetauscht werden“ (exchangeItemInfo). shopItemParam (dataRegion) Ladennummern:
  HAGAKURE 0 / KARAKURI 1 (je 21 Kampf-Items), TEKKOTSU 2, KONOHA 7 (Kraftmahlzeiten), SUNAGIMO 9, GOROGORO 10 –
  BANDAI steht dort nicht. 7 Kampf-Items mit Storm-4-Preis ohne Laden-Eintrag: BATTLE_ITEM81 Chakra-Regeneration 2000,
  84 Tauschen-Stamm 6000, 87 Kettenhemd 4000, 90 Nahrungspillen 1500, 93 Schildkrötenpillen 1000, 144 Bombenkugel 1000,
  150 Abwehrbrecher-Angriff 1000 (Preise aus ItemInfo +0x30/+0x34). Storm-4-Ladentexte shop_001 „Kaufen“ … shop_012.
  S4-Nachrichten: launch/ger/dataRegion.cpk messageInfo, Satz 0x28 Byte (scratchpad s4msg.py).
- **Nutzer-Entscheidungen:** Sortiment **nur Spezialwerkzeuge (Bandai)** zu Storm-4-Preisen, bezahlt mit
  Ninja-Heroes-Ryo; **Verkäuferin mit A ansprechen** → „Willkommen!“ → Laden-Menü, beim Verlassen „Danke, und komm bald
  wieder!“; **Storm-4-Ladenmenü (shop_cmn aus Storm 4), nur Kaufen** (Verkaufen später); gekaufte **Kampf-Items in der
  Item-Liste zeigen** (eigener Reiter „Kampf-Items“, Einsatz im Kampf kommt mit den Ninja Battles).
- Laden-Oberflächen: Storm 4 und Connections haben shop_cmn/shop_list/shop_catalog/shop_vo/shop_preview lose unter
  data/ui/flash/OTHER; shop_cmn unterscheidet sich (S4 71 400 Byte, Connections 131 733), shop_list gleich.
- **Code-Prüfung Storm 4 (NSUNS4.exe, 2026-12-07) – Bandai verkauft dort KEINE Kampf-Items:** ccChangeShopArea →
  0x4de290 (setzt advShopType, Szene „Shop“) → 0x48a524 → 0x1f0860(Typ). Typ < 17 → 0x1ef508 baut die Kaufliste aus
  shopItemParam (Ladennummer); Typ ≥ 17 (BANDAI 17, OBANFURUMAI 20) → Sammel-Laden: Beschreibungstabelle 0x13bd250[Typ]
  = „shop_collection_text_shop_name01_band“, Layout SHOP_05, **3 Menüpunkte: Kaufen (shop_001), Ninja-Schatz-Tausch
  (advsystem_018), Verkaufen (shop_010)**. Kaufliste kommt aus 0x1ef6b0 (Sammel-Datenbank, Seiten zu 50 bei Bandai,
  80 bei Oban-Burumai). Hilfetext 11723: „Das verdiente Geld (Ryo) kannst du benutzen, um Items für die Benutzung auf den
  Ninja-Info-Karten im Bandai-Warenhaus zu erwerben. * Für einige Items sind Ninja-Schatz-Tauschaktionen nötig.“
  11802: Ninja-Schätze (Kampf-/Missionsbelohnung) im Bandai-Warenhaus gegen seltene Sammel-Items tauschen.
  Verkaufsliste (0x1f04d4): eigene Items mit Art ≠ 0 und Wert > 0.
- **exchangeItemInfo** (Satz 0x20: Ziel-Item, Preis-Item, 4 int): Gruppe 1 = 49 Paare „1 Ninja-Schatz (EVENT_ITEM_046…096)
  → 1 Kampf-Item (BATTLE_ITEM79…149)“, in Connections bekannt davon: 82 Mittlere-Chakra-Regeneration, 83 Super-Chakra-
  Regeneration, 84 Tauschen-Stamm, 87 Kettenhemd, 105 Schlafzeichen, 108 Chakra-Siegelzeichen, 117 Kleines Chakra-Band,
  120 Chakra-Elixier, 134 Gift-Zeichen, 137 Chakra-Inhalation-Zeichen, 139 Konzentration-Zeichen, 147 Blitzschlag-Kunai.
  Gruppen 0/2 (je 7 Sätze, BATTLE_ITEM00/01/05/88/04/28/97 mit Zahlen 5/10, 2/20 …) noch unklar. Hilfsskript
  scratchpad ex_names.py.
- Connections kennt die Ninja-Info-Karte (80 Treffer in data/message/WIN64/ger/messageInfo), aber kein
  „Bandai-Warenhaus“. → Sortiment-Entscheidung neu beim Nutzer erfragt (unten).
- **Nutzer-Entscheidung nach der Code-Prüfung:** „Kampf-Items jetzt, Tausch später“ – Kaufen = die 7 Spezialwerkzeuge
  für Ryo (Storm-4-Preise) im Storm-4-Ladenmenü; Ninja-Schatz-Tausch kommt mit den Ninja Battles (Ninja-Schätze als
  Beute); Ninja-Info-Karten-Items entfallen.

## v51 – Kaufen im Bandai-Warenhaus (2026-12-07)

- **Ablauf (wie entschieden):** im Laden die Verkäuferin mit **A** (Controller) bzw. **Enter** ansprechen – nur in
  ≤ 260 cm Abstand zu (−400, −428) und ungefähr zugewandt (±100°), kein Menü offen. Figur dreht sich zu ihr und bleibt
  stehen → Sprechfenster „Kramladen-Mitarbeiter: Willkommen!“ (town_shop_0002) → A (frühestens nach 20 Bildern) →
  Storm-4-Ladenmenü (shop_cm4, nur „Kaufen“, Kopfzeile Titel 6 = Bandai-Warenhaus + Ninja-Heroes-Ryo, Unschärfe,
  Minimap/Lebensanzeige zu) → Kaufliste (shop_lis4, 7 Spezialwerkzeuge, Links/Rechts Anzahl) → OK → natives Ja/Nein
  shop_006 („Item-Kauf bestätigen?“) → Ja: Ryo ab, Items dazu (max. 99), Speicherdatei, Kopfzeilen-Ryo + Liste neu.
  Liste zu → Menü; Menü zu → „Danke, und komm bald wieder!“ (town_shop_0003) → A → wieder frei.
- **Sprechfenster** = Connections-Stand-Demo-Befehle wie in den Hub-Skripten: 0x5c0650(id, "", "auto", 0, 0, 9),
  0x5c0360(id, 0), Schließen 0x5c0010, warten bis 0x5d96b0([0x610040()+0xb8]) „zu“ (max. 90 Bilder), Löschen 0x5c0050.
  Keine Skript-Warteart (würde den Stand-Demo-Verwalter umstellen) – A erkennt die DLL selbst. Anfangsbytes geprüft,
  sonst ohne Sprechfenster direkt ins Menü. Name: Nachrichten-Eintrag wie Connections (+8 Sprecher-Schlüssel
  „nh_speaker_kramladen“ → Text „Kramladen-Mitarbeiter“, Zahlen 0/−1/65535). Texte-Bereich NH_MSG_SHOP gilt das ganze
  Gespräch (auch MSG_PrevPage „Vorige“ für die Tastenhilfe der Liste).
- **Ladenmenü/Liste:** Function-Variablen auf _root.all_nut (Menü Index 0–16, Liste 100–120), Aufrufe wie Storm 4
  (EnablePad/SetUpKeyHelp/ResetUpScrollHelp nach SetOpened, DisablePad bei SetDesided). Liste Typ 17 (BANDAI,
  Mehrfach-Kauf), GetFileName leer (keine Symbol-Lader → Symbolrahmen cmn_item ohne Bild), Felder wie NSUNS4 0x201d4e
  (Zahlen als Ganzzahl). Wird ein Film nicht fertig (300 Bilder): Liste → zurück ins Menü, Menü → Abschied.
- Aufräumen (sh_free) bei Gebietswechsel, Hub-Ende und nh_hub_ui_free. Während des Gesprächs kein Startmenü, kein
  Verlassen (Back), keine Tür.
- **Tests:** neu tests/test_shop.c (Texte, Ansprechen nur nah/zugewandt/neues A, Sprechfenster, 17/21 Funktionen,
  Rückrufe, Kaufliste-Felder, Nein/Ja/zu teuer, Speicherdatei, Aufräumen, ohne Sprechfenster, fehlende Datei);
  test_ablauf 9 erweitert (A + Stick im selben Bild → Figur steht, Unschärfe nur im Menü, Minimap zu/auf, danach frei).
  test_ablauf, test_col, test_items, test_shop: ALLE TESTS OK. Build: build_log_v51.txt (leer, exit 0),
  DLL md5 1a958576…. Backups: dll/ninjaheroes_v51pre.c.bak, tests/test_ablauf_v51pre.c.bak, install_v51pre.py.bak,
  XInput9_1_0_v50.dll.bak.
- Laden-Oberflächen: build_shop_gfx.py → build/ui/flash/OTHER/shop_cmn/shop_cm4.gfx + shop_list/shop_lis4.gfx (nur
  Importpfade, ABC Byte für Byte gleich → keine avm2-Stapelprüfung nötig); install.py kopiert/entfernt sie (SHOP_GFX).
- **Im Spiel zu prüfen:** erscheint das Sprechfenster (Typ 9) im Hub und mit Name? (Log: „Sprechfenster … +0x178“);
  liegt das Ja/Nein-Fenster über der Kaufliste; Kopfzeile „Bandai-Warenhaus“; Item-Symbole (leerer Rahmen erwartet);
  Ryo/Items nach dem Kauf; Tastenhilfe/Scroll-Hilfe.
- **Offen (fragen):** gekaufte Kampf-Items sieht man noch nirgends – Entscheidung war „eigener Reiter Kampf-Items in der
  Item-Liste“; Storm 4 zeigt Kampf-Items aber unter „Ninja-Werkzeuge bearbeiten“ (Startmenü-Punkt 1).
- Installation v51 (Spiel war zu): install_log_v51.txt „fertig: normal“ (exit 0). DLL 1a958576…, shop_cm4.gfx 4776747e…,
  shop_lis4.gfx 03692445… – im Spielordner gleich Build.
- **Entschieden (2026-12-07):** gekaufte Kampf-Items erscheinen wie in Storm 4 unter „Ninja-Werkzeuge bearbeiten“ → v52.

## v52 – Ninja-Werkzeuge bearbeiten (Startmenü-Punkt 1, 2026-12-07)

- **Nutzerentscheidungen:** „Ninja-Werkzeuge (S4)“ statt Reiter in der Item-Liste; Überschrift über der Anzahl-Spalte
  **leer** wie das deutsche Storm 4 (battle_045 ist in S4 und Connections leer); Symbol-Lader im Hub **direkt danach**.
- **Storm-4-Vorbild (NSUNS4.exe):** Steuerung Init 0x633d78 – Film (1, 4), Datenobjekt 0xc8, Kopfzeile 0x653334 =
  Initialize(0) (kleine Kopfzeile), 0x652c14 Text-Titel 28 (item_list_003), SetPattern nur bei 0x520da4()==1, In.
  Rückruf 0x632c3c, Reihenfolge = Index: 0 GetWindowStringItem (MSG_NinjaTool „Ninja-Werkzeuge“), 1 GetWindowStringPossNum
  (battle_045, leer), 2 GetItemNum, 3 GetPaletteItemData 0x6334bb, 4 UpdataPaletteItemData 0x63316a (liest je Platz
  itemId/itemName/itemNum/itemIconFileName, paletteNo der Liste neu, speichert sofort 0x6341c0), 5 GetItemData 0x632d08
  (min(7, Anzahl) Einträge ab start), 6 SetClosed (Kopfzeile Out). Felder: itemId Text (Item-ID), itemName Text, itemNum
  Ganzzahl, itemIconFileName Text (leer = null), itemDescription Text, paletteNo Ganzzahl. Flash: Plätze 0 oben, 1 unten,
  2 links, 3 rechts; paletteNo 255 = keiner (Flash-Vorbelegung); das Flash tauscht selbst (SetUpPalette), OK schreibt
  über UpdataPaletteItemData zurück, Abbrechen stellt aus m_PaletteInfoBak wieder her. Liste 0x633b18: nur besessene
  Kampf-Items (Art 0). Symbole: Kampf-Items = Nachrichtenschlüssel (c_bat_148 …) → ../duel_item/<name>.xfbin (liegen in
  Connections data3/platform1).
- **Oberfläche:** start_ning.gfx ist in S4 und Connections identisch, Connections lädt es nie. Importe auf die
  Storm-4-Bibliotheken umgelenkt, weil Bibliotheksklassen vor den eigenen Kopien gehen (v38): Connections' shop_cmn ist
  umgebaut, Connections' duel_item.nut_palet hat keine all_duel_item_1..4/SetItemNum und nut_duel_item fehlt.
  build_ning_gfx.py → build/ui/flash/OTHER/start_ning/start_nin4.gfx (Importe shop_cmn.swf → shop_cm4.swf, duel_item.swf
  → duel_ite4.swf, 2 Byte, md5 2539b001…) + duel_item/duel_ite4.gfx (= S4-duel_item, md5 5e63e248…; Textur
  duel_item_I1.xfbin liegt in Connections). ABC Byte für Byte gleich → keine avm2-Stapelprüfung nötig. Alle Importe
  geprüft (PLAT → WIN64 wie Connections' eigenes duel_item).
- **Kopfzeile Connections:** 0x75f9a0 = nur Bild-Titel; Text-Titel = **0x75fa80** (Tabelle [rbp+i*8−0x10] → 0x109b200 →
  Haken 0x10b7460 → Flash SetHeader(String), schreibt nur in die kleine Kopfzeile). Connections hat einen Eintrag mehr
  (10 Network_text_0750) → item_list_003 = **29**. Text „Ninja-Werkzeuge bearbeiten“ hat Connections selbst (kein
  eigener Text nötig). Neu in FX_FUNCS (Anfangsbytes 48 89 5c 24 18 55).
- **DLL:** NG_PATH (start_nin4.swf) wird mit dem Minimap-Lader vorgeladen; Startmenü Punkt 1 → ng_open (Kopfzeile
  Init(0) + Text-Titel 29 + In, ohne Ryo wie S4) → erst wenn _root.all_nut.all_ning steht (≥ 2 Bilder) 7 Funktionen +
  Initialize(false) → SetClosed(true) → zu, zurück ins Startmenü (Kopfzeile wieder „Hauptmenü“ + Ryo). Palette g_pal[4]
  in der Speicherdatei `palette.<Platz>=<Item-ID>`; beim Laden und Zurückschreiben nur besessene Kampf-Items, jedes
  höchstens einmal; gespeichert nur bei Änderung. Neues Spiel leert die Palette. ng_free bei Gebietswechsel und
  nh_hub_ui_free. gv_int/obj_set_int nach oben verschoben, obj_set_null neu.
- **Tests:** neu tests/test_ning.c (Speicherdatei/Prüfung, Startmenü-Punkt 1, Kopfzeile Init0;Txt29;In;, Warten auf
  all_ning, 7 Funktionen, Texte, Palette/Liste mit Feldtypen, Scrollen, Zurückschreiben mit verwalteter Zeichenkette,
  ungültigen/doppelten Plätzen, Speichern nur bei Änderung, SetClosed → Startmenü, Datei fehlt, Film kommt nie,
  Neues Spiel). test_col, test_ablauf, test_items, test_shop, test_ning: ALLE TESTS OK. Build: build_log_v52.txt (leer,
  exit 0), DLL md5 80a116fe…. Backups: dll/ninjaheroes_v52pre.c.bak, tests/test_ablauf_v52pre.c.bak,
  tests/test_items_v52pre.c.bak, install_v52pre.py.bak, dll/XInput9_1_0_v51.dll.bak.
- **Im Spiel zu prüfen:** öffnet Punkt 1 den Bildschirm (Log „Werkzeuge: 7/7 Funktionen gesetzt“), Kopfzeile „Ninja-
  Werkzeuge bearbeiten“, Liste mit den gekauften Kampf-Items, Palette belegen/tauschen, nach Schließen wieder öffnen
  (Palette bleibt), Symbole leer (Symbol-Lader fehlt noch – nächster Schritt).
- Installation v52 (Spiel war zu): install_log_v52.txt „fertig: normal“ (exit 0). DLL 80a116fe…, start_nin4.gfx 2539b001…,
  duel_ite4.gfx 5e63e248… – im Spielordner gleich Build; Connections' duel_item.gfx (f0946cf5…) und start_ning.gfx unberührt.

## v53 – Symbol-Lader im Hub (Nutzerwunsch „Direkt danach“, 2026-12-07)
- **Ursache, warum im Hub nie Symbole kamen:** Flash-ExtendLoader (Item-Liste, Ninja-Werkzeuge, Kaufliste) ruft
  ScriptLoadXfbin 0x780720 / ScriptUnloadXfbin 0x780950 / ScriptIsLoadedXfbin 0x780500. Laden/Entladen selbst läuft über
  den globalen Ressourcenverwalter [[0x21be8c0]+8]: 0x10b2d30(verw, pfad, 2, 1) Laden mit Zähler (+0x80),
  0x10b3100(verw, pfad, kennung) Entladen, 0x10b2a20 geladen? (**nicht in der Liste = „geladen“**, sonst 0x10d4b00).
  Nur die Buchführung danach (0x7998f0 / 0x79c1b0: Film → Pfadliste in [0x21d7608]+0x2f8) braucht den
  Hauptmenü-Verwalter – v40–v52 haben deshalb die ganzen Handler übersprungen → nie geladen.
- **DLL v53 (patch_xfbin_hub):** drei Stellen, alle ohne Sprungbrett (`nop… mov rax,fn; call rax`, Rücksprung wie
  Original): 0x780868 (16 Byte, Laden → nh_xf_load), 0x78088b (12 Byte, Buchführung → nh_xf_reg), 0x780af7 (12 Byte →
  nh_xf_unreg). Mit Verwalter (Hauptmenü) läuft jeweils das Original. Ohne (Hub): eigene Liste g_xf (Pfad + Anzahl,
  64 Plätze), 0x38-Byte-Pfadobjekt wie das Original-Ende aufräumen (Text ≥ 16 Zeichen: 0x1273770/0x1273960/0x12732b0/
  0x1273900; dann Länge 0, Platz 0xf, vtable 0x1761388). Hub-Ende (nh_hub_ui_free, nach den Filmen): Reste mit
  0x10b3100 entladen, Kennung wie ScriptUnloadXfbin (1 nur, wenn Szene 0x175/0x73/0x1af nicht läuft – 0x109e300 mit
  Szenen-Verwalter [0x2335cd8]; ohne Verwalter 0).
- **Platzhalter:** Storm-4-start_ning lädt für leere Zeilen `"../duel_item/" + null + ".xfbin"` (auch in S4 so). Im Hub
  fordert nh_xf_load null/undefined/leere Namen nicht an → ScriptIsLoadedXfbin meldet „geladen“, Flash-Loader läuft ins
  Leere – genau der Weg, den v43–v52 für alle Symbole ohne Absturz hatten. Im Hauptmenü unverändert (nativ).
- **Vorschalthaken 0x780720/0x780950** bleiben, überspringen jetzt nur ohne Ressourcen- bzw. Szenen-Verwalter
  (reine Absicherung; 0x109e300 liest [rcx+0x50] ohne Nullprüfung). Passt eine der drei Stellen nicht zur EXE:
  Rückfall wie v40–v52 (nh_xfbin_owner_guard, Symbole bleiben aus).
- **Kaufliste:** S4-Format geprüft (S4 0x7338d2 „duel_item/<string />.xfbin“): GetFileName(Feld) füllt per SetElement
  (vt[13] +0x68, wie nativ 0x797aee) „duel_item/c_bat_*.xfbin“ je Laden-Item, itemIconLabel = dieselbe Zeichenkette,
  itemIcon 1. Die Liste lädt „../“+Name und zeigt sich (Animation „in“ + SetOpened) **erst, wenn alle Symbole geladen
  sind** → Absicherung: nach 600 Bildern (~10 s) ohne SetOpened Liste zu, zurück ins Menü, ab dann ohne Symbole
  (g_sh_noicons, Log „Kaufliste … nicht sichtbar“).
- **Dateien geprüft (Connections data3.cpk):** alle 29 Kampf-Item-Symbole `data/ui/flash/OTHER/duel_item/c_bat_*.xfbin`
  und die 20 Material-Symbole `icon_item2/mtr_*_*.xfbin` vorhanden. Ninja-Werkzeuge (itemIconFileName = c_bat_*) und
  Item-Liste (itemIconName = icon_item2/…) brauchen keine Änderung.
- **Tests:** neu tests/test_xfbin.c (Stellen-Bytes, gepatchte Bytes wirklich ausgeführt, Laden/Platzhalter, Buchführung
  kurz/lang, Entladen inkl. doppelt, Hauptmenü-Weg, Hub-Ende mit Kennung 1/0, ohne Verwalter, Liste voll, Haken,
  Log-Grenze); test_shop erweitert (GetFileName 7 Dateien, itemIconLabel/itemIcon, 9b Zeitlimit → ohne Symbole).
  test_col, test_ablauf, test_items, test_shop, test_ning, test_xfbin: ALLE TESTS OK. Build build_log_v53.txt (leer,
  exit 0), DLL md5 9310e641…. Backups: dll/ninjaheroes_v53pre.c.bak, dll/XInput9_1_0_v52.dll.bak,
  tests/test_{shop,ning,ablauf}_v53pre.c.bak, install_v53pre.py.bak.
- Installation v53 (Spiel war zu): install_log_v53.txt „fertig: normal“ (exit 0), DLL im Spielordner = Build (9310e641…).
- **Im Spiel zu prüfen:** Kaufliste mit Symbolen (Log „Laden: GetFileName - 7 Symbol-Dateien“, „Symbole: lade …“),
  Ninja-Werkzeuge mit Symbolen in Liste und Palette, Item-Liste Ninja-Schätze mit Bildern, Hub verlassen (Log
  „Symbole: Hub-Ende – … entladen“), danach Hauptmenü normal. Falls die Kaufliste ~10 s nicht erscheint: Log schicken.

## v54 – Ninja Battles Schritt 1: ein Herausforderer, Kampf, Rückkehr (2026-12-07)
- **Entscheidungen (Rückfrage):** Stage **STAGE_SD62A** (Connections-Konoha, Tag); Test-Herausforderer **Kakashi (2kks,
  Figur 18)**; **ohne Zeitlimit**. Er steht bis zum Kampf fest da (Erscheinen/Wegspringen = Schritt 2).
- **Im Hub:** Kakashi steht in Konoha bei (-250, 1700) (~7 m links vor dem Hub-Start, > 6 m von Bewohnern und
  Laufwegen), Blick zum Start. Die DLL legt ihn an, sobald das Skript die Hub-Figur angelegt hat, über die Kerne der
  Stand-Demo-Lua-Befehle: ccCreateCastByChunk 0x5b98f0 (2kks, data/spc/2kksbod1.xfbin, 2kksbod1), ccMoveDemoCast 0x5b9c90
  (Boden per Kollision), ccMoveDemoCastDirection 0x5b9e10, ccSetCastIsEntryFootEffect 0x5bb4e0 (0),
  ccSetCastMotionWithInterpolation 0x5bc070 (data/rpg/2kksbod1r.xfbin / 2kksnut0, ohne Übergang), ResetDynamics
  0x5b9340; höchstens 3 Versuche (Log). Figur-Suche 0x60de90(0x610040(), name). Der Spieler läuft nicht durch ihn
  (ein Schritt näher als 60 cm wird verworfen). Prologe der 14 genutzten Funktionen werden geprüft (sonst kein Kakashi).
- **Dateien (build_hub.py NB_LOAD):** Das Konoha-Ladeskript lädt zusätzlich data/spc/2kksbod1.xfbin (Connections-Modell)
  und data/rpg/2kksbod1r.xfbin = Revolution-Datei, gekürzt auf 2kksnut0 (Stehen) + 2kksjmp0/1 + 2kkslan0/1 (für Schritt 2),
  geprüft mit kid_motion.check gegen die Modell-Seite; neue Datei im Patch-Archiv 171. Im Laden nicht geladen.
- **Ansprechen:** A (neu gedrückt) im Umkreis 2,2 m, Höhe ±1,5 m, Blick höchstens 100° neben ihm, nicht bei offenem
  Startmenü/Item-Fenster → beide wenden sich einander zu, natives Ja/Nein (ccUiFlashDialog wie v44/v51) mit
  Text-Schlüssel nh_nb_ask (eigener Bereich NH_MSG_BATTLE = 16) = „Herausforderung annehmen?“ (Storm-4-Text), Knöpfe
  nativ. Die Figur steht, solange es offen ist. Nein/Zurück → wieder frei.
- **Ja → Kampf:** Stelle (Ort, Blick, Kamera) merken, Musik aus, ausblenden (30 Bilder), nach 32 Bildern 0x14a → End
  (wie Hub-Verlassen); im End: Ja/Nein, Laden, Startmenü, Kopfzeile, Minimap frei, ccClearStage 0x5c4df0 (v55: End wird im Spiel nicht aktualisiert, siehe v55). 0x14a schließt
  sich selbst → 0x3 Betreten (vorher 0x14a): Items/Werkzeuge/Unschärfe frei, advDemoId weg → 0x3 Update fordert den
  Kampf an wie ccChangeBrtStoryBattleById 0x571420:
  Eigenschaften BattleSelectParam + advBtlSelParam anlegen; battleParam-Vorlage BATTLE_SURVIVAL_17 (Missionen gezählt)
  über 0x572480(name, Missionen) → advBtlSelParam; dann +0 Zeit -1, +0x590 Stage-Kennung STAGE_SD62A (46c73d54),
  +0x594 Typ 3; Plätze über 0x94cde0: Spieler = Hub-Kind + Kostüm, Gegner = 18, Unterstützer 0 (Felder +0x20/+0x28/+0x08
  bleiben aus der Vorlage); Stand-Demo-Instanz frei 0x608c50([[0x21d7490]+0x238]); Szenen-Auftrag 0x15c mit Parameter
  (0x48 Byte, Klasse 0x17742c0, +0x18 = -1, +0x24 = 1 = Abenteuer-Modus: am Ende POP mit Parameter auf 0x3) unter der
  Sperre des Szenen-Verwalters (vt[1]/vt[2]) über 0x109da70 / 0x12725c0 / 0x109ca80 / 0x109d3e0. 0x15d kopiert
  advBtlSelParam → BattleSelectParam; Spieler gesetzt → keine Figurenauswahl (erwartet).
- **Nach dem Kampf:** 0x3 Betreten (vorher 0x15c): Ergebnis protokollieren (Parameter +0x18..+0x2c, Abenteuer +0x20b58),
  Eigenschaften weg (Kostüm der Auswahl bleibt), Auswahl-Hintergrund aus, Lade-Symbol, Hub-Szene neu wie beim
  Gebietswechsel; fl_reset stellt die Figur an die gemerkte Stelle. Kakashi bleibt danach weg (Sieg wie Niederlage) bis
  zum nächsten Hub-Besuch. Kann der Kampf nicht starten (Vorlage fehlt / nicht übernommen / 0x15c schon im Stapel /
  Auftrag nicht angelegt): zurück in den Hub an dieselbe Stelle (Log „Kampf konnte nicht starten“). Endet der Kampf
  ohne 0x3 (Hauptmenü baut sich auf → Zustand aus): aufräumen (nb_abort).
- **Risiken / im Spiel zu prüfen:** (1) startet der Kampf ohne Figurenauswahl und mit Kakashi auf SD62A? (2) welche
  Ergebnis-Felder Sieg/Niederlage anzeigen (Log „Kampf vorbei - Ergebnis-Parameter …“, für Belohnungen später);
  (3) +0x5a4 (Vorlage 4, Bedeutung offen, steht im Log); (4) startet der Hub danach sauber an der Stelle? (5) Ja/Nein im
  Hub (auch v51 noch ungetestet); (6) 0x572480 schreibt den Kampfnamen in den Abenteuer-Zustand – mögliche Einträge im
  Abenteuer-Fortschritt; (7) ist der Auswahl-Hintergrund nach dem Kampf aus?
- **Log-Zeilen:** „Ninja Battle: Herausforderer Kakashi (2kks) steht bei …“, „… angesprochen …“, „Herausforderung
  angenommen …“, „Vorlage BATTLE_SURVIVAL_17 (… Missionen; …) -> Zeit -1, Typ 3, Stage STAGE_SD62A …“, „Kampf angefordert
  (PUSH 0x15c …)“, „Kampf vorbei - Ergebnis-Parameter …“, „Rueckkehr nach dem Kampf bei …“.
- **Tests:** test_ablauf Abschnitt 10: Anlegen nur mit Hub-Figur, nur Konoha, nicht nach dem Kampf, 3 Versuche;
  nicht durchlaufen (bleibt bei 74 cm stehen); kein Gespräch zu weit / abgewandt / A gehalten; Ja/Nein mit Text,
  Nein, Zurück; Ja → Stelle, Musik, Blende, End; ccClearStage ohne Hauptmenü; Kampf-Auftrag mit allen Feldern; kein
  zweiter Auftrag; Rückkehr an die Stelle ohne Kakashi; 3 Fehlerwege; Kampf-Abbruch über das Hauptmenü. Kakashi-Fakes
  liegen vor dem ersten Hub-Bild (ohne sie stürzte der alte Test ab). Alle 6 Testprogramme: ALLE TESTS OK.
- Build: build_hub_log_v54.txt (exit 0, „Herausforderer 2kks: data/rpg/2kksbod1r.xfbin (5 Animationen, 159388 Byte)“,
  Ladeskripte mit beiden Kakashi-Dateien, Patch-Archiv 171 mit 83 Dateien); DLL build_log_v54.txt (leer, exit 0),
  md5 172af515…. Backups: dll/ninjaheroes_v54pre.c.bak, build_hub_v54pre.py.bak, dll/XInput9_1_0_v53.dll.bak,
  tests/test_ablauf_v54pre.c.bak, tests/LIESMICH_v54pre.txt.bak, install_v54pre.py.bak.
- Installation v54 (Spiel war zu): install_log_v54.txt „fertig: normal“ (exit 0), DLL und data/patch/171/common.cpk im
  Spielordner = Build (172af515…).

## v55 – Absturz beim Kampf-Laden behoben (Test v54 „es crasht“, 2026-12-07)
- **Test v54 im Spiel (ninjaheroes.log 13:30–13:31):** Kakashi steht bei (-250, 1700), Ansprechen, Ja/Nein mit Text,
  Nein und Ja laufen; Vorlage BATTLE_SURVIVAL_17 im Spiel: 0 Missionen, Typ 11, Stage 46c73d54, Gegner-Feld +0x28 = -1;
  Demo-Instanz war NULL; Kampf-Auftrag 0x15c geht raus, 0x15d ccSceneCommonBattleSetup wird gepusht (keine
  Figurenauswahl) → Absturz beim Laden.
- **Absturzstelle (CrashDumps, dmp_stack.py):** NSUNSC+0x1273770 `mov rcx,[rcx+8]` mit rcx = 0x10, gerufen aus 0x826ad9
  in 0x826780 (VS-Ladebild duel_terms.swf) ← 0xb02617 (0xb02570) ← 0xb02e5e (CommonBattleLoad-Update).
- **Ursache:** 0x826780 nimmt den ccSurvivalManager [0x21bcea0]; gibt es ihn (und ist +0x88 nicht 4..6, keine Liga
  [0x2193050]+0xa4 = 1, kein Turnier [0x21bd010]+0x70 = 1), hält es den Kampf für Survival und sucht über 0x70c4f0 den
  aktuellen Survival-Namen (Text mgr+0x48/+0x60, Tabelle mgr+0x20..+0x28, Einträge 0x60 Byte) → nicht gefunden → NULL →
  Absturz. Der Verwalter wird in ccStateBattleModeSelect::Initialize 0x8788b0 angelegt (0x70c100, Konstruktor 0x70b240,
  0x1b8 Byte) und erst im Finalize 0x878560 abgebaut (0x70c2f0 ohne NULL-Prüfung, 0x70c2e0, 0x70c290 = Abbau + Global 0).
  Weil unser Hub in 0x3 lebt, gibt es ihn immer; echte Abenteuer-Kämpfe laufen ohne 0x3. Der Nicht-Survival-Weg
  (0x826c43) kommt mit NULL aus (0x70c600 nutzt rcx nicht; 0x70c940 liest nur bei [ui+0x2b0] ≠ 0, das nur im
  Survival-Zweig gesetzt wird).
- **Lösung:** Nach angelegtem Kampf-Auftrag [0x21bcea0] = NULL (Zeiger in g_nb.surv gemerkt), zurückschreiben: nach dem
  Kampf (0x3 Betreten), bei nb_abort und im neuen Vorschalthaken vor dem 0x3-Finalize 0x878560 (Prolog 48 89 5c 24 10).
  Ausgeblendet wird nur, wenn dieser Haken sitzt. Hat das Spiel inzwischen einen neuen angelegt, wird nichts
  überschrieben (Log „schon neu angelegt“).
- **Zweiter Befund aus dem Log:** Das 0x14a-Update läuft im End-Zustand nicht mehr – der End-Zweig von nh_demo_update
  (Oberfläche frei, ccClearStage) war im Spiel toter Code (v54-Text oben stimmt dort nicht). Minimap, Lebensanzeige,
  Startmenü, Kopfzeile, Ja/Nein, Laden blieben in den Kampf hinein liegen. v55 gibt sie in 0x3 Betreten (vorher 0x14a,
  Kampf ausstehend) frei: nb_free_ui, sh_free, st_close, it_free, ng_free, nh_fx_free, hud_free, mm_free. ccClearStage
  läuft jetzt auf keinem Weg (Türen/Hub-Verlassen gehen auch ohne).
- **Log-Zeilen neu:** „Ninja Battle: Survival-Verwalter … fuer den Kampf ausgeblendet“, „… zurueck (Kampf vorbei / 0x3
  wird abgebaut / Abbruch)“, Haken „0x3-Abbau (v55: Survival-Verwalter vorher zurueck)“.
- **Tests:** test_ablauf: End-Schritt ersetzt durch direktes 0x3 Betreten (vorher Minimap da, danach Minimap, Lebensanzeige,
  Startmenü, Ja/Nein weg, kein ccClearStage); Survival-Verwalter: ohne Haken nichts, nach Auftrag NULL, nach dem Kampf
  zurück, Finalize-Haken schreibt zurück, zweiter Aufruf nichts, neu angelegter bleibt; Fehlerwege ohne Ausblenden;
  Abbruch schreibt zurück. Alle 6 Testprogramme: ALLE TESTS OK.
- Build: DLL build_log_v55.txt (leer, exit 0), md5 00b4bd1c…. Backups: dll/ninjaheroes_v55pre.c.bak,
  dll/XInput9_1_0_v54.dll.bak, tests/test_ablauf_v55pre.c.bak, NOTIZEN_v55pre.md.bak. Kein build_hub-Lauf (nur DLL).
- Installation v55 (Spiel war zu): install_log_v55.txt „fertig: normal“ (exit 0), DLL im Spielordner = Build (00b4bd1c…).

## v56 – Herausforderer leuchtet + grünes !-Zeichen (Wunsch nach Test v55)
- **Test v55:** Kampf gegen Kakashi lief, Rückkehr an dieselbe Stelle ok. Ergebnis gewonnen ⇒ Ergebnisfeld +0x28 = 1
  (Log „+18..+2c = 0 0 0 0 1 0“, eine Probe).
- **Wunsch:** Gegner soll leuchten wie Storm-4-Sonderereignis-Bewohner und das Zeichen über sich tragen (Bild: Tenten).
  Entscheidung Farbe „wie Storm-4-Kämpfe“: normale Gegner violett (3efadv_aura_v_eff00), schwere rot (aura_r) – Schwierigkeit
  kommt in Schritt 4, bis dahin alle violett.
- **Storm 4 (RE):** advSuddenEventParam +0x20: 1 Tenten (blau), 3 BTL (violett), 4 HIGH_BTL (rot). Leuchten 0x4fcf54 nach
  mob+0x360: 0 w 0x170, 1 b, 2 p, 3 v, 4 r, 5 g 0x1b5 → je ein Effekt an „l forearm“, „r forearm“, „l thigh“, „r thigh“.
  Daten data/effect/3efadv.xfbin (patch/12/data.cpk; Anm + Partikel 3efadv_aura_X_eff00, Modell 3efadv_aura_base00,
  Texturen 3efadv_aura00/color00 + Verweise in 1efcmn: 1efc_aura_ptc00, 1efc_dmy01, 1efc_part01, 1efc_chakra00).
  Zeichen: data/ui/max/adv/adv_field.xfbin (patch/12/launch.cpk) Anm adv_adv_talkicon_subevent00 (icon_event01 →
  adv_icon07 grünes !, Blase adv_talkicon_base00 grau; Flächen 64 × 64 cm). 3D-Anm in der Welt: Kopf/Modell-Oberkante
  + 30, jedes Bild inverse Kameradrehung → Knoten +0x4c, +0xa4 = 0.
- **Connections:** Balloon-Lua-Funktionen sind Stubs, ccAdvEffectManager [0x2193290] gibt es nur in ccSceneAdventure.
  1efcmn lädt das Hub-Skript ohnehin (gleiche Aura-Verweise wie Storm 4). Keine gleichnamigen Dateien in Connections →
  beide Storm-4-Dateien unverändert ins Patch-Archiv 171 und ins Konoha-Ladeskript (build_hub.py NB_FX_LOAD; nicht im Laden).
- **DLL (nb_fx_step jedes Hub-Bild nach nb_spawn):** Stand-Demo-Anm-Objekte wie die Läufer: Anlegen 0x534b50(Name, Datei,
  Anm, x, y, z) → 0x60baa0; Ort 0x5359c0; Drehung 0x535a70 (Winkel → obj+0x570, Matrix Z·Y·X → Knoten +0x4c, +0xa4 = 0);
  Suche 0x60ddd0. Namen nh_nb_aura0..3 + nh_nb_icon (feste Zeichenketten). Knochen: Figur [cast+0x70], geprüft
  Vtable-Fach +0xc90 == 0x9cd650 (ccPlayer GetBonePos: [+0x208] Modell → 0x5fcfd0(Modell, float[3], Endung) → 0x5fc4a0
  Endungssuche, 1 = gefunden). Knochen > 150 cm vom Fuß / unplausible Höhe → feste Abstände (Arme ±24 cm, 105 hoch; Beine
  ±11, 72; Kopf 170). Zeichen = Kopf + 30.
- **Drehung des Zeichens:** einmal rz 90 setzen und Knoten lesen (Läufer zeigen: rz dreht gegen den Uhrzeigersinn) →
  Fall 1 „Gruppen = Achsenbilder“ oder 2 „transponiert“; dann jedes Bild Winkel (rx 90, rz Kamera − 90) und Matrix direkt:
  lokal X = (sin k, −cos k, 0), Y = (0, 0, 1), Z = (−cos k, −sin k, 0) mit k = Kamera-Blick (g_fl.cam_yaw).
- **Aufräumen:** ccClearStage/Szenenende nimmt die Anm-Objekte mit; nach dem Kampf ist Kakashi weg → keine Effekte.
- **Log-Zeilen neu:** „Ninja Battle: Figur fuer Knochen … - GetBonePos / keine ccPlayer-Figur“, „… angelegt: Leuchten
  3efadv_aura_v_eff00 + adv_adv_talkicon_subevent00 (Bild n), Knochen k/5: Arme (…) (…), Beine …, Zeichen … cm“, „!-Zeichen
  Drehmatrix bei rz 90: … -> Gruppen = Achsenbilder / transponiert / unklar“.
- **Offen (Spieltest):** Partikel aus Storm 4 in Connections sichtbar? Leuchten an den Knochen? Zeichen-Größe und Drehung.
- **Tests:** test_ablauf: Anlegen (5 Objekte, Dateien/Anm), feste Abstände ohne Figur (links = links), Matrix Fall 1 =
  Winkelergebnis, lokal Y oben / Z zur Kamera, mit Figur 5/5 Knochen, ungestellte Knochen → feste Abstände, Kamera
  dreht → Blase folgt, ohne Herausforderer / im Laden nichts. Alle 6 Testprogramme: ALLE TESTS OK (im Ordner tests starten).
- Build: DLL build_log_v56.txt (leer, exit 0), md5 fd01e8be…; build_hub_log_v56.txt (exit 0, Archiv 171 85 Dateien, Konoha-
  Ladeskript 88 Befehle). Backups: dll/ninjaheroes_v56pre.c.bak, dll/XInput9_1_0_v55.dll.bak, tests/test_ablauf_v56pre.c.bak,
  build_hub_v56pre.py.bak, NOTIZEN_v56pre.md.bak. Keine gfx-/ABC-Änderung (kein avm2-Stapeltest nötig).
- Installation v56 (Spiel war zu): install_log_v56.txt „fertig: normal“ (exit 0), DLL im Spielordner = Build (fd01e8be…), Archiv 171 kopiert.

## v57 – !-Blase richtig herum, höher, langsamer (Test v56)
- **Test v56 (Bild):** Leuchten „perfekt“ (Nutzer nennt es blau). Blase: zu tief, steckt im Kopf, bewegt sich viel zu schnell;
  grünes ! nicht zu sehen. Log: „Figur fuer Knochen … Fach +0xc90 0x67625f67 – keine ccPlayer-Figur“ ([cast+0x70] ist
  keine ccPlayer → feste Abstände), Drehmatrix-Prüfung meldete „transponiert“.
- **Ursache Drehung:** Die Prüfung „rz 90 dreht gegen den Uhrzeigersinn“ war falsch begründet (Läufer-Blick = Richtung + 90
  passt auch zu im Uhrzeigersinn mit Blick +Y bei 0). Rz-Baustein 0x11ed810: [0] cos, [1] −sin, [4] sin, [5] cos, Gruppe 3 =
  Verschiebung → Speicher-Gruppen = Achsenbilder. v56 schrieb also R^T: lokal Y zeigte schräg nach unten, Vorderseite
  von der Kamera weg (Bild passt genau). Jetzt Gruppen = Achsenbilder (lokal X = (sin k, −cos k, 0), Y = (0,0,1), Z =
  (−cos k, −sin k, 0)); vorher Winkel rx −90 / rz k − 90 (falls der Knoten doch aus den Winkeln neu gebaut würde, passt v56
  genau zu rx +90). Log Bild 60: „!-Zeichen Drehmatrix gehalten / vom Spiel ersetzt“.
- **Höhe:** Kopf ohne Knochen 170 → 185, + 30 → Fuß der Blase 215 cm (Blase 64 cm hoch, hüpft bis 15 cm tiefer).
  Platz darunter fürs Namensschild (v58).
- **Tempo:** adv_adv_talkicon_subevent00 = 20 Bilder Hüpfer (Länge 2000, Schritt 100, 2 Kurven je 21 Schlüssel
  {Zeit, 3 Werte}, y 0 → −10 → 0) läuft in Connections mit 60 Bildern/s. build_hub.nb_icon_slow: Länge und Schlüsselzeiten
  × 2 (80 Byte geändert), Datei sonst gleich.
- Build: build_log_v57.txt leer, DLL md5 f77a8c80…, build_hub_log_v57.txt (Archiv 171 85 Dateien). Tests 6× ALLE TESTS OK.
  Backups: dll/ninjaheroes_v57pre.c.bak, dll/XInput9_1_0_v56.dll.bak, tests/test_ablauf_v57pre.c.bak, build_hub_v57pre.py.bak.
- Installation v57 (Spiel war zu): install_log_v57.txt „fertig: normal“, DLL im Spielordner = Build.

## Wunsch Namensschild (nach Test v56) – v58 geplant
- Unter der Blase der Spielername wie in Revolution (Bild 2: „AIR_four-BLIZZARD“, dunkler Balken, oben links / unten rechts
  blaue Wolke). Quelle (Nutzer): **Storm Revolution**. Gefunden: dataRegion.cpk data/ui/adv/adv_free_r00.xfbin
  Textur adv_free_clone_id_base00 (28 × 32: Wolken-Kappe + Balkenanfang; rechts = um 180° gedreht), dazu Anm/Modell/
  uiLayout-Binär gleichen Namens (Revolution zeichnete den Text selbst).
- Namen (Nutzer): **200 ausgedachte Gamer-Tags im Stil von Bild 2**. Danach: zufällige Figuren als Herausforderer.
- Weg: eigene kleine Flash-Einblendung (Revolution-Grafik + Connections-Schrift xcmn_font), jedes Bild an die
  Bildschirmstelle über Kakashis Kopf (Projektion aus fl_camera). Kandidaten-Vorlagen mit Namensfeld: freebtl_namebar,
  net_fes_hud.

## v58 – Namensschild (Revolution) + 200 Gamer-Tags (Nutzer „Ja, v58 bauen“, 2026-12-12)
- **Namen:** `tools/gen_player_names.py` (fester Keim 58) → `dll/nh_names_gen.h` (`NH_NAME_N` 200, `nh_names[]`) und
  `NAMEN_NINJA_BATTLES.txt` (Liste zum Durchsehen). Nur ASCII (Buchstaben, Ziffern, `_ - .`), 5–17 Zeichen, eindeutig;
  Muster wie „AIR_four-BLIZZARD“ (z. B. DARK_four-STORM, xX_Genin_Xx, SushiMan77). Keine Figurennamen.
- **Grafik:** `build_namepl_gfx.py` → `build/ui/flash/OTHER/xcmn_subtitle/nh_namepl.gfx` (neue lose Datei; install.py
  `NP_GFX`, restore löscht sie). Vorlage: Connections-xcmn_subtitle.gfx (Klasse nut_subtitle, Namensfeld txt_name =
  xcmn_font, Schriftimport bleibt). Geändert:
  - Revolution-Bild adv_free_clone_id_base00 eingebettet (DefineBitsLossless2 28 × 32 + letzte Spalte 1 × 32 als Balken),
    Formen ×1,5 (Wolke 42 × 48); Sprite 26: cap_l, bar, cap_r (Wolke 180° gedreht), txt_name, txt_msg (unsichtbar), 8 Bilder
    (die Klasse meldet Bildskripte für 1–8 an), Inhalt nur im ersten. Ohne Linie und Unterepisoden-Banner.
  - all_nut (Sprite 27): Original blendet in 12 Bildern ein und stoppt im 1. Bild bei Alpha 0 → neu: 1 Bild, voll sichtbar.
  - ABC: SetName(String) = Größe 30, weiß, Pivot CC, SetText; Set3Line(x, y, halbe Breite) = Lage auf der 1920×1080-Bühne +
    Balkenbreite, Rückgabe txt_name.txt.GetTextFieldWidth() (nur Diagnose). Stapelprüfung: keine neuen Meldungen.
- **DLL:** `np_*` nach nb_fx_step. Lader fordert `NP_PATH` mit an; Film wie die Lebensanzeige. Bereit, sobald Set3Line
  einen Wert liefert (300 Versuche). Name je Herausforderer zufällig (QPC). Jedes Bild: Blasen-Fuß (g_nbfx.icon) mit der
  zuletzt gesetzten Kamera (fl_camera merkt eye/tgt; FOV 58 waagerecht, rechts = Blick × oben) projiziert, Schild 30 px
  darunter. Ausgeblendet (auf −4000 geschoben) bei offenem Menü/Ja-Nein, beim Verlassen, hinter der Kamera, > 30 m.
  Frei mit Lebensanzeige an allen Hub-Ende-/Gebiets-/Kampf-Stellen; weg, wenn Kakashi weg ist.
- Blase höher: NB_FX_ICON_UP 30 → 55 (ohne Knochen 240 cm, mit Kopfknochen Kopf + 55).
- Breite geschätzt (15,5 px je Zeichen + 10); Log zeigt die Flash-Textfeldbreite zum Nachjustieren.
- Log: „Namensschild: Film angelegt … Name Nr. N '…'“, „Namensschild: Bild 1/60 sichtbar bei (x, y) …“.
- Tests: alle 6 OK (test_ablauf: Projektion Mitte/rechts, Menü, Wegschauen, Freigabe, späte Bereitschaft). DLL ohne Warnung,
  md5 cea7bf25…; nh_namepl.gfx md5 e64b50f8…. Sicherungen: *_v58pre.*.bak, XInput9_1_0_v57.dll.bak.
- **Offen (Test):** v57-Punkte (Blase richtig herum? Log „Drehmatrix gehalten/ersetzt“, Tempo) + Schild sichtbar, an der
  richtigen Stelle, Breite passend, Text weiß und mittig.

## v59 – Blase dreht richtig, Namensschild-Bereitschaft (Test v58, 2026-12-12)
- **Test v58:** Blase von vorne viel zu hoch, von hinten kopfüber und zu tief, von der Seite nur ein Strich; kein Name
  (Log: „Set3Line antwortet nicht – Schild aus“). Log „Drehmatrix gehalten“ war wertlos (bei Kamera 90 sind Winkel-
  und v57-Matrix gleich).
- **Ursache Blase:** Das Spiel stellt die Anm mit den Winkeln dar (0x535a70: +0x570 speichern, M = Rz·Ry·Rx,
  Zeilenvektoren, jede Drehung im Uhrzeigersinn; 0x12818f0 Rz, 0x12818a0 Ry → 0x11ed680, 0x1281850 Rx, Mult. 0x127e960).
  Die nach +0x4c geschriebene Matrix wirkt nicht. rz kommt zuerst = Drehung in der Blasenebene (Uhrzeiger um den Fuß) →
  genau das Bild aus dem Test. **Fix:** nur Winkel (rx −90, ry 90 − Kamerablick, rz 0); Matrix-Schreiben entfernt.
  Test-Nachbau der Spieldrehung prüft Normale = zur Kamera, oben = oben, keine Spiegelung für 8 Kamerawinkel.
- Höhe: NB_FX_ICON_UP 55 → 25 (ohne Knochen Fuß 210 cm), NP_GAP 28 px.
- **Namensschild:** Bereitschaft jetzt wie Lebensanzeige (Film-Knoten + Objekt `_root.all_nut.subtitle` über 0xea5d40),
  dann SetName; Set3Line gibt true zurück (v58: GetTextFieldWidth – vermutlich Ausnahme vor SetText → nie „bereit“).
  Log: „Namensschild: bereit nach N Bildern …“, „Bild 1/60 sichtbar bei (x, y) … Set3Line ok/OHNE ANTWORT“.
- Tests alle 6 OK; DLL md5 3ce3199a…, nh_namepl.gfx 22e6ab3f…; Sicherungen *_v59pre.*.bak, XInput9_1_0_v58.dll.bak.

## Wunsch Kampfvorgaben-Bildschirm (Test v58)
- Vor dem Kampf zeigt Connections „Kampfvorgaben“ (duel_terms.gfx): Titelzeile „w“, VS-Streifen ohne Figuren, Rang „D“,
  leere Bedingungen/Bonus (Vorlage BATTLE_SURVIVAL_17 ohne Missionen).
- Nutzer will: Titel immer „Besiege (Spielername)“; Bonusvoraussetzungen z. B. „1 (Gegner-Figur) Karte von 40“ (Grund
  erklärt der Nutzer später); Rang = einer der Online-Ränge, höherer Rang = schwerere CPU.
- Gefunden: duel_terms holt alles über Funktions-Eigenschaften von _root.all_nut, die die EXE setzt (GetWindowTitle,
  GetHeaderTitle1/2, GetCondtion1–4, GetBonusNum/GetBonusData, GetBossBattleClearRank …; MissionData m_rankId).
  Online-Ränge: icon_rank_bp.gfx rank_1 … rank_10. Weg wie Lebensanzeige: eigene Rückruf-Funktionen setzen oder den
  EXE-Rückruf abfangen. Offen: Rangliste/Zuordnung zur CPU-Stärke (Nutzer fragen).

## v60 – Kampfvorgaben-Bildschirm: Spielername, Bonus, Online-Rang, CPU-Stärke (ungetestet)
- Wunsch nach Test v58 + Antwort „Die 10 Connections-Ränge“.
- Beim Erscheinen würfelt die DLL Spielername (einer der 200) und Online-Rang 1..40 (10 Ränge × 4 Stufen wie
  icon_rank_bp). Derselbe Name steht auf dem Namensschild und im Kampfvorgaben-Bildschirm.
- CPU-Stärke: advBtlSelParam+0x5a4 = (Rang−1)/4 = 0..9 (Spiel kopiert es bei 0x939440 nach [0x21c9460]+0xa94;
  Freier Kampf Leicht..Max = 0/2/4/7/9). Höherer Rang = stärkerer Gegner, Rang 1 = Stufe 0, Rang 37–40 = Stufe 9.
- duel_terms (Einrichtung 0x826780): Vorschalthaken auf den AS-Aufruf 0x72c5d0, erkannt an der Rücksprungadresse:
  - SetOpponentTitle (0x82990b, dunkle Leiste „w“) → „Besiege <Spieler>!“, Bonuszeile 0 „1 Kakashi Karte von 40“
    (Karten-Symbol „card“, Kästchen leer, ohne Zahl), Zeile 1 aus, Buchstaben-Rang aus, Online-Rang nh_rank an + setRank.
  - SetRank (0x8271aa) im Ninja Battle übersprungen; HideBonus (0x826a5d) unverändert.
  - Außerhalb Ninja Battles läuft alles normal, nur nh_rank wird ausgeblendet (Eigenschaft setzen 0x72c850).
  - Minimap-Bytesprüfung überspringt 0x72c5d0, wenn der Haken sitzt.
- build_duel_terms_gfx.py: Connections-duel_terms.gfx + ImportAssets2 ../icon_rank_bp/icon_rank_bp.swf (wie
  net_match_rank) + PlaceObject3 per Klassenname nut_rank_icon „nh_rank“ in mc_win (Sprite 30), Tiefe 70, an der Stelle
  von mc_rate, Größe 0,45. ABC unverändert. Original gesichert in original/duel_terms.gfx; install.py kopiert /
  restore stellt zurück.
- Offen: Bonuszeile – Text steht in der Bedingungszeile (txt_terms), Belohnungsname leer; anpassen, sobald „Karte von
  40“ erklärt ist. Zufällige Figuren (Modell + Revolution-Stehanimation müssen je Figur geladen werden).
- Tests: alle 6 OK (test_ablauf: Rang→CPU, Aufrufstellen, fremde Stelle/anderer Modus/Ninja Battle, Rang 23 → +0x5a4 = 5,
  Kampfvorgaben nach dem Kampf aus). DLL ohne Warnung (build_log_v60.txt leer). install_log_v60.txt „fertig: normal“,
  md5 DLL d5fd5179…, duel_terms.gfx a6681cf8….
- Backups: dll/ninjaheroes_v60pre.c.bak, dll/XInput9_1_0_v59.dll.bak, tests/test_ablauf_v60pre.c.bak,
  install_v60pre.py.bak, NOTIZEN_v60pre.md.bak.

## v61 – Zufällige Herausforderer (82 Figuren, ungetestet)
- Nutzer „Ja, Figuren bauen“, Auswahl „Alle“ (eigene Hub-Figur nie).
- tools/nb_pool.py (aus build_hub.py): spielbar laut playerSettingParam (<code>00) + Figur-ID aus characode +
  Connections-Modell data/spc/<code>bod1 + Revolution data/rpg/<code>bod1r mit <code>nut0, alle Verweise auflösbar
  (kid_motion.check; Zubehör-Clumps erlaubt, wenn data/spc/<code>acc1 sie definiert → wird mitgeladen).
  Name = deutscher Text des ersten c_cha-Schlüssels (z. B. „Kakashi Hatake“, „Kaze-Kage: Gaara“).
  → 82 Figuren (8 mit Zubehör), dll/nh_nb_pool_gen.h. Ausgelassen 15: 1hak, 2asm, 2pea, 2sgt, 3hnz, 3irk, 3kbt, 3tob
  (Extra-Map passt nach dem Ausschneiden nicht), 1zbz, 2hdn, 2skr, 2ten, 2tkg, 2tmr, 3nrt (fehlende Materialien/Knochen
  im Connections-Modell).
- Steh-Animationen (wo möglich mit Springen/Landen für Schritt 2) im Patch-Archiv data/patch/171/common.cpk
  (151 Dateien, 188 MB); Kinder behalten ihre vorhandene Datei. Kakashi wird nicht mehr per ccLoadFile im Hub-Skript geladen.
- DLL: nb_files_ready würfelt je Hub-Besuch eine Figur und lädt Modell, Animation und Zubehör über den
  Ressourcenverwalter (0x10b2d30 wie ScriptLoadXfbin, fertig? 0x10b2a20, 20 s Grenze). Erst danach wird sie angelegt.
  Entladen (0x10b3100) beim Würfeln einer anderen Figur und nach dem Kampf. Kampf: Gegner = Figur-ID der Pool-Figur;
  Bonuszeile „1 <voller Name> Karte von 40“.
- Offen/zu prüfen: Größe von Blase/Namensschild bei sehr großen/kleinen Figuren; ob alle Modelle mit der
  Revolution-Animation sauber stehen (Log „Herausforderer … lade“ / „geladen nach … Bildern“ zeigt die Figur).
  Beim Verlassen von Ninja Heroes bleiben die Dateien der letzten Figur bis zum nächsten Besuch geladen.
- Tests: alle 6 OK (test_ablauf: Pool-Daten, 60 Würfe nie 1nrt, Laden Temari mit Fächer, 20-s-Grenze, Wechsel entlädt,
  gleiche Figur bleibt, nach dem Kampf entladen). build_log_v61.txt leer, build_hub_log_v61.txt,
  install_log_v61.txt „fertig: normal“, DLL md5 303fb16c…, common.cpk cf96fda7….
- Backups: dll/ninjaheroes_v61pre.c.bak, dll/XInput9_1_0_v60.dll.bak, tests/test_ablauf_v61pre.c.bak,
  build_hub_v61pre.py.bak, NOTIZEN_v61pre.md.bak.

## v62 – Kampfvorgaben-Haken, Namensschild-Text, Werkzeuge im Kampf, 29 Items im Laden (Test v61, ungetestet)
- Test v61 (Nutzer): Darui stand, Blase/Schild ok; Name im Schild zu hoch; Kampfvorgaben unverändert („w“, Rang „D“
  sichtbar, kein Bonus); im Kampf Standard-Werkzeuge statt der Palette; Wunsch: Verbrauch zieht ab, mehr Items im Laden.
- **Kampfvorgaben:** Im Ninja Battle fehlen die Gegnerdaten (+0x270) → 0x8296c0 ruft SetOpponentTitle nie auf (SetRank
  auch nicht). Neu: Füllen an SetConditionTitle (0x827039, Rücksprung 0x82703e, läuft immer, Original läuft weiter).
- **Namensschild:** build_namepl_gfx.py TXT_Y −8 → 8 (Bild: Text 16 px zu hoch), nh_namepl.gfx e46b327c…, ABC gleich.
- **Laden:** Nutzer „Alle Connections-Kampf-Items“ → alle 29 Art-0-Items mit Preis (BATTLE_ITEM76..150; 164..192 sind
  Doppel, Figuren-Items ohne Preis). Die 7 bisherigen Spezialwerkzeuge zuerst, Rest nach Nummer. Preise = Connections-ItemInfo.
- **Werkzeuge im Kampf:** Palette 0x72faa0 + Kampfbeginn 0x950a10 lesen je Team Item-Kennung +0x2ac[4] (CRC 0x127c020
  der Item-Kennung) und Anzahl +0x2bc[4]; alle −1 → gespeichertes Standard-Set (0x59b340). DLL schreibt die Palette mit
  Besitz-Anzahl in BattleSelectParam und advBtlSelParam; leere Palette → Platz 0 = −2 (kein Standard-Set).
  Connections-Werkzeuge laden über eine Leiste nach ([0x21d74c8]+0x18+Team*0x90, je Platz +0xc Leiste 0..100).
  Nutzer „Platz gesperrt“: Haken 0x94c400 (Leiste auf 0 = Benutzen, nur volle Leiste zählt) zählt Verbrauch;
  ist die Anzahl verbraucht, verhindern 0x94b7c0 (auf 100) und 0x94ac10 (Aufladen) das Wiederaufladen. Nach dem Kampf
  (auch Abbruch) Besitz abziehen, aufgebrauchte Items aus der Palette, speichern.
- **Offen/zu prüfen:** Platz-Reihenfolge (S4-Flash 0 oben, 1 unten, 2 links, 3 rechts – Connections gleich?); die
  Anzahl in der Kampf-Palette zählt im Kampf nicht mit (Connections zeigt keine Stückzahl live); Team 0 = Spieler.
- Tests 6× ALLE TESTS OK (test_ablauf v62-Block, test_shop 29 Items). build_log_v62.txt leer, DLL 50a4a40b…,
  install_log_v62.txt „fertig: normal“. Backups *_v62pre.*, XInput9_1_0_v61.dll.bak.

## v63 – Schild-Text, Werkzeug-Plätze, VS-Bilder (Test v62, ungetestet)
- Test v62 (Nutzer): Kampfvorgaben mit Titel/Bonus/Online-Rang „absolut perfekt“ (Glitzern); Werkzeuge im Kampf ok, aber
  Bombenkugel (Palette links) lag unten; Name im Schild jetzt zu tief; VS-Streifen ohne Figurenbilder.
  Log: Kampf gegen Yagura (3ygr, Figur 74 – stimmt mit characode/playerSettingParam) – Kampfbild zeigte Roshi (72)!
- Plätze: Connections-Kampf 0 oben, 1 links, 2 unten, 3 rechts (Tasten 1–4) → NBI_SLOT {0,2,1,3}.
- Schild: TXT_Y 2 (−8 zu hoch, 8 ~6 px zu tief), nh_namepl.gfx 8c739ca9….
- VS-Bilder: SetIcons(false, Bild1, Bild2, "") lädt ../charicon_vs/vs_<Name>.xfbin; Name aus 0x598420([Spiel+0x20],
  Figur, Kostüm) (z. B. „ssk1“, wie 0x826400). Diagnose-Log: Figuren in beiden Eigenschaften zur Kampfvorgaben-Zeit.
- **Neue Wünsche (offen):** (1) Anzahl je Werkzeug im Kampf – Connections' duel_item.nut_palet hat KEIN SetItemNum
  (die Zahlen 1–4 sind Tasten) → braucht eigene Textfelder/Methode in duel_item.gfx; (2) im Kampf statt Figurennamen
  Online-Spielernamen (Gegner: erfundener Name, Spieler: Steam-Name) + Rang-Symbol + Kampfpunkte (BP, Nutzer „KP“);
  (3) Schritt 2: bis zu 5 Herausforderer, springen in Spielernähe (nicht direkt davor) herein, nach Nichtansprechen weg,
  dann neuer an anderem Ort. Zeiten widersprüchlich beantwortet (Text: 30 s bleiben / 5 s Pause; Auswahl: 1 Min / 15 s)
  → nachfragen.
- Tests 6× OK, build_log_v63.txt leer, DLL 3fafa2df…, install_log_v63.txt „fertig: normal“. Backups *_v63pre.*, XInput9_1_0_v62.dll.bak.

## v64 – bis zu 5 Herausforderer + Kampf-Anzeige Name/Rang/KP (Test v63, ungetestet)
- Nutzer nach v63: „es kommen keine neu! Spielername wird auch nicht angezeigt sowie der Rang!“
- **Herausforderer (Schritt 2):** g_nbs[5] je Platz FREE → LOAD (Modell + Revolution-Animationen wie v61) → WAIT
  (Landeplatz 4,5–11 m vom Spieler, nicht im Blickkegel ±60°, Boden auf Spielerhöhe ±1,5 m, keine Wand dazwischen,
  3,5 m Abstand zu den anderen) → IN (fällt aus 4,5 m mit <code>jmp1) → LAND (lan0, 16 Bilder) → STAND (nut0, Leuchten,
  !-Blase, Namensschild, 30 s) → OUT (jmp0, springt vom Spieler weg nach oben, ccDeleteCast 0x5b99d0 nach 40 Bildern;
  Effekte ccDeleteAnm-Kern 0x535540) → GONE (Dateien nach 30 Bildern entladen) → FREE (5 s). Start: erster nach 2 s,
  dann je 5 s. Zeiten = Freitext des Nutzers (30 s / 5 s; die Auswahl „1 Min / 15 s“ widersprach) → NB_STAY_S/NB_GAP_S.
  Uhren stehen bei offenem Menü/Laden/Ja-Nein und während des Gesprächs. Jede Pool-Figur nur einmal, nie die Hub-Figur.
  Pool-Kopf (tools/nb_pool.py) hat jetzt `jump` (Bit 0 jmp0, 1 jmp1, 2 lan0, 3 lan1): 62 von 82 alle, 4 ohne lan1,
  16 ohne Sprung (springen mit nut0). Revolution-Längen: jmp0/jmp1 20 Bilder, lan0 13–22.
- Effekt-Namen je Platz nh_nb<Platz>_aura0..3 / nh_nb<Platz>_icon; je stehendem Herausforderer ein eigener
  Namensschild-Film. Ansprechen: nächster stehender vor dem Spieler → Daten in g_nb (slot, pick, code, name, rank, kp).
- Neue Hub-Szene (nach Kampf, Laden ↔ Konoha): stehende werden an derselben Stelle neu angelegt (BACK), der bekämpfte
  und springende sind weg. Neuer Hub-Besuch / Hub verlassen: alle Dateien entladen.
- **Kampf-Anzeige wie Online:** Connections zeigt Online-Namen mit gauge_net.gfx (networkHud 0x7d5b90, nur mit
  Online-Verwalter [0x21c29c0]; all_net1p/all_net2p.Initialize(Name, Wellen-Stufe), txt_id 1P x 41 / 2P x −41).
  Neue lose Datei OTHER/gauge_net/nh_gaugenet.gfx (build_gaugenet_gfx.py, ABC unverändert): Import icon_rank_bp +
  nut_rank_icon „nh_rank“ in beiden Seiten (Größe 0.22). DLL: eigener Film beim Kampf-Leisten-Update 0x73a7f0
  (jedes Kampfbild, Vorschalthaken, Prolog 48 8b c4 48 89 58 10), sichtbar mit der Kampf-Anzeige 0x73eab0 (ein) /
  0x73eb30 (aus). Text „<Name>  <KP> KP“, Wellen-Symbol aus; 1P = Steam-Name (steam_api64
  SteamAPI_SteamFriends_v017 + ISteamFriends_GetPersonaName), 2P = erfundener Name. 1P-Rang-Symbol hinter dem Textende
  (GetTextFieldWidth), 2P an der Wellen-Stelle.
- **KP:** Rang-Schwellen aus Connections data/network/NetRankParam.xfbin (Rang 1 ab 0 … Rang 40 ab 70000).
  Herausforderer: zufällige KP im Bereich seines Rangs. Spieler: Speicherdatei kp= (Start 0 = Rang 1); Sieg
  +60 + 15 × Rangstufe des Gegners (1..10), Niederlage −30 (nicht unter 0) – eigene Regel, vom Nutzer noch zu bestätigen.
- Tests 6× ALLE TESTS OK (test_ablauf neu: Abschnitt 11 „bis zu 5 Herausforderer“ 75 s simuliert, 12 „Kampf-Anzeige“).
  build_log_v64.txt leer, DLL ea0bfad1…, nh_gaugenet.gfx 3181973e…, install_log_v64.txt „fertig: normal“.
  Backups *_v64pre.*, XInput9_1_0_v63.dll.bak.
- Noch offen: Anzahl je Werkzeug im Kampf (duel_item braucht neue Textfelder), „Karte von 40“-Erklärung, schwere
  Gegner rot, Prüfen ob Kampfgegner = Hub-Herausforderer (v62 Yagura/Roshi).

## v65 (teilweise) – Test v64: Herausforderer springen ein; Kampf-Anzeige unsichtbar; 5 zu viele
- Kampf-Anzeige: Log zeigt Film angelegt/gefüllt/eingeblendet, aber nichts zu sehen → Film-Ebene 4 wird im Kampf nicht
  gezeichnet; Kampf-UIs nutzen Ebene 2/3 (networkHud 0x7d5b90: 0x72b510(ui,&h,"networkHud",pfad,1,3,4)) → jetzt (1,3,4).
- Höchstens 2 Herausforderer (g_nb_max = 2). Nur DLL kopiert (ea0bfad1… → v65), Tests OK.
- OFFEN: (1) Sprung/Landung aus Storm 4: S4 data/spc/<code>bod1c.xfbin (= identisch in Connections) hat <code>jmp0/jmp1/lan0
  (81/82 Pool-Figuren, 3hsm nicht lesbar; jmp0 16–20, jmp1 16–29, lan0 9–16 Bilder); Plan: tools/nb_pool.py neue Datei
  data/rpg/<code>bod1j.xfbin = kid_motion.subset(bod1c, jmp0/jmp1/lan0) (check ok für 2kks), Revolution-Datei nur nut0,
  DLL nbs_motion: Datei je Animation. (2) Belohnung je Sieg: Ryo wie Duell + zufällige Items, Kämpfe speichern.
  Duell-Ryo (ccUiBattleResult): Balken LEBEN/ZEIT/BONUS (0x911950), Wert × Faktor 0.2 (Modus 5/14: 1.0):
  Leben = max(0, Runden[rec+0x131d28/+0x131d2c]*100 − Schaden float rec+0x2a0[Team]); Zeit = Runden×Zeitlimit(rec+0x140,
  <0 → 99) − Summe Rundenzeiten 0x94ead0(rec+0x1f0,i); Bonus = Σ Typ-1-Einträge Anzahl(0x915760(id,team))×Mult+Basis
  (resultGradeParam: COMBO 1, THROW 2, NINJUTSU 2, OUGI 3, RENKEI 5, AWAKE2 3, … CPULV 20). Rang S/A/B/C/D (Schwellen
  90/70/45/20/0, ROUND_ 180/140/90/40/0; Wert d 1600/1360/1200/960/800). Summe 0x913780: Σ Balken-Ryo (0x918730),
  letzter Balken Typ 3 (Rang) → Summe = Rang-d × Summe / 100 — noch zu bestätigen. rec = [0x21d74c8].
- **v65 fertig (Rest):**
  - Sprung/Landung aus Storm 4: tools/nb_pool.py → data/rpg/<code>bod1j.xfbin (Storm-4 data1.cpk <code>bod1c: jmp0/jmp1/lan0),
    75 von 82 Figuren; ohne (Ausschnitt nicht sauber/nicht lesbar): 1gar 1kib 1nej 2jug 2nrx 3hsm 3mnt → fallen in nut0.
    Revolution-Datei <code>bod1r nur noch nut0. DLL lädt bod1j als 4. Datei, nbs_motion nimmt bod1j für alles außer nut0.
  - Belohnung je Sieg (dr_snapshot jedes 10. Kampfbild über den Kampf-Leisten-Haken, dr_reward in nb_after_battle):
    Duell-Formel wie oben; Bonus-Zähler = Getter der Ergebnis-Tabelle 0x915000 direkt aufgerufen (Team 0):
    COMBO 0x914f00, THROW 0x916070, NINJUTSU 0x9159f0, OUGI 0x915b70, RENKEI 0x915cd0, AWAKE2 0x914cb0,
    RENKEI_AWAKE 0x915d30, DODGE 0x9156a0, CANCEL_CHAKRADUSH 0x914d80, GUARD_BREAK 0x9158c0, CPULV 0x914fb0,
    ATEMI 0x914c80, SUPPORT 0x915fb0, LEADER_CHANGE 0x914e10, ITEM 0x915920 (SPECIAL_* = Typ 2, zählen beim Ryo nicht).
    Annahme: Rang-Balken-Wert 1.0 (Ryo = Rang-Wert × Summe / 100), Modus nicht online (Faktor 0.2, Leben/Zeit ×4).
    Items: zufällig aus dem Laden-Sortiment (29 Kampf-Items), 1 + (Rang A: +1, S: +2). Speicherdatei kampf.anzahl,
    kampf.siege, kampf.ryo (+ ryo, item.*). Log „Belohnung … Ryo (Rang …, Punkte …)“ und „Bonus-Zaehler: …“.
  - Sprechblase: Revolution data/ui/adv/adv_free_r00.xfbin (dataRegion.cpk, ganz ins Patch-Archiv, eigener Pfad),
    Anm adv_adv_talkicon_buddy00 (Atlas adv_talkicon unten rechts = zwei Figuren; Handschlag = friend00), Hüpfen 2× langsamer.
  - Build: build_hub_log_v65.txt (Archiv 171: 226 Dateien, 75 × bod1j, adv_free_r00), build_log_v65.txt leer,
    DLL e81a3c5c…, install_log_v65.txt „fertig: normal“, Tests 6× OK. Backups *_v65pre.*, XInput9_1_0_v64.dll.bak.
    build_hub nb_icon_slow: Revolution-Blase hat 1 Hüpf-Spur (Storm 4: 2) → Prüfung runs >= 1.

## v66 (2026-12-12) – Fixes nach Test v65
- Test v65: nur EIN Herausforderer hatte ein Namensschild; Symbol wechselte (Handschlag usw.); Kampf-Anzeige unsichtbar;
  Storm-4-Sprung nicht abgespielt.
- Namensschild: zweiter Film auf DERSELBEN Datei wurde nie fertig (Film-Knoten 0, Log „subtitle nach 5 s nicht da“).
  Jetzt eigene Datei je Platz: nh_namepl.gfx + nh_namepl2.gfx (build_namepl_gfx.py schreibt Kopie, install.py kopiert).
  NB_MAX = 2 (vorher 5 Plätze, Grenze 2).
- Blase: alle talkicon-Anms teilen Atlas adv_talkicon (256×192 DXT5, 4×3 Felder) und schalten Felder um → build_hub
  nb_icon_buddy() kopiert das Feld unten rechts (zwei Figuren) in alle 12 Felder.
- Kampf-Anzeige: Connections' networkHud wird mit all_nut.gotoAndPlay("in") (0x7d5f70) / ("out") (0x7d6000) gezeigt;
  SetVisible allein lässt den Film im Startbild (außerhalb). Jetzt SetVisible + gotoAndPlay.
- Sprung: getrennte bod1j-Datei wurde nicht abgespielt → jmp0/jmp1/lan0 als Seiten in <code>bod1r.xfbin angehängt
  (nb_pool.py). 80/82 mit Sprung (ohne: 3hsm, 3mnt). DLL lädt wieder 3 Dateien.
- Backups *_v66pre.*; Tests 6× OK.
- Installiert: DLL c0d9c677…, Archiv 171 151 Dateien, install_log_v66.txt „fertig: normal“. Ungetestet im Spiel.

## v67 (2026-12-13) – Test v66
- Nutzer: Sprung „falsche Bewegung“ (Kampf-Sprung); Namen sollen mit Entfernung kleiner werden; im Kampf Figurenname weg,
  Rang höher.
- Sprung: Storm 4 hat Abenteuer-Bewegungen je Figur in sim/data2.cpk (+ patch/12) data/rpg/<code>bod1r.xfbin
  (jmp0/jmp1/lan0, dazu ent0/ent2 „Auftritt“, out0/out2 „Abgang“, run/wlk/spk …). nb_pool.py nimmt jetzt zuerst diese
  Abenteuer-Sprünge (66), sonst Storm-4-Kampf bod1c (15, Teil-1-Figuren fehlen im S4-Abenteuer), ohne: 3mnt.
  ent/out nicht benutzt: Wurzelbewegung unbekannt (anm.py liest das S4-Abenteuer-Format nicht) → Kandidat, falls
  der Abenteuer-Sprung immer noch nicht passt.
- Namensschild: Set3Line(x, y, half, scale) setzt scaleX/scaleY des Schilds; DLL scale = 500 cm / Abstand
  (max 1, min 0.4), Abstand Schild-Spieler; Log „Groesse … (… cm)“.
- Kampf: gauge_p (Film „battleGauge“ am Kampf-Leisten-Objekt, self von 0x73a7f0) all_nut.all_gauge_1p/2p.dmy_name
  alpha 0 jedes Bild bei aktiver Kampf-Anzeige; Rang-Symbol y 26 → 12 (BH_RANK_Y, beide Seiten).
- Tests 6× OK, build_log_v67.txt leer, DLL 60e06150…, Archiv 171 151 Dateien, install_log_v67.txt „fertig: normal“.
  Backups *_v67pre.*, XInput9_1_0_v66.dll.bak. Ungetestet im Spiel.

## v68 (2026-12-13) – Test v67 (Teil 1 installiert)
- Nutzer: Reinspringen richtig, Wegspringen falsch (Bild: Beine hängen); Blase flackert etwas; Menü-Unschärfe falsch
  (→ wie Storm-4-Abenteuer); Kopfzeile KP 99999999 (→ eigene KP ab 0, Rang-Schild wie Online); Controller im Menü
  verzögert; Minimap-Leisten „C“ oben rechts/„T“ unten links weg; Spielername im Hub; leere Box in Kampfvorgaben →
  Effekte des Gegners (gegessene Items wie Schnellrennpille); 2P „KP dann Name“; Rang unter der dunklen Leiste
  (rechts neben den orangen Kugeln); Storm-4-Beuteanzeige im Kampf mit zufälligen Ninja-Werkzeugen „wie Storm 4“
  (für dieselben Leistungen), dafür am Ende keine Zufalls-Items mehr.
- Erledigt: Wegsprung jmp0 ganz, jmp1 erst Bild 26 (NB_OUT_FALL); 2P-Text „KP  Name“, Rang x 403 / −414, y 154;
  Kopfzeile SetBP 0x75f5f0 / SetRank 0x760460 (g_kp, nb_rank_of_kp); Menü-Tasten: ExternalInterface-Tabelle
  GetPadPress 0x21beef0 / GetPadRepeat 0x21bef08 auf eigene Funktionen, Tasten je Spielbild gesammelt bis zur Abfrage
  (Flash 30 B/s, Spiel 60); map_sm Tiefe 66 (Wolke „C“) entfernt, all_quest Größe 0; Hub: dmy_name alpha 0 +
  nh_gaugenet-Film (Ebene 4) nur 1P-Name; Unschärfe = S4 0x48da60: +0xc8 0.0, 50 Bilder (v48: 1.0/20).
- Blase: buddy00-Anm hat nur eine Hüpf-Spur (y 0…−5), Material statisch → Flackern nicht aus der Animation.
  Verdacht: Durchsichtigkeits-Sortierung mit dem Leuchten – beim Nutzer nachfragen.
- Offen: Gegner-Effekte in der Box (Items vor dem Kampf, Wirkung + Text), Storm-4-Beuteanzeige.
- Tests 6× OK, build_log_v68.txt leer, DLL 737e8187…, install_log_v68.txt „fertig: normal“ (erster Lauf abgebrochen,
  wiederholt). Backups *_v68pre.*, XInput9_1_0_v67.dll.bak.

## v68 Teil 2 – Gegner-Effekte (installiert, ungetestet)
- Connections hat Missions-Bedingungen mit Wirkung: Tabelle 0x2046ae0 (Aufrufer 0x94a6a6), z. B. Eintrag 0 = Team 2 bekommt
  Zustand 0x12b (ATK_UP), Dauer −1 (ganzer Kampf), Stärke = Prozentwert. Zustand anlegen: 0x9af060(Zustände = Figur+0x11758,
  Zustand, Dauer, float Stärke); Figur: 0xad88b0(Team, Nr.). Zustandsnamen 0x2058180 (0x20 Byte je Eintrag, 1..0x1ff):
  0x12b ATK_UP, 0x12c DEF_UP, 0x12d SPD_UP, 0x12e BREAK_UP, 0x12f CHAKRA_UP, 0x134 ATK_DOWN …, 0x143 IGNORE_ITEM.
  Texte t_battlecondition_000..227 (z. B. 037 „Feind-Angriffsstärke +<var 1> %“, 040 „Feind-VER +<var 1> %“).
- Umsetzung: Herausforderer würfeln beim Erscheinen 0–2 Esswaren (je 1/3): Nahrungspillen → ATK_UP, Schildkrötenpillen →
  DEF_UP, Schnellrennpille → SPD_UP, Kraft-Mochi → BREAK_UP, je +20 % (NB_COND_PCT, wie eine Missions-Bedingung „+20 %“).
  Im Kampf einmal angelegt (nh_gauge_update, sobald Team-2-Figuren da sind), Log „Gegner hat gegessen: …“.
  Kampfvorgaben: SetupBattleCondition(0..2, „1. <Itemname>: <Storm-4-Beschreibung ohne (kurze Dauer)>“), ohne Items „Keine“;
  die 3 leeren Zeilen des Originals (Rücksprung 0x827290) werden im Ninja Battle übersprungen.
- Storm-4-Beute im Kampf (Schritt 9, offen): S4/Connections ccBattleDropItemManager::Update (Connections 0x51d0a0) –
  Seite verliert einen Lebens-Anteil → 50/70 % Chance → Kugel 0x537eb0 (ccDropItemBallManager [0x21d7520]) +
  COSTUME_MATERIAL_%03d nach Seltenheit (die Kunais). In Connections wird die Funktion nirgends aufgerufen (keine Verweise).
  Anzeige: ccUiFlashDropItem (vtable 0x18f6c38) = icon_item2/cutin_get.swf (RequestStart 0x775810, RequestPlayEff 0x775790,
  Lader 0x79ad40 mit duel_item/%s.xfbin + icon_item-Symbolen). Kugel-Physik 0x537970.

## v68 Teil 3 – Beute im Kampf wie Storm 4 (ungetestet im Spiel)
- Regel wie ccBattleDropItemManager::Update (Connections 0x51d0a0, dort tot): 10 Stufen; faellt das Leben einer Seite
  (Team-Satz [0x21d74c8]+0x18/+0xa8 -> 0x94b3b0(...,0) -> vt+0xcc8 / vt+0xcd0) unter (Rest-1)/10 -> 70 % Beute
  (erzwungen, wenn < 3 gegeben und Rest <= 3). Seltenheit r<=10 Stufe 3, <=30 Stufe 2, <=60 Stufe 1, sonst 0.
- Statt Kunai-Material: Ninja-Werkzeug der Preisstufe (<=1000 / <=2000 / <=6000 / teurer), direkt in g_inv.
- Anzeige wie Connections-Missionsbelohnung 0x73d570: Kugel 0x537f90([0x21d7520], 0) + 0x79ad40([0x21d7608], Item-Eintrag
  0xae7230, 1) -> icon_item2/cutin_get.swf, Symbol duel_item/c_bat_xxx.xfbin (gibt es in data3), Ton beim Start nativ.
- Kugel kommt an -> natives RequestPlayEff 0x775790 (Ton 0x28); AS-Effekt dort nur fuer Material (eff_mtr+(Symbol-600)/10),
  darum im invoke-Haken (Rueckkehr 0x7757d1) zusaetzlich mc_eff.gotoAndPlay('eff_mtr1..4') nach Seltenheit.
- Zufalls-Items am Kampfende entfernt (nur noch Ryo); Log "Beute im Kampf: ...".
- DLL md5 49028f9f…, Vorgaenger dll/XInput9_1_0_v68b.dll.bak.

## v69 – Rang höher, Werkzeug-Anzahl im Kampf (Test v68, ungetestet)
- Test v68 (Nutzer, Bild): „Alles sieht gut aus im Kampf“; Rang minimal höher → BH_RANK_Y 154 → 146.
- Wunsch: Anzahl je Ninja-Werkzeug wie Storm 4. Entscheidungen: „Anzahl oben rechts“ (unten rechts = Tasten-Zahl 1–4),
  beide Seiten; Gegner-Anzahl „Nach Online-Rang“ (Rangstufe 1–4: 1, 5–7: 2, 8–10: 3); „Die Platte die ich ausgerüstet
  habe verändert sich nicht, der NPC benutzt seine eigene Platte die jedoch immer random ist“.
- RE: Connections ruft in 0x72faa0 / 0x730130 je Platz duel_cmn-`SetItemNum(platz, [this+0x178+4*platz], false)` auf
  `_root.all_nut.all_item_1p/2p.mc_item` (Pfade [0x200aa18]/[0x200aa20], UI [0x21be600]) – Connections' nut_palet hat
  die Methode nicht (S4: txt_stock in all_duel_item_N). Gegner haben nativ keine Anzahl: 0x94c200 setzt aus „num“ nur das
  Aufladetempo (+0x10). Team-2-Satz in den Kampf-Eigenschaften +0x340 → Werkzeuge +0x4fc / +0x50c.
- duel_item.gfx (build_duel_item_gfx.py, Original in original/duel_item.gfx f0946cf5…): Import ../xcmn/xcmn_font.swf +
  in mc_item_gauge (Sprite 10) smb_font „txt_stock“ Tiefe 40 bei (26, −58). ABC unverändert. md5 95335d43….
- DLL: Herausforderer bekommt 4 verschiedene zufällige Laden-Werkzeuge (nur vom Kampf gekannte), Anzahl nach Rang,
  Verbrauch/Sperre über dieselben Haken wie beim Spieler (Satz +0x90); sein Verbrauch ändert den Besitz nicht.
  Zahlen: invoke-Haken an den SetItemNum-Stellen (Rückkehr 0x72fefa / 0x73059c) schreibt alle 4 txt_stock der Seite
  (außerhalb Ninja Battles leer), danach nach jeder Benutzung im Kampfbild.
- Tests 7× OK (test_ablauf Abschnitt 16), build_log_v69.txt leer, DLL 17213d54…, install_log_v69.txt „fertig: normal“.
  Backups *_v69pre.*, XInput9_1_0_v68c.dll.bak. Lage der Zahl (26, −58) ist geschätzt – Test-Bild abwarten.

## v70 – Test v69: Rang, Zahlen, Hilfscharaktere, Beute nach Stärke + Kunais, „erhalten!“ (ungetestet)
- Test v69 (Nutzer, Bilder): Rang-Symbol „etwas klein“, höher Richtung HUD → BH_RANK_Y 146 → 128, scaleX/Y 0.29 (Film 0.22).
  Werkzeug-Zahlen „etwas zu groß und hinter dem HUD“ (Nachbarkreis verdeckt) → Größe 0.7 bei (20, −32), duel_item.gfx 0ee3393a….
- Hilfscharaktere: Rangstufe 4–7: 1, 8–10: 2 (Nutzer-Wahl), zufällig aus nb_pool, nicht der Gegner (Team-2-Plätze 1/2).
- Beute: Chance 55 % + 5 %/Rangstufe, Mindestbeute 2 + Rangstufe/3 (Nutzer: „Meine Beute im Kampf“ mehr bei Stärke);
  halb Ninja-Werkzeug, halb Ninja-Schatz wie Storm 4 0x51d0a0: COSTUME_MATERIAL_(Stufe*5 + 1..5) (eigene 50/50-Aufteilung).
  Effekt bei Schätzen nativ (eff_mtr aus Symbol 6xx), bei Werkzeugen weiter unser eff_mtr.
- „Erhalten“: cutin_get UpdateSingle schreibt txt_mtr jedes Bild aus all_nut.m_str (+ mc_bg-Breite) → DLL setzt m_str
  auf „<Name> erhalten!“ (Wortlaut der Connections-Nachricht „<var 1> erhalten!“), sobald eine neue Einblendung läuft.
- Neue große Wünsche in INHALT_NINJA_HEROES.md (Ninjas/Karten/Erwachen → Team-Formation → Open-Chat → Erhöhen).
- Tests 7× OK, build_log_v70.txt leer, DLL 512aee30…, install_log_v70.txt „fertig: normal“. Backups *_v70pre.*, XInput9_1_0_v69.dll.bak.

## v71 – Menü „Ninjas“ + Erwachen (2026-12-13, ungetestet)
- Nutzerwünsche (nach Test v69) + Antworten: Karten = **Sieg mit Rang S/A** gegen den Herausforderer → 1 Karte dieser Figur;
  Liste = alle 82 Herausforderer (enthält alle 15 Kinder); Aussehen „Liste wie Item-Liste“; **alle Kinder von Anfang an
  erwacht**.
- Startmenü Punkt 0 („Ninjas“, eventcheck_000) öffnet start_item.swf (Item-Liste) mit `g_it.kind = 1` (nj_open).
  Überschrift „Ninjas“, Spalte „Karten“, Reiter „Alle Ninjas“ / „Erwacht“ / „Nicht erwacht“ (Reihenfolge: bereit, erwacht,
  Rest). Zeile: Name (nb_pool), Anzahl = Karten, Symbol = Connections-Porträt charicon_s/s_<x>.xfbin (gleiches PNG-xfbin-
  Format wie icon_item2), Beschreibung mit Kartenstand; „NEU“-Markierung = bereit zum Erwachen.
- Symbol-Zuordnung: tools/nh_ninjas.py liest data1 data/spc/player_icon.xfbin (Body Version 1001, Einträge 0x28:
  +0 Figur-ID, +4 Kostüm, +8 rel. Zeiger Symbolname) → dll/nh_ninjas_gen.h (nj_icon[], alle 82 gefunden; 2kks = s_kks2).
- Erwachen: nur Reiter 1 kennt „Benutzen“ (isUse nur in CtrlUseItem) → isUse = bereit (≥ 40 Karten). Flash ruft
  SetDecide(true)/SetSelectItemIndex/DisablePad/PopKeyHelp; DLL öffnet natives Ja/Nein-Fenster (Text-Schicht
  NH_MSG_NINJA, Schlüssel nh_nj_ask: „Möchtest du <Name> mit 40 Karten erwecken?“). Ja → −40 Karten, erwacht, speichern.
  Danach AS UpdataUseItem, SetUpKeyHelp, EnablePad.
- Speicherdatei: karten.<code>=n, erwacht.<code>=1 (Kinder gelten immer als erwacht). Neues Spiel setzt alles zurück.
- Nutzer bestätigt (2026-12-13): Erwachen **verbraucht** die 40 Karten.
- Kampf: dr_reward gibt bei Sieg + Kampfwerten + Rang S/A 1 Karte (Log „Karte <code> … -> n/40“ / „keine Karte (Rang X)“).
  Kampfvorgaben-Bonuszeile „1 <Name> Karte von 40“ unverändert.
- nh_nb_pool_gen.h wird jetzt vor der Item-Liste eingebunden (nicht mehr bei Ninja Battles).
- Tests: test_ablauf neu „17. Ninjas + Erwachen“ (Zählung, Karten nur S/A, Fenster Nein/Ja, Liste neu, Speichern/Laden);
  alle 6 OK. build_log_v71.txt leer. DLL md5 4f3895da…, install_log_v71.txt „fertig: normal“.
  Backups ninjaheroes_v71pre.c.bak, test_ablauf_v71pre.c.bak, NOTIZEN_v71pre.md.bak, XInput9_1_0_v70.dll.bak.
- Offen: Team-Formation (erwachte Ninjas wählen/spielen, Hilfscharaktere, Customizen); im Spiel prüfen: Porträts in der
  Liste, Fenster über der Liste, Liste nach dem Erwachen.

## v71b – Ninjas-Liste: Porträts kleiner, Auswahlbalken kürzer (2026-12-13)
- Test v71 (Bild): Liste läuft, Porträts + Texte da; „Bilder zu groß“, „etwas wie eine Box schaut nach links raus“.
- Box = nativer Auswahlbalken anm_bar (Sprite 5, mc_bar_base1 = xcmn_menu.nut_frame_bg ×11.91, in Storm 4 genauso)
  ragt ~300 px links über die Liste. nut_frame_bg ist nicht mittig (je Einheit −58.0 / +41.9; Maßstab Liste 1:1,
  Zeilenabstand 77 px, Ursprung Zeile bei 1346 px). build_start_item.py patch_bar: alle 3 mc_bar_base1 (Bild on ×2,
  enter) → Breite 9.5, x 101.05 = linke Kante −450, rechte Kante unverändert. Gilt auch für die Item-Liste. ABC gleich.
  start_item.gfx md5 3ed9cc44….
- Porträts: charicon_s 128 px (Items 98 px), dmy_item 0.8 → im Menü „Ninjas“ jedes Bild dmy_item scaleX/Y 0.52 (~67 px).
- Tests 6× OK (test_ablauf 17 prüft Skalierung), build_log_v71b.txt leer, DLL 404efda6…, install_log_v71b.txt „fertig:
  normal“. Backups build_start_item_v71pre.py.bak, start_item_v71pre.gfx.bak, XInput9_1_0_v71.dll.bak.

## Plan Team-Formation (Nutzerentscheidungen 2026-12-13)
- Aussehen: **native Connections-Charakterauswahl wie Freier Kampf** (Anführer + 2 Hilfscharaktere), Roster nur
  **erwachte** Ninjas (Kinder + erweckte). Customizen = **Kostüm wählen** (Links/Rechts in der Auswahl).
- **Anführer wird Hub-Figur**: Kinder sofort (nh_hub_<code>[_kostüm] gibt es), andere Figuren brauchen eigene
  Hub-Szenen (build_hub.py) → eigener Schritt.
- Kampf: Team-1-Plätze nb_slot(p+0xF0, 0/1/2, …) aus dem gespeicherten Team (bisher 0 = Hub-Figur, 1/2 leer).
- Schritte: (1) Szene 0x176 FreeBattleCharacterSelect untersuchen (Start aus dem Hub wie 0x149 auf 0x3, nur 1P,
  Ergebnis Anführer/Hilfen/Kostüme aus BattleSelectParam), Roster-Filter = erwachte Ninjas (Hauptvektor wie
  nh_install_kid_roster); (2) Team speichern (team.0..2=<code>:<kostüm>) + im Ninja Battle nutzen; (3) Hub-Figur =
  Anführer (Kinder); (4) Hub-Szenen für Nicht-Kinder.

## Untersuchung Team-Formation: Szene 0x176 ccSceneFreeBattleCharacterSelect (2026-12-13)
- Anlegen 0x884720 (0x130 Byte, Ctor 0x88d670, Vtable 0x1928ef8: [3] 0x88de80 Init, [4] 0x88db60 Update, [5] 0x88dd10
  Ende, [6] 0x88d940 Betreten). Zustandsobjekt [+0x128] (Vtable 0x1928e98), Zustände 0x2031360 (je 0x28: Name, Betreten,
  Update, Verlassen): 0 Load, 1 FadeIn, 2 Select, 3 Config, 4 SubMenu, 5 Mastery, 6 Dictionary, 7 ButtonConfig,
  8 KeyConfig, 9 Decide, 10 DecideEnd, 11 Cancel, 12 CancelEnd. Nächster Zustand = [+0x54] bei [+0x64] = 1.
- Betreten 0x88d940: kommt die Szene NICHT von 0x7b/0x7c/0x1ba/0x1be/0x1c8 (Anfrage +0xc), setzt sie beide Teams in
  BattleSelectParam (+0xF0, Schritt 0x250) zurück (0x939720) und +0x5a4 = 0x946050([0x21d9fcc]); sonst direkt Select.
- Load 0x88bfe0 braucht Eigenschaft „BattleModeSelectScene“ (0x3, Klasse 0x21698d0) – fertig über 0x878c10 –,
  „BattleModeSelectBg“ (einblenden 0x71a310(bg,1)), BattleSelectParam (+0x598 → [+0x70] Modus, +0x59c),
  Auswahl-UI 0x878280(0x3) bzw. 0x88de10; Modus 2/5: Seite 0 aktiv, Seite 1 aus (0x7501a0/0x750360/0x751af0),
  3D-Modell 0x7224d0(m, 0, 2) (+0x59c == 1 → auch Seite 1). Abenteuer/Startauswahl benutzt +0x598 = 2.
- Ende: DecideEnd (10) → Parameter Klasse 0x19375b8 (Ctor 0x91c6a0, 0x48 Byte), +0x3c = 1; CancelEnd (12) → +0x3c = 0;
  0x4ca9b0(Szenen-Verwalter, &param) = POP mit Parameter (0x109d100) auf die Szene darunter. Im Freien Kampf ist das
  0x175 FreeBattleRoot; bei uns wäre es 0x3 (Hub) – wie 0x149 beim Start.
- Ergebnis: BattleSelectParam+0xF0 Team 1, Platz k bei +k*0x70: +0 Figur-ID, +4 Kostüm (Setter 0x94cde0: +0x20, +0x28,
  +0x08 Zusatzwerte, +0x18/+0x1c aus 0x17eb20).
- Roster: Seiten 0..7, je bis 24 Plätze (1-basiert). Gefiltertes Roster der Erwachten: Seite n/24, Platz n%24+1,
  Kostüm-Einträge teilen den Platz (Links/Rechts = Kostüm).

## v72 – Team-Formation, erster Durchstich (2026-12-13, ungetestet)
- Startmenü Punkt 3 „Team-Formation“ → tf_go (Stelle merken wie nb_go, ausblenden) → 0x14a End → 0x3 Betreten
  (g_tf.pending 1 → 2, Hub-Oberfläche frei) → 0x3 Update tf_start: Roster = nur erwachte Ninjas (tf_install_roster,
  Seite n/24, Platz n%24+1, Kostüme teilen den Platz), nh_prop_create (+0x598 = 2, +0x59c = 0 in beiden Params),
  Auswahl-Hintergrund + 3D-Modell an, PUSH 0x176 (Parameter wie beim Kampf, ohne +0x24) → Zustand NH_TEAM.
- 0x3 Betreten von 0x176 → tf_after: Ergebnis Parameter+0x3c (1 bestätigt), Team aus BattleSelectParam+0xF0
  (+k*0x70 Figur, +4 Kostüm); nur erwachte Figuren übernommen (sonst Platz leer). Speichern team.<k>=<id>:<kostüm>.
  Anführer = Kind → nh_save_choice + nh_pick_hub_demo (neue Hub-Szene); sonst Hub-Figur bleibt (Log). Danach Hub an
  derselben Stelle (g_nb.resume, g_area_push). Abbruch ohne 0x3-Rückkehr: tf_abort (Roster/Eigenschaften zurück).
- Ninja Battle: Team 1 = gespeichertes Team (Anführer leer → Hub-Figur), Hilfscharaktere auf Platz 1/2.
- Alter Test wählte Startmenü-Punkt 3 als „ohne Funktion“ → jetzt Punkt 4. test_ablauf neu „18. Team-Formation“
  (Roster-Filter, Rückkehr bestätigt/abgebrochen, Kind → Hub-Szene, Speichern/Laden). Nicht offline geprüft: der
  eigentliche PUSH 0x176 und ob dessen Load (BattleModeSelectScene 0x878c10, Auswahl-UI 0x878280) im Hub-0x3 klappt.
- Alle 6 Tests OK, build_log_v72.txt leer, DLL 6917300a…, install_log_v72.txt „fertig: normal“.
  Backups ninjaheroes_v72pre.c.bak, test_ablauf_v72pre.c.bak, NOTIZEN_v72pre.md.bak, XInput9_1_0_v71b.dll.bak.
- Offen: Hub-Szenen für Nicht-Kinder als Anführer; ob Hilfscharaktere in der Auswahl wählbar sind (+0x594/+0x598).

## v72b – Absturz-Protokoll (2026-12-13)
- Test v72: Absturz direkt nach PUSH 0x176 (Log endet bei „Auswahl angefordert“, log_v72_crash.txt); kein Windows-Abbild
  (CrashDumps hat 10 Dateien = Grenze). DLL: Vectored-Exception-Handler nh_crash_veh protokolliert Zugriffsfehler
  (höchstens 3): EXE-Adresse, lesen/schreiben, Register, 24 EXE-Rücksprung-Kandidaten vom Stapel; dann normal weiter.
- Verdacht offen: 0x176 erwartet evtl. 0x175 FreeBattleRoot als Eltern bzw. Auswahl-UI 0x3+0x140 (0x88de10 → 0x88e060
  ohne NULL-Prüfung). DLL md5 siehe install_log_v72b.txt. Backup XInput9_1_0_v72.dll.bak.

## v72c – Team-Formation Fixes (2026-12-13, ungetestet)
- Test v72b (log_v72b_test.txt): Auswahl lief, aber jede Rückkehr „abgebrochen“ → nichts gespeichert, Hub-Figur blieb.
  Ursache: Rückgabe-Parameter liegt bei rsp+0x20, 0x88dc4f schreibt rsp+0x3c → Feld = Parameter+0x1c (nicht +0x3c).
  0x4ca9b0 kopiert die 0x48 Byte in einen neuen Parameter für den POP.
- „Spieler 2 muss wählen“: 0x176-Load (0x88c0fc) wendet Modus +0x598 = 2 (Seite 1 aus) nur an, wenn die Auswahl-UI
  BattleModeSelectScene+0x140 schon existiert; sonst legt er sie mit beiden Seiten an. Jetzt legt tf_ui_prepare sie vorher
  an wie die 1-Spieler-Auswahl 0x897db0: 0x878280(bms), 0x74a1f0(ui,0,1,0,0), 0x750360(ui,0,0), 0x750210(ui,0).
- Absturz v72b: im Hub 8 s nach der 3. Rückkehr, exe+79c061 (rcx = [0x21d7608] leer), aufgerufen aus einer
  Flash-Rückmeldung (Tabelle 0x77db60, 0x6d Einträge; Rückmeldung bei 0x77ffa0, String-Argument). Verdacht: die
  liegengebliebene charsel.swf an BMS+0x140. tf_ui_free löscht sie nach der Rückkehr (vt[0](ui,1), +0x140 = 0).
- Alle 6 Tests OK, build_log_v72c.txt leer, install_log_v72c.txt „fertig: normal“. Backups ninjaheroes_v72cpre.c.bak,
  XInput9_1_0_v72b.dll.bak.

## v72d – Absturz beim Öffnen behoben (2026-12-13, ungetestet)
- Test v72c (log_v72c_test.txt): Absturz sofort im 0x176-Load bei exe+751b1b: 0x751af0(ui,1) liest Seite 2
  (ui+0x468) = leer. 0x74a1f0(ui,0,1,0,0) legt nur Seite 1 an. Jetzt Oberfläche exakt wie Load-Neuanlage:
  0x74a1f0(ui,0,1,1,1), 0x750360(ui,0,0), 0x7501a0(ui,1), 0x750210(ui,0/1), 0x750230(ui,1,0); Load nimmt dann den
  „vorhanden“-Zweig und schaltet Seite 2 mit Modus 2 ab. Log zeigt Seite-2-Zeiger. Backup XInput9_1_0_v72c.dll.bak.

## v72e – Absturz in der Auswahl (Seite 2) (2026-12-13, ungetestet)
- Test v72d (log_v72d_test.txt): Oberfläche mit Seite 2 ok, dann Absturz 3 s später exe+75341f in 0x7531b0(ui, Seite 1):
  0x867ca0(Figur-ID 0) → Code → 0x529440 Roster-Suche → NULL (Code nicht im gefilterten Roster) → [NULL+0x18].
  0x176-Betreten leert beide Teams (0x94cb50 → Figur 0).
- Fix: 0x529440 (66 Aufrufer, reine strcmp-Schleife über mgr+0x30..+0x38, letzter Treffer) per Absolutsprung durch
  nh_roster_find ersetzt; im Zustand NH_TEAM bei fehlendem Code → erster Roster-Eintrag (Log max. 5x). Original-Bytes
  geprüft. Test in Abschnitt 18. Backups ninjaheroes_v72epre.c.bak, XInput9_1_0_v72d.dll.bak.

## v72f – Team-Formation nur 1 Seite (2026-12-13, ungetestet)
- Test v72e: Auswahl läuft, aber rechts COM-Seite (Sasuke). 0x176 = Duell-Bildschirm; Modus 2 = „gegen COM“
  (Spieler 1 wählt nach Seite 1 auch Seite 2: 0x88c676 → 0x751af0(ui,1)/0x750360(ui,1,0)). Kein nativer 1-Seiten-Modus.
- Nutzerentscheidung: „Rechte Seite ausblenden“ (statt Abenteuer-Auswahl 0x149 oder so lassen).
- Umsetzung: Vorschalthaken 0x88c5c0 (Select-Update, 6 Bytes 40 57 48 83 ec 40, HOOK_SKIP) nh_tf_select:
  * Flash: _root.all_nut.{mc_conf_2p, mc_cos_sel_2p, mc_char_sel_2p, mc_sprt_2p, mc_name_2p, mc_ope_cstm_2p, mc_2p_in,
    mc_custom_2p}.visible = false jedes Bild (0x72c850(ui, "charsel", …)).
  * 3D-Modell Seite 2 (ccUiCharacterSelect3DModel+0x40) abgekoppelt, in tf_cleanup zurück (alle Zugriffe NULL-geprüft).
  * Seite 1 fertig (0x74c620(ui,0,0)) → ui+0x54 = 1, Zustand [+0x54] = 9 Decide, [+0x64] = 1 (wie 0x88c63d).
- test_ablauf: Beute-Test (Zeile 1629) einmal zufällig fehlgeschlagen, 3× wiederholt OK (vorbestehend, Zufall).
  Backups ninjaheroes_v72fpre.c.bak, XInput9_1_0_v72e.dll.bak.

## v72g – linke Seite steuern (2026-12-13, ungetestet)
- Test v72f: rechte Seite ausgeblendet, aber Steuerung lag auf der rechten Seite. Grund: Modus 2 im Load-„vorhanden“-
  Zweig (0x88c1cd: 0x7501a0(ui,0), 0x750360(ui,1,0), 0x751af0(ui,1)) = dieselben Aufrufe wie der Wechsel auf die
  COM-Seite im Select (0x88c699) → Seite 1 gilt als fertig. Jetzt +0x598 = 1 (lokal 2 Spieler; 0x176 behandelt nur
  2/3/5 besonders): Spieler 1 steuert Seite 1, nh_tf_select bestätigt, sobald Seite 1 fertig ist.
  Backups ninjaheroes_v72gpre.c.bak, XInput9_1_0_v72f.dll.bak.

## v72h – Absturz Startmenü, Modell links (2026-12-13, ungetestet)
- Test v72g (log_v72g_test.txt): links steuerbar, Bestätigen → Hub, Anführer 50 (Neji) = Hub-Figur ok. Aber:
  schwarzer Hintergrund/keine Figur links; Hilfscharaktere 0/0 gespeichert (Nutzer: „kein Team wählen; für nur
  1 Charakter muss man denselben 3× wählen“ – Rückfrage offen); Absturz exe+79c061 beim späteren Startmenü-Öffnen.
- Absturz: Flash-Rückmeldung RemoveFromUpdateFontList (0x77ffb0, Name bei 0x588a8) → 0x780019 mov rcx,[0x21d7608]
  (Hauptmenü-Verwalter, im Hub null) → 0x79c030. Fix wie v53: 12-Byte-Stelle → nh_font_rm; ohne Verwalter Aufräumen
  wie 0x79c13e (Text-Objekt xf_destroy, Film-Verweis 0xea5e70). [0x21d7608] = ccGame+0x6d88 (Anlage 0xad719e).
- Modell links: Modus 1 → Load ruft 0x7224d0(m,0,2) nicht; nh_tf_select ruft es im ersten Select-Bild.
- Backups ninjaheroes_v72hpre.c.bak, XInput9_1_0_v72g.dll.bak.

## v73 (13.12.) – Nutzerwünsche nach Test v72h
Entscheidungen: Menü-Effekt **Abdunkeln** statt Unschärfe; Effekte im Kampf = **gegessene Items**; Titel = **alle
Connections-Titel frei**, NPCs Zufallstitel; Ninjas-Menü-Musik = **mp3 des Nutzers** (Title BGM 02.mp3, ausdrücklich freigegeben).
- **Tasten (v68) zurückgenommen**: Nutzer: Eingabe stockte wegen der Unschärfe, nicht wegen Flash. `PL_DISABLED 1` →
  pl_frame tut nichts, ExternalInterface-Tabelle GetPadPress/GetPadRepeat bleibt nativ.
- **Unschärfe aus** (nh_menu_fx ruft blur_set nicht mehr). **Abdunkeln**: tools/gfx_dim.py legt in start_top, start_item
  (Items + Ninjas) und start_nin4 eine schwarze DefineShape3 (Alpha 0x8C ≈ 55 %, -200..2120 × -200..1280 px) auf Tiefe 1,
  all_nut wandert auf Tiefe 2. ABC unverändert. Eingebaut in build_start_top.py / build_start_item.py / build_ning_gfx.py.
- **Hilfscharaktere**: Auswahl-UI 0x7457f0 löscht bei UI+0xa4 (= Param+0x594) ∈ {1,2,16,17} beide Hilfsplätze
  (0x94caf0 auf Team+0xa0/+0x110). nh_prop_create setzt 1 → tf_start setzt jetzt +0x594 = 0 (wie Freier Kampf). Ungetestet.
- **Testhilfe**: NJ_TEST_CARDS_CODE "2itc" – inv_load hebt Itachi immer auf 40 Karten ("" = aus).
- **Ninjas-Musik**: tools/mp3wav.exe (Windows Media Foundation → 48 kHz 16 Bit) + VGAudioCli (HCA, Schleife ganzes Stück,
  4 834 416 Samples, 100,7 s) → build/snd/ninjas_bgm.hca. bgm_hub.py bettet es als zweites Stück **BGM_nhninjas = Cue 218**
  (AWB-Id 1) neben BGM_adv00 (Cue 217) ein. DLL bgm_ninjas(1) bei nj_open, (0) in it_free bei kind 1; bgm_play
  überschreibt nicht, bgm_stop stoppt beide.
- Tests: Abschnitt 13 (Tasten nativ), 19 (Itachi-Karten), 20 (Ninjas-Musik); alle 6 Tests ok. DLL v73b md5 e1c0b554.
- Offen: Online Profil (Ninja-Info-Karte), Titel, Kampf-Anzeige Rang/Titel/gegessene Items.

## v73c (13.12.) – Test v73b
- Test v73b (log_v73b_test.txt, Bild): Itachi erweckt (40 Karten ok), Ninjas-Musik wechselt (Cue 218 ↔ 217) ok.
  Fehler: Itachi als Anführer nicht im Hub (keine Hub-Szene für Nicht-Kinder, erwartet); Kostüme/Anpassungen gehen
  nicht (Rückfrage offen); Auswahl schwarz; Ninjas-Liste zeigt „nicht alle“ (Pool = 82 von 99 spielbaren, Rückfrage).
- Hilfsplätze: 0x7457f0 behält sie nur, wenn Typ (+0x594) ∉ {1,2,16,17} **und** +0x59c == 1 (sonst 0x94caf0 auf
  Team+0xa0/+0x110). v73b hatte +0x59c = 0 → jetzt 1. Abfrage 0x74d670 = dieselbe Bedingung.
- Schwarz: Log „Auswahl-Hintergrund nicht gefunden“ – Eigenschaft BattleModeSelectBg ist nach dem ersten Kampf weg
  (beim Hub-Start noch da). tf_bg_create legt sie wie 0x3-Betreten 0x877f60 an (0x60 Byte, Ctor 0x719d60(obj,
  "ccUiBattleModeSelectBg::Ctrl", 0x3c, [0x1b7787c], "…::Draw", 0x57, [0x1b7787c]), Verweis-Vtable 0x1773478 +8 = 0,
  Halter 0x17731a0); tf_bg_free entfernt die Eigenschaft und löscht das Objekt (vt[0](obj,1)). Test Abschnitt 21.
- Hub für Erwachsene: Revolution data/sim/data.cpk hat data/rpg/<code>bod1r.xfbin für 136 Figuren (Erwachsene mit
  <code>nut0/run1, teils wlk0, z. B. 2itc ohne wlk0, 2nrt mit wlk0) → Grundlage für Hub-Szenen der Nicht-Kinder.
- DLL v73c md5 e724f990, alle 6 Tests ok. Backups ninjaheroes_v73cpre.c.bak, XInput9_1_0_v73b.dll.bak.
- **Nutzerentscheidungen (Rückfrage nach Test v73b):** Ninjas-Liste = **alle spielbaren Connections-Figuren** (auch
  Boruto-Ära; Karten für Figuren ohne Hub-Auftritt z. B. als Kampf-Beute); Kostüme: **wählbar, aber im Hub/Kampf nicht
  sichtbar**; Anpassungen (Connections-Zubehör) **im Hub und im Kampf**; erwachsene Hub-Figuren mit
  **Revolution-Animationen** (Stehen/Rennen je Figur, Gehen wo vorhanden, sonst Rennen langsamer).

## v74 (13.12.) – Erwachsene im Hub, alle Ninjas, Anpassungen im Kampf
- **Erwachsene Hub-Figuren** (Entscheidung Revolution): tools/adult_motion.py baut je Pool-Erwachsenem aus Revolution
  data/rpg/<code>bod1r.xfbin (eigene Knochen, kein Umbinden): nh_<code>run.xfbin <code>nhrun0 (run1, 2× langsamer),
  nh_<code>wlk.xfbin <code>nhwlk0 (wlk0 2× bzw. ohne wlk0: run1 4× langsamer), nh_<code>spr.xfbin <code>nhspr0
  (Connections-Duell-run1 3×). Stehen = Pool-Datei <code>bod1r.xfbin nut0. 64 von 67 ok; aus: 2jug (Kurvenformat 16),
  3hsm (Knochenname nicht ASCII), 4muu (keine Füße/Fußweg 0). build_hub.py: adults(), char_id(), adult_costumes()
  (Kostüm nur, wenn <modell>bod1.xfbin existiert), Szenen nh_hub_/nh_shop_<code>[_k] für alle; Lade-Skript ohne
  Kinder-Hilfsskelette, mit Pool-Zubehördatei. nh_motion_gen.h: NhMotion + run (cm/Bild, 0 = Kinder-Tabelle),
  nh_hub_chars[] (Kinder + Erwachsene). DLL: nh_pick_hub_demo/tf_after über nh_hub_chars; fl_run_speed Erwachsene =
  run × 1.3 (FL_ADULT_GAIN).
- **characode**: Tabelle endete bei „3mdr_2“ → nur 110 IDs; jetzt ganze Tabelle (279 Kürzel, z. B. 7brt = 159).
- **Ninjas-Liste = alle spielbaren**: tools/nh_ninjas.py nj_extra[] = Figuren der Connections-Auswahl
  (characterSelectParam, 168 Grundkürzel) außer Pool, mit ID + Name + charicon_s-Symbol → 82 + 81 = 163. Ausgelassen
  (keine ID/Name): 2tyo, 2gav, 8mdr, 3itc, 8brb. DLL: NJ_ALL_N, nj_code/nj_name/nj_id/nj_icon_of. Karten für nj_extra:
  bei Sieg mit Rang S/A zusätzlich 1 Karte einer zufälligen, nicht erwachten weiteren Figur.
- **Anpassungen im Kampf**: Setter 0x94cde0 schreibt nur +0/+4/+8/+0x18/+0x1c/+0x20/+0x28 des 0x70-Platzes; tf_after
  merkt den ganzen Platz (vor tf_cleanup!), Speicherdatei teamraw.<k>=hex, nb_battle_start kopiert ihn (wenn ID passt).
  Log „Team-Formation: Platz k roh …“ zeigt die Bytes. Anpassungen im Hub: offen (Zubehör am Hub-Cast unbekannt).
- Build: build_hub.py lief ~1,5 h (204 Hub- + 204 Laden-Szenen, sta_script 5,7 MB, Patch-Archiv 201 MB / 343 Dateien).
  Generierter Kopf-Kommentar war offen → build_hub.py repariert. Alte Tests angepasst (Liste NJ_ALL_N, Kakashi ist jetzt
  Hub-Figur, Gehtempo-Grenzen für Erwachsene). Alle 6 Tests ok, DLL v74 md5 98bbaa79, install_log_v74.txt „fertig:
  normal“. Backups *_v74pre.*, XInput9_1_0_v73c.dll.bak.

## v75 (13.12.) – Online Profil + alle Titel frei
Test v74 (Nutzer): Team-Auswahl ok (Hilfschars), alle Ninjas als Karten da, Itachi im Hub spielbar, Ninjas-Musik ok.
Zu beheben (Nutzer-Reihenfolge: **Online-Titel zuerst**): Musik etwas leise; große Figuren (Itachi) laufen mit Sprint-
Animation; Menü-Navigation noch etwas langsam; Ninja-Werkzeuge: Steuerkreuz-Symbole flackern (PS/Xbox-Wechsel) und
rechts falsche Steuerkreuz-Symbole; „erhalten“-Anzeige im Kampf etwas tiefer.
- **Titel in Connections** = Ninja-Info-Karte, Seite „Name“ (Szene 0x1c3): zwei Bausteine aus NetCardNameParam
  (data/network/NetCardParam.xfbin, 1016 Einträge à 0x20, Basis 0x14: 542 × title_name1_* „aus Konoha-Gakure“ …,
  474 × title_name2_* „Shinobi“ …). Rang-Titel = NetCardTitleParam (56, Art 7, Texte großteils Platzhalter) – nicht frei.
  Bausteine sind Sammlungs-Gegenstände Art 1 (Liste 0x5aa130(Sammlung [0x21d75c0], vec, Art)); Besitz =
  0x5ade20(Speicher 0x224b590, Art, Hash, Index) (Bitfelder). Gewählte Bausteine: int16 [0x21da01a]/[0x21da01c].
- Kartenszenen: 449 0x1c1 EditMenu, 450 Skin, 451 Name, 452 Title, 453 Image, 454 Voice, 116 InfoCardView.
  Online-Menü öffnet 0x1c1 bei 0x6970b6: [0x23182d0] = [menü+0x98] (Karten-UI, in 0x1c1 nur null-geprüft), PUSH
  0x109e840; Karten-Szenen verlassen sich per POP 0x109e330.
- DLL v75: Startmenü blendet den versteckten S4-Punkt „Erinnerungen“ ein (Rückruf +0x24 IsOpenMemory = 1) →
  advStartMenu_014 „Online Profil“, Hilfe advStartMenu_008 = nativer Text „Bearbeite deine Ninja-Info-Karte.“.
  Punktnummern jetzt 0 Ninjas, 1 Online Profil, 2 Werkzeuge, 3 Items, 4 Team-Formation, 5 Erhöhen. Online Profil
  läuft wie Team-Formation (g_tf.kind = 1): ausblenden → 0x3 Update PUSH 0x1c1 → POP auf 0x3 → Hub an derselben
  Stelle. Haken 0x5ade20 (HOOK_RET): Art 1 → besessen, nur solange Ninja Heroes läuft (g_nh_stage != aus) – im
  normalen Connections-Online bleibt alles nativ. Log „Online Profil: … Titel a/b“.
- Tests angepasst (Menünummern), neuer Abschnitt 23. Alle 6 ok. DLL md5 0ceb97c6, install_log_v75.txt „fertig: normal“.
- Offen: Titel im Kampf (gelb, Mitte unter der Leiste) + Zufallstitel der NPCs; danach die Fehlerliste oben.
- **v75b** Test v75: kein „Online Profil“ im Menü, und „Erhöhen“ (Punkt 4) startete fälschlich die Team-Formation.
  Ursache: Flash ruft IsOpenMemory schon innerhalb Init 0x732c60 (Rückruf-Objekt wird dort neu angelegt) → +0x24 = 1
  danach kam zu spät. Fix: Rückruf-Verteiler 0x732980, Fall IsOpenMemory 0x732ad4 `cmp [rbx+0x24],0; setne dl` →
  `mov dl,1` (Klasse ccUiFlashAdvStartTop hat in Connections sonst keinen Nutzer). Menünummern werden nur
  verschoben, wenn der Patch sitzt (g_st_mem_patched). Alle 6 Tests ok, install_log_v75b.txt „fertig: normal“.
- **v75c** Test v75b: Kartenmenü öffnet (nur über schwarzem Grund). Nutzer: soll wie im Online-Menü aussehen – erst
  die Karte (Rang, Titel, Meistgespielt, „C Bearbeiten“), Bearbeiten-Menü darüber. Native Kette (ccSceneNetworkMenu):
  Karten-Ansicht ccUiFlashNetCard (vtable 0x18fc9d8) = Einzelstück Netzwerk-Verwalter +0x182d20, Getter
  0x83afd0([0x21c29c0]); Öffnen wie 0x7b07b0: 0x7c25c0 (eigene Daten), vt[4] 0x7bfbd0 (Aufbau), 0x7c27d0(karte, ein/aus)
  = Eingabe (+0x148). Besitzer ruft jedes Bild vt[6] 0x7bd6b0 (Zustand +0x288: 1 Start … 5 bedienbar, 4 Ausblenden,
  8 Kampfspruch; Q schließt selbst → 0); 0x7c1bf0 = fertig. C setzt Karte+0x54 Bit 1 → Menü (0x616b04): Eingabe aus,
  +0x54 = 0, Zustand 0xc → PUSH 0x1c1 mit [0x23182d0] = Karte. DLL: op_start öffnet die Karte (statt PUSH), 0x3 Update
  → op_update (vt[6], C → PUSH 0x1c1, fertig → Hub), POP 0x1c1 → op_after (Eingabe wieder an). Test Abschnitt 23.
  Unsicher: Karte ohne vorher besuchtes Online-Menü (Netzwerk-Verwalter/Kartendaten). install_log_v75c.txt ok.
- **v75d** Test v75c (log_v75c_test.txt): „Online Profil: kein Netzwerk-Verwalter [0x21c29c0]“ → zurück in den Hub.
  Verwalter wird nur in ccSceneNetwork-Load (0x8a105c) bzw. Debug-Netzwerkmenü über 0x83ad30() angelegt (Einzelstück
  0x183360 Byte, einziger Schreiber, nie freigegeben). DLL ruft 0x83ad30 jetzt selbst, wenn er fehlt.
  Außerdem im Log: ABSTURZ exe+f86129 (lesen +0x10 von 0) im Ninja-Battle-Kampf direkt nach „Survival-Verwalter
  zurück (0x3 wird abgebaut)“ – Ursache offen (Nutzer fragen, was er tat).
- **v75e** Test v75d: Verwalter angelegt, Karte aber „geoeffnet (Zustand 0)“ → sofort „geschlossen“ → Hub. (Der Log-
  „Absturz“ in v75c war Alt+F4.) Ursache: vt[4] baut nur auf; das Öffnen ist 0x7c2030(karte, modus) (Online-Menü
  0x616e18 mit 0): +0x270 = modus, lädt eigene Daten neu (Vergleich eigene ID → +0x274 = 1 „eigene Karte“), +0x288 = 1.
  Zustände (Tabelle 0x7bde58, Index Zustand-1): 1 Start (modus 0 → 2, ohne Netz), 2 swf laden, 3 Einblenden, 4 Schließen
  (Ausblenden → 0), 5 bedienbar, 6/7 Netz, 8 Q = Kampfspruch übernehmen → 4, 0xb C = Bearbeiten (+0x54 = 1, wartet bis
  Besitzer +0x54 = 0, dann 5). Eingaben in 5: Bit 0xa/0xb Seite, [0x9709518]+0x1e4 = Q, Bit 0xc = C (nur bei +0x274,
  sonst Freund-Anfrage 7), Seiten-Handler +0x80 (0x7bec00: Bit 0xf X Anzeige wechseln, +0x1e0 E Kampfspruch).
  Datenwahl wie 0x615e89: Standard-Karte 0x7c25c0 nur wenn 0x21da01a..028 Standard (028 == 0xfff), sonst 0x7c2ac0.
  DLL: Lader → vt[4] → 0x7c2030(karte, 0) → +0x274 sicherstellen → Eingabe an; Zustandswechsel werden geloggt.
- **v75f** Test v75e (log_v75e_test.txt): Karte lief an (Zustand 1 → 2 → 3), dann ABSTURZ exe+625a1d beim Einblenden:
  Rang-Anzeige 0x7c04b0 → 0x845bd0 → 0x6259d0 liest Rang-Tabelle [net+0x182ed8] mit 0 Einträgen → Index -1.
  Tabelle wird von 0x625640 aus data/network/NetRankParam.xfbin gefüllt; die Datei lädt sonst nur
  ccSceneNetTitleStorage (0x89d8a9, Dateiliste 0x2032f48) beim Online-Start. DLL: eigener Datei-Lader wie 0x196f90
  (0x1272600(0x40) + Ctor 0x127c090, Datei 0x127cb30, fertig 0x127ca80; bleibt bestehen, Tabelle zeigt in die Datei),
  danach 0x83b8e0(net) (falls keine Tabelle) bzw. 0x625640(tabelle). Karte öffnet erst, wenn Einträge > 0 (Modus 3,
  max. 900 Bilder, sonst zurück in den Hub). Weitere Netz-Felder der Karte (0x182d00/0x182d08) sind null-geprüft.
- **v75g** Test v75f (Nutzer-Bild): Karte ohne Absturz, aber nur Hintergrund/Figur/Tastenhilfe (xcmn_win_search.swf), kein
  Info-Feld. Feld = net_card.swf (all_card_1, SetCard1P/2P/3P; importiert xcmn_win_search, net_top, net_rank,
  collect_badge, icon_rank_bp, icon_char_master, xcmn_net_region …). vt[4] 0x7bfbd0 legt den Film einmalig an
  (0x72b870(.., [0x20117e0] = net_card.swf, 1, 5, 0) → Karte+0x2d8, Sperre +0x268) – ohne geladene Datei bleibt +0x2d8 leer.
  Nativ lädt 0x6d4df0 genau net_rank.swf + net_card.swf über einen Flash-Lader. DLL: eigener Flash-Lader
  „NinjaHeroesNetCard“ (0x72b8d0, bleibt) fordert beide an; Karte erst, wenn beide (0xc0f9a0) und die Rang-Tabelle da sind;
  war die Karte schon ohne Film aufgebaut (+0x268 gesetzt, +0x2d8 leer) → +0x268 = 0, vt[4] neu.
- **v75h** Test v75g: ABSTURZ exe+f84ca9 (Scaleform, tiefe Rekursion) direkt nach „Karte war ohne Film aufgebaut – wird neu
  aufgebaut“, beim ersten Öffnen. Grund: Getter 0x83afd0 legt die Karte beim ersten Aufruf an (0x340 Byte, Ctor 0x7bc6c0)
  und ruft sofort vt[4] – v75g holte die Karte vor dem Laden, dann zweiter Aufbau (+0x268 = 0) → Absturz. Jetzt: vorhandene
  Karte nur über net+0x182d20 ansehen (Beschäftigt-Prüfung), Getter erst in op_open_card nach geladenem net_card.swf/
  net_rank.swf/NetRankParam; kein Neuaufbau mehr. Importe von net_card.swf (net_top, collect_badge, xct_deco2,
  xcmn_net_region …) lädt der Flash-Lader selbst (die EXE fordert z. B. xct_deco2/xcmn_net_region nirgends an).

## v76 – Titel im Kampf (gelb, Mitte unter der Leiste) + Zufallstitel für Herausforderer
- Titel-Text nativ: 0x62fac0(textobjekt, baustein1, baustein2) = wie SetCard1P (0x7c0638, Karte+0x2a0). Reihenfolge je Sprache macht 0x62ef50 (0x5a1aa0 / 0x5a1bc0 = Sorte des Bausteins).
- Bausteine = Index in Sammlungsliste Art 1: 0x5aa130([0x21d75c0], vektor, 1); Eintrag gilt, wenn Typkette (vt[0], +0x18) 0x21b5060 enthält.
- Textobjekt: Ctor 0x1273620, vtable 0x1761658, std::string ab +0x18 (Länge +0x28, Kapazität +0x30).
- Spieler: 0x21da01a / 0x21da01c. Herausforderer: fester Zufallstitel je Name (Hash), Sorte A + Sorte B aus der Liste.
- nh_gaugenet.gfx: je Seite Kopie der txt_id-Platzierung als "nh_title" (Tiefe 4, y +102 px); ABC unverändert.
- DLL: SetTextSize 26, Farbe 0xFFD800, Mitte x 263 (1P) / −274 (2P). Rang nach außen: x 43 / −54 (vorher 403 / −414).
- Platz rechts unter der Leiste bleibt frei für die gegessenen Items (nächster Schritt).
- Backups: ninjaheroes_v76pre.c.bak, test_ablauf_v76pre.c.bak, build_gaugenet_gfx_v76pre.py.bak, Spiel: XInput9_1_0_v75h.dll.bak, nh_gaugenet_v75h.gfx.bak. DLL md5 4b6584e3.

## v77 – Abzeichen-Banner im Kampf + Titel-Fix
- Nutzer-Bild: lila Banner „Beinaheunfall“ = Connections-**Abzeichen** (collect_badge: base/frame/icon + Name). Nutzer: Banner + Titel („Beides“), Rang rechts neben dem Banner.
- Abzeichen-Daten: collectNameParam.bin (Satz 0x90, Eintrag im Speicher = Satz + 0x18): Schlüssel +0x28 („Medal_140“), Rahmen +0x40, Symbol +0x48, Schriftfarbe +0x50, Hintergrund +0x54, Bedingungen +0x5c (18 × int, −1 = leer).
- Karte: Abzeichen-Kennung = 0x21da028 & 0xfff (0xfff = keins). Index über 0x5a67b0([0x21d75c0], 7, Kennung) → Liste Art 7, Typ 0x21b5040. Stufe 0x59fbb0 (≤0 → 0x5a1380), Schrei 0x59fb50, Text 0x109b0c0(Schlüssel).
- Flash: collect_badge all_nut.CreateDesign(Name, Rahmen, Symbol, Farbe, Grund, Stufe, Team-Text, Team, Schrei), wie EXE 0x10cc90. nh_gaugenet importiert ../collect_badge/collect_badge.swf, „nh_badge“ Tiefe 5, Größe 0.34.
- **Titel-Fix:** Die Karte rechnet Titel-Kennungen erst in Listen-Indizes um (0x5a67b0(…, 1, Kennung), 0x7c3afa). v76 übergab die Kennungen direkt → falscher Titel. v77 rechnet um.
- Lage: Banner-Mitte x 81 / −92, y 171; Rang x 247 / −258, y 145; Titel mittig unter dem Banner (y 195, Größe 24). Herausforderer: Zufallsabzeichen und -stufe, je Name fest.
- Backups: ninjaheroes_v77pre.c.bak, test_ablauf_v77pre.c.bak, build_gaugenet_gfx_v77pre.py.bak, Spiel: XInput9_1_0_v76.dll.bak, nh_gaugenet_v76.gfx.bak. DLL md5 60e3822b.

## v77b – Abzeichen-Schlüssel korrigiert
- Spiel v77: „Seite 1 kein Abzeichen (Kennung 570, Index 45)“ → Schlüssel lag nicht bei +0x28. Native 0x10d8f7: rbx = [Eintrag+0x10] = Nachrichten-Schlüssel, Name = 0x109b180(Eintrag+0xa8, Schlüssel, Werte).
- Index 45 = Medal_126 „Der Allerstärkste“ (= Abzeichen auf der Nutzer-Karte). Listen-Index = Satz-Nr. in collectNameParam. Kein Medal-Text hat Platzhalter, deshalb reicht 0x109b0c0.
- Nutzer nennt diese Banner „Titel“ (Karte Bild 2, Liste „Titel 92/542“ Bild 3). Spieler = Karten-Banner, Herausforderer = zufällig aus dieser Liste. Der gelbe Text („Shinobi aus Konoha-Gakure“) bleibt, Nutzerwahl „Beides“.
- Backups: ninjaheroes_v77bpre.c.bak, test_ablauf_v77bpre.c.bak, Spiel XInput9_1_0_v77.dll.bak.

## v77c – Feinlage nach Nutzer-Bild v77b (Banner ok)
- Gelber Titel-Text ausgeblendet (Nutzer: „Shinobi aus Konoha-Gakure … weg haben“). Er wird noch berechnet und geloggt, aber nicht gezeigt.
- Banner 10 px zur Mitte und 10 px tiefer: x 91 / −102, y 181. Gemessen in v77b: Banner-Mitte Bildschirm ~(335, 245), Rang ~(500, 220).
- Rang auf Banner-Höhe: y 180 (vorher 145), x 257 / −268.
- Backups: ninjaheroes_v77cpre.c.bak, test_ablauf_v77cpre.c.bak, Spiel XInput9_1_0_v77b.dll.bak. DLL md5 a79aefef.

## v77d – Banner 3 mm tiefer, Rang 1 mm mehr Abstand
- Banner y 196 (+15 px). Rang y 195, bleibt auf Banner-Höhe. Rang x 263 / −274 (+6 px zur Mitte).
- Nutzer: „dann passt alles“. Backups: ninjaheroes_v77dpre.c.bak, Spiel XInput9_1_0_v77c.dll.bak. DLL md5 ac0da6ad.

## v78 (13.12.) – Fehlerliste nach Test v77
Nutzer: Banner/Rang „dann passt alles“, dann **Fehlerliste zuerst**. Antworten: Musik zu leise = **die mp3** (Ninjas-Menü,
Cue 218); langsame Menüs = **Startmenü (Hub) + Laden**; „erhalten“ = **über den Ninja-Werkzeugen, etwas höher**;
Erwachsene ohne eigenes Rennen = **Revolution-Bürgerlauf**.
- **Musik**: ninjas_bgm.wav RMS −19,1 dBFS (Hub adv00 −12,7). +4 dB mit weichem Begrenzer (Decke −0,54 dBFS, 2 ms
  Vorschau, 60 ms Rückkehr; greift bei 9 % der Abtastwerte) → RMS −15,4 dBFS. VGAudioCli `-l 0-4834415` (Schleife ganz,
  Kopf wie vorher: 4724 Rahmen, Schleife 2–4723). Backups build/snd/ninjas_bgm_v77pre.wav/.hca.bak.
- **„… erhalten!“**: cutin_get all_nut.all_cutin_get stand oben (y 247, lay_1; natives lay_2 = y 748). DLL setzt
  beim Beute-Text auch `all_cutin_get.y = LOOT_TXT_Y 690` (über den Werkzeug-Kreisen ab ~815, etwas höher als lay_2).
- **Menü-Tasten**: alle Menü-Filme laufen mit 30 Bildern/s (auch die nativen) → v68-Sammeln wieder an (PL_DISABLED 0,
  nur bei offenem Startmenü/Laden). Neu: leere ExternalInterface-Tabelle beim ersten Bild → nächstes Bild erneut statt
  dauerhaft aus.
- **Ninja-Werkzeuge flackern**: Palette = Storm-4-duel_ite4, ihr Steuerkreuz-Bild `mc_item_base` ist aber die
  Connections-Klasse item_plat.nut_base (3 Bilder xbox/ps4/kb, kein stop). Connections' nut_palet.Initialize ruft
  `mc_item_base.Initialize()` (GetCurrentInputDeviceType → CreateButtonCore, Anmeldung EntryToUpdateFontList; EXE
  0x79d3f5 ruft bei Gerätewechsel ResetText + CreateButtonCore(Geräteart [0x21b4bc0])); Storm 4 nie → Bilder liefen
  durch. DLL ruft nach Initialize(false) einmal `_root.all_nut.all_ning.mc_palette_all.mc_palette.mc_item_base.
  Initialize()`. Listen-Symbole rechts (mc_btn, all_btn_plat key_up/key_dwn/key_l/key_r) haben in S4 und Connections
  dieselben Bildmarken – „rechts falsch“ vermutlich das durchlaufende Tastatur-Bild; im Test prüfen.
- **Erwachsene rennen mit Sprint**: Revolution run1 = schneller Ninja-Lauf, run0 = normales Rennen (2nrt 17,5/24,8,
  2kks 23,0/26,4 cm je Bild). tools/adult_motion.py: Rennen = run0 (20 Figuren); ohne run0 bzw. nicht verarbeitbar
  (2sik Kurvenformat 16) → Revolution 1cmnrun0_m/_f (data/rpg/1cmnbod1r.xfbin) umgebunden wie Kinder-Gehen
  (cmn_run: model_map/retarget/fix_bone_lengths/add_models/slow_down/rename → <code>nhrun0; Frauen FEMALE: 2cyb 2hnt
  2ino 2kar 2knn 2mkg 2tnd 3ksn 3nyg 3who) → 39 Männer + 5 Frauen. Gehen ohne wlk0 wie entschieden aus dem Rennen
  (jetzt run0 bzw. Bürgerlauf, 4× langsamer). build_hub.py: Lade-Skript dieser Erwachsenen lädt data/spc/1cmnbod1.xfbin
  (Hilfsknochen der Quelle, wie bei den Kindern). Weiter 64 Erwachsene (aus: 2jug, 3hsm, 4muu).
  Backups tools/adult_motion_v78pre.py.bak, build_hub_v78pre.py.bak, build/common_v78pre.cpk.bak,
  dll/nh_*_gen_v78pre.h.bak, dll/ninjaheroes_v78pre.c.bak, tests/test_ablauf_v78pre.c.bak, tests/test_ning_v78pre.c.bak.
- Build: build_hub_v78.log EXIT 0 (18:35–19:33), common.cpk 203567104 Byte; nh_motion_gen.h z. B. 2itc run 10.56
  (vorher 12.54), 2nrt 8.59 (vorher 12.09). DLL v78 md5 07aea951, build_log_v78.txt leer, alle 6 Tests OK,
  install_log_v78.txt „fertig: normal“. Backup XInput9_1_0_v77d.dll.bak. **Ungetestet im Spiel.**

## v79 – Navigation, leerer Reiter, Steuerkreuze, Team-Formation, Kostüme, Erwachsenen-Gehen (2026-12-13)
Test v78 (Nutzer, 3 Bilder): Navigation komisch (doppelt/gar nicht/zu schnell), „Schlüsselitem“ hängt, Steuerkreuz neben
jeder Ninja-Werkzeug-Zeile, Figur in der Team-Formation manchmal unsichtbar, Kostüm im Hub/Kampf falsch, Anpassungen
unsichtbar, Erwachsene rennen zu schnell und gehen nicht (Entscheidung „Storm-4-Abenteuer-Gehen“).
- **Navigation** (pl_handler/pl_frame): je Flash-Abfragerunde genau eine Antwort; Pad-Drücke (vt[5]) und Wiederholungen
  (vt[7]) werden bis zur nächsten Abfrage gemerkt und danach gelöscht; was das Flash in derselben Runde schon nativ bekam,
  wird abgezogen (kein Doppel, wenn Flash vor dem Haken fragt). Wiederholungen werden nicht mehr verdoppelt.
  Log je Menü-Sitzung: „Druecke Pad n, an Flash n, Doppel verhindert n“. Test 13: 4000-Bilder-Simulation in 3
  Reihenfolgen (Flash 30 B/s, Spiel 60 B/s), Einzeldruck genau 1×, Druck ohne Abfrage kommt bei der nächsten an.
- **Leerer Reiter**: start_item.CtrlSelectList ruft bei 0 Einträgen SetErrorEnter(true), SetDecide(true), DisablePad() –
  Steuerung blieb aus. it_call Fall 17 setzt g_it.err → nächstes it_step: SetUpKeyHelp + EnablePad (test_items).
- **Steuerkreuze**: UpdataBar vergleicht paletteNo mit `pushbyte 255` = **-1** (AVM2 pushbyte ist vorzeichenbehaftet).
  NG_NONE 255 → -1 (test_ning).
- **Team-Formation-Modell**: „3D-Modell Seite 1 an“ kam in keinem Log – im 1. Auswahl-Bild gab es das Modell noch nicht.
  0x7224d0(m, 0, 2) setzt Seite 0 [m+0x38] (+0xc8 = 5, +0x64/+0x54 = 1), tut ohne [m+0x38] nichts. Jetzt jedes Bild
  versuchen, bis m und [m+0x38] stehen (g_tf_model_on).
- **Zufallswahl**: 0x5294d0 nimmt bei [Verwalter+0xd8] == 1 die ungefilterte Liste (Vektor +0x48, Daten +0x60/+0x68) →
  Log 19:48 „Plaetze 114/241/238“ (5mdr, 8ssf, 9dlt – nicht erwacht). Während unseres Rosters +0xd8 = 0, danach zurück.
- **Kostüme**: Team-Platz (0x70) +0 Figur, **+4 Kostüm** (Setzer 0x94cde0; +0x18/+0x1c daraus abgeleitet über 0x17eb20),
  +0x20, +0x28, +8. Seite = 0x250 Byte (3 Plätze + Rest bis +0x250, Kopie 0xd5870 aus Oberfläche Seite+0x30 bei
  0x7458d8 → 0x939720). Oberfläche: Seite k = [ui+0x460+k*8], Zeiger +0x3f0/+0x3f4/+0x3f8 (Seite/Platz/Kostüm),
  gewählte Einträge als Kürzel+Kostüm-Texte im Vektor +0x18/+0x20 (0x74df44). Text → Datensatz 0x8683c0
  ([[0x21d7490]+0x130], Text, aus 0x40) +4 Figur, +8 Kostüm (playerSettingParam-Zählung = Hub-Szenen nh_hub_<code>_<k>).
  In allen v78-Logs stand +4 = 0. v79: tf_side_codes liest die Texte vor tf_cleanup; Feld 0 + Text-Kostüm derselben Figur
  → Text gilt; Kampf: nach dem Rohkopieren nb_slot mit dem Kostüm (setzt +0x18/+0x1c neu). Log: Texte, Zeiger und der
  Seiten-Rest ab +0x150 (Diagnose Anpassungen).
- **Anpassungen (Zubehör) offen**: wo Connections das Zubehör ans Modell hängt, ist nicht untersucht; möglicherweise im
  Seiten-Rest +0x150..+0x250 (wird bisher NICHT in den Kampf kopiert). Rohdaten kommen mit v79 ins Log.
- **Erwachsene** (tools/adult_motion.py): RUN_SLOW 2.5. Gehen: 1. eigenes Revolution-wlk0, 2. eigenes Storm-4-wlk0
  (S4 sim/data2.cpk data/rpg/<code>bod1r.xfbin, über CpkBuilder – rev_cpk.extract_bytes kann S4 nicht entpacken),
  3. Storm-4-Abenteuer-Gehen 1cmnwlk0_m/_f (S4 data2.cpk data/rpg/1cmnbod1r.xfbin; ≠ Revolution-Datei) umgebunden.
  Probe: 64 Erwachsene, Gehen 11 Rev-wlk0, 2 S4-wlk0 (2hnt, 2sik), 44 S4-1cmnwlk0_m, 7 _f; weiter aus: 2jug, 3hsm, 4muu.
  motion["cmn"] jetzt auch bei umgebundenem Gehen (Lade-Skript lädt 1cmnbod1).
- Hinweis Bau: build_hub.py schreibt dll/nh_shop_col.h – während des Baus nichts in dll/ kompilieren (1. Lauf brach mit
  Errno 22 ab, build_hub_v79_fail1.log).
- Backups: dll/ninjaheroes_v79pre.c.bak, tests/test_ablauf_v79pre.c.bak, tests/test_items_v79pre.c.bak, tests/test_ning_v79pre.c.bak (rückgerechnet: nur 255 → -1),
  tools/adult_motion_v79pre.py.bak, build_hub_v79pre.py.bak, build/common_v79pre.cpk.bak, dll/nh_*_gen_v79pre.h.bak,
  NOTIZEN_v79pre.md.bak.
- **v79a eingespielt (nur DLL, 2026-12-13)**: Nutzer „keine Veränderung“ – v79 war noch nicht installiert (Spiel hatte
  v78-DLL 07aea951). DLL aus Kopie im Scratchpad gebaut (Hub-Bau läuft, dll/ nicht anfassen), Warnungen keine,
  direkt ins Spiel kopiert: md5 a8e3bc8b, Backup XInput9_1_0_v78.dll.bak. Enthält alle DLL-Fixes, noch alte
  Tempo-Tabellen/common.cpk (passen zusammen). Erwachsenen-Gehen erst nach build_hub + install.py.
- **v79 komplett installiert**: build_hub_v79.log EXIT 0 (20:24–21:24), common.cpk 204830720 Byte; nh_motion_gen.h z. B.
  2itc run 7.91 / walk 1.46 (v78 10.56 / 5.15), 2guy 7.40 / 1.55. DLL md5 2a679c88, build_log_v79.txt leer, alle 6 Tests OK,
  install_log_v79.txt „fertig: normal“. Backup dll/XInput9_1_0_v78.dll.bak. **Spieltest offen.**

## v80 – Absturz Online Profil, Erwachsenen-Tempo, Anpassungen im Kampf
Nutzer nach Test v79: „Ist gecrasht. Lauf geschwindigkeit für erwachsene auf 25% Erhöhen und animation um 20% Senken.
Ansonsten ,,Anpassung" weiter machen da das nicht funktioniert“.
- **Absturz 21:53 exe+0x7c4313** (Windows-Ereignis APPCRASH): Online-Profil-Karte, Kartenaufbau 0x7c4270 (aus 0x7c04b0 nach
  SetCard1PMessage „Meistgespielt“). Je Platz 0xb31950([[0x21d7490]+0x20], u16-Kennung aus [karte+0xa8]) → 12-Byte-Liste
  [tbl+0x208..+0x210], Schlüssel +8; NULL bei unbekannter Kennung, Ergebnis wird +4/+8 ohne Prüfung gelesen (Anzahl-Byte
  +0xa erst danach). Fix: Aufruf 0x7c430b über Sprungbrett auf nh_card_rec (Original; sonst erster Listeneintrag; sonst
  fester Ersatz Naruto/Kostüm 0), Log „Meistgespielt-Kennung … unbekannt“. Andere Aufrufer (0x628c33, 0x62f2e3) unverändert.
- **Erwachsene**: Tempo +25 %, Renn-Animation −20 %: tools/adult_motion.py RUN_SLOW 2.5 → 3.125 (Animation 0,8×),
  DLL FL_ADULT_GAIN = 1,3·1,25/0,8 = 2,03125 (Bewegung = nh_motion.run · Faktor → 1,25× von v79). Hub-Bau neu.
- **Anpassungen (Zubehör)**: Kampf hängt Zubehör in 0x950a10(kampf, Seite, Mitglied, Spieler) an: Nummer aus
  [kampf+0x131d10 + (Seite·3+Mitglied)·4] (−1 = keins; Offline-Zweig, online aus [0x21c29c0]+0x182ff8),
  Satz 0x225e1f8 + Figurindex(0x867a00)·0x78 + 8 + Nummer·0x1c (gespeicherte Anpassungen je Figur; <0 → +0x5c).
  [0x21d74c8] = dasselbe Kampf-Objekt. 0x950830(obj, Seite) setzt die 3 Nummern auf −1 (viele Aufrufer).
  Figurenwahl: Anpassungs-Schritt nach der Figur (Seite+0x428/+0x42c an, „SetEnableCustom“, Zeiger Seite+0x404);
  Bestätigen 0x749900(ui, seite, 0) → Seite+0x444[Anzahl−1] = +0x404; Abbrechen (…,1) → −1. 0x7560d0 baut daraus
  Platz+0x28 und schreibt die Liste +0x131d10 (0x7564a1). Team-Vorgaben 0x225b7f0 + i·0x1c0 (0x755c00).
  ccAccessoryManager [0x21d75f0]: 0x11e960 CreateAttachObjectForAccessory (Auswahl 0x7203d0, Kampf 0x950e9f),
  Dateien data/accessory/<name>.xfbin, Halter „<modell>bod1“.
  **Fehler**: unser Ninja Battle baut den Kampf selbst → Liste blieb −1. Fix: Vorschalthaken 0x950a10 (40 55 53 56 57,
  HOOK_PLAIN) nh_acc_attach: nur g_nb.pending == 3, Seite 0, Mitglied 0..2, gemerkter Platz passt → Nummer = Platz+0x28.
  Log „Ninja Battle: Anpassung Platz k (Figur) -> Nummer n (vorher m)“. Diagnose in tf_side_codes: „Anpassung Zeiger …
  je Mitglied …“ (zeigt, ob die Wahl ankommt). Alle bisher gespeicherten teamraw hatten +0x28 = −1 (keine gewählt).
  **Offen**: Zubehör an der Hub-Figur (eigene Szene; braucht Laden data/accessory + 0x11e960 auf das Hub-Modell) –
  erst, wenn der Test zeigt, dass die Nummer aus der Team-Formation ankommt.
- Tests: test_ablauf „v80 Meistgespielt abgesichert“, „v80 Anpassungen im Kampf“ (außerhalb Kampf/Gegnerseite/−1/
  falscher Platz → nichts). Kompiliert aus Kopie (scratchpad/dll80) während build_hub läuft.
- Backups: dll/ninjaheroes_v80pre.c.bak, tools/adult_motion_v80pre.py.bak, tests/test_ablauf_v80pre.c.bak,
  NOTIZEN_v80pre.md.bak, build/common_v80pre.cpk.bak, dll/nh_*_gen_v80pre.h.bak.
- **v80 komplett installiert**: build_hub_v80.log EXIT 0 (~22:00–23:05), data/patch/171/common.cpk 205109248 Byte;
  nh_motion_gen.h 2itc run 6.47 (v79 7.91, ×0,82), 2guy 6.02. DLL md5 5a9e73e1, build_log_v80.txt leer, alle 6 Tests OK,
  install_log_v80.txt „fertig: normal“. Backups dll/XInput9_1_0_v79.dll.bak und im Spielordner XInput9_1_0_v79.dll.bak.
  **Spieltest offen** (Online Profil ohne Absturz, Erwachsenen-Tempo, Log „Anpassung Zeiger …“ / „Anpassung Platz …“).

## v81 – Banner/Rang tiefer, Anpassung im Kampf korrigiert, Farbe + Zubehoer an der Hub-Figur
- Nutzer nach Test v80: „Banner und Rang minimal tiefer. Outfits und Farbe sowie Anpassung sind im Hub immer noch nicht sichtbar“.
- Online Profil: BH_BADGE_Y 196 -> 201, BH_RANK_Y2 195 -> 200 (5 px).
- Fehler v80: Anpassungs-Nummer steht in Platz+0x2c (0x7560d0 schreibt [r14+0x28] mit r14 = Platz+4), nicht +0x28.
  Log v80: „je Mitglied 0/-1/-1“, Kampf bekam -1. Jetzt TEAM_CUST 0x2c, TEAM_COLOR 0x08.
- Hub-Figur (hx_step, ab Bild 1 der Hub-Szene): Modellname aus Demo-Cast+0xd50 (0x5d3030 setzt ihn ueber 0x59ad20(Figur, Kostuem)).
  - Farbe f>0 (nur wenn Hub-Figur = Team-Anfuehrer mit gleichem Kostuem): data/spc/<modell>bod1_col<f+1>.xfbin laden (nur wenn 0x12a7a50 sie kennt),
    nach dem Laden Spieler+0xe68 = f und 0x5f5890([spieler+0x208], f).
  - Anpassung n: Satz 0x225e1f8 + 0x867a00(tbl,&figur,&kostuem)*0x78 + 8 + n*0x1c, Ganzzahlen 2..6 = Zubehoer-Kennungen;
    Name aus [0x21d75c0]+0x30..0x38 (Eintrag +0x38 == 0xb, +0x34 == Kennung, +0x48 Name) -> data/accessory/<name>.xfbin laden;
    wie 0x950a10: 0x14c0b0([0x21d75e0], figur, kostuem, "bod1"), je Zubehoer 0x11e960(mgr, 0x1294c00(0x9709330, datei),
    [[spieler+0x208]+0x20], name, "<modell>bod1", platz, 0, figur, 0), dann 0x11fc60(mgr, 0, figur).
  - Beim Verlassen / neuer Szene 0x11e3a0(mgr, 0, figur). Dateien bleiben bis zu anderer Auswahl geladen.
  - Log „Hub-Figur: …“ zeigt Modell, Farbe, Anpassung, Kennungen und Anzahl angehaengt.
- Kostuem: Log v80 zeigte nh_hub_2itc_5 (Modell 8itb). Das neue Log nennt das tatsaechlich benutzte Modell – falls falsch, dort weiter.
- Test test_ablauf „v81 Hub-Figur Farbe + Zubehoer“. Alle 6 Tests ok, build_log_v81.txt leer, DLL md5 0f18fcff.
- Backups: ninjaheroes_v81pre.c.bak, NOTIZEN_v81pre.md.bak, Spiel XInput9_1_0_v80.dll.bak. install.py „fertig: normal“. **Ungetestet im Spiel.**

## v82 (14.12.) – Wünsche nach Test v81
Nutzer: Track 79.mp3 im Online Profil; Farbe sichtbar, Zubehör nicht; Kamera hoch/runter; Chakra-Effekt beim Sprint;
Bewohner erst in der Nähe; Laden: zwei Menüs überlappen (Bild); Select nicht mehr ins Hauptmenü, sondern Siegerpose.
Rückfragen: Pose auf **Dreieck** (Select bleibt für den Open-Chat), **Kampf-Siegerpose**, Musik **Schleife, danach Hub-Musik**,
**Chakra-Sprint-Aura aus dem Kampf**. In INHALT „nach Test v81“.
- **Laden:** shop_cm4 lässt `all_top` (Menüleiste „Kaufen“) nach SetDesided stehen; die Kaufliste liegt auf derselben Ebene
  darunter. sh_cmn_top(0) blendet all_top aus (RVA_UI_SET visible), solange die Liste offen ist; sh_cmn_resume zeigt sie wieder.
- **Hub-Figur:** Log v81 zeigte Modell ''/Müll und „Anpassung -1“. [cast+0x70] ist ein ccCharacter (0x5cac80, 0x11b8 Byte:
  Figur +0xcc8, Kostüm +0xccc, Modell +0x208 = Klasse von 0x5f5890), kein ccPlayer. Kein Byte +0xe68 mehr (gibt es nur
  beim ccPlayer). Modellname wie 0x5cbfb0: 0x59ad20(Figur, Kostüm), Kostüm 0 = Hub-Code. Anpassung -1 im Log: in der
  Team-Formation war keine gewählt („Zeiger -1, je Mitglied -1/-1/-1“) → beim nächsten Test bewusst eine wählen.
- **Online-Profil-Musik:** build/snd/src/track79.mp3 → mp3wav → profil_bgm.wav (RMS −12,9 dBFS wie adv00, keine
  Anhebung) → VGAudioCli `-l 0-4837871` → profil_bgm.hca. bgm_hub.py: drittes Stück **BGM_nhprofil = Cue 219** (AWB-Id 2).
  Nur build/data/sound/Bgm/BGM.xfbin neu (python tools/bgm_hub.py), kein Hub-Neubau. DLL bgm_profil() bei Karte offen und
  nach dem Bearbeiten; zurück im Hub stoppt bgm_play 219 und startet adv00; bgm_stop stoppt auch 219.
- **Kamera:** g_fl.cam_pitch (−12..+45 Grad zur alten Lage 9,9 Grad), rechter Stick hoch = nach oben schauen, Tastatur R/F.
  Abstand bleibt (609 cm), bei 0 genau wie vorher. Laden-Kamera unverändert.
- **Chakra-Aura:** Connections spielt beim Chakra-Sprint effectprm 0xf5 = `1efc_charge_dash01` (1efcmn.xfbin, Anm-Schleife)
  am Knochen spine (0x23a09d; 0x1a2 charge_dash00 = Start-Stoß am Boden, ohne Schleife). Hub: Anm `nh_sprint_aura` bei
  Sprint-Zustand 3 anlegen, jedes Bild an spine (sonst +100 cm), Drehung Blick+90; aus bei Sprint-Ende/Menü/Verlassen.
- **Bewohner in der Nähe:** wk_step löscht Läufer weiter als 55 m (0x535540) und legt sie unter 45 m wieder an (0x534b50,
  Objekt = Anm = nh_walk_XX aus data/rpg/nh_mob_konoha.xfbin). Wege laufen weiter, Bodenhöhe nur für sichtbare. Log alle
  1800 Bilder „x von 30 in der Nähe sichtbar“.
- **Siegerpose:** `<code>win10` (ohne Schleife) → nach dessen Länge `win11` (Schleife); abwechselnd mit win20/win21.
  Liegen in `<code>bod1c.xfbin`, das das Hub-Skript schon lädt. Längen: tools/nh_win.py → dll/nh_win_gen.h (82 Figuren,
  2nrt ohne). Dreieck (0x8000) / T; Laufen, Menü oder Dreieck beenden. **Select/Backspace verlassen den Hub nicht mehr**
  (Hauptmenü über Startmenü → Select → Ja/Nein).
- Tests: test_ablauf (v81 Hub-Figur angepasst, Musik 219, Aura, Kamera-Neigung, Läufer-Nähe, Siegerpose + Select, Verlassen
  über Startmenü), test_shop (Menüleiste aus/an). Alle 6 ok, build_log_v82.txt leer, DLL md5 940a47fb.
- Backups: ninjaheroes_v82pre.c.bak, test_ablauf_v82pre.c.bak, test_shop_v82pre.c.bak, bgm_hub_v82pre.py.bak,
  BGM_v82pre.xfbin.bak, INHALT_v81pre.md.bak, NOTIZEN_v82pre.md.bak, Spiel XInput9_1_0_v81.dll.bak + sound_v81.cpk.bak.
  install.py „fertig: normal“ (sound.cpk 314 210 304 Byte). **Ungetestet im Spiel.**

## v83 (14.12.) – Wünsche nach Test v82
Test v82 (Bild Sprint): Aura sitzt, aber zu stark; Bewohner ploppen auf; kein Zubehör; Pose soll Track 03 + „Suche Gegner“.
Rückfragen: ruhige Chakra-Aura, weiter weg erscheinen, Menü-Abbrechen-Ton, Schild wie das Namensschild. In INHALT.
- **Zubehör (Ursache):** Log v82 „3 von 3 angehängt“, trotzdem unsichtbar. Die Auswahl (0x950a10) setzt nach dem Anhängen
  [figur+0x208]+0x32e0 = Seite (0x950f44); das Modell holt sein Zubehör jedes Bild über 0x120a90(mgr, [+0x32e0], [+0x18])
  (0x5facca), ebenso Entfernen 0x11e3a0 im Modell-Abbau. Neue Modelle haben −1 (Ctor 0x5f27f2) → nichts gezeichnet.
  v83 setzt +0x32e0 = 0 (nur wenn der alte Wert −1..3 ist) und loggt +0x18 („Modell-Figur“, sollte = Figur sein; sonst
  „ANDERS als die Figur!“ → nächster Ansatz: Schlüssel der Modell-Figur).
- **Aura:** 1efc_chakra01lb (1efcmn.xfbin, Schleife 80 Bilder, 6 Teile; nicht in effectprm – dort 0x20 = chakra01l) an den
  Füßen statt charge_dash01 an der Wirbelsäule.
- **Bewohner:** WK_NEAR 8000 / WK_FAR 9000 cm.
- **Pose-Musik:** build/snd/src/track03.mp3 → suche_bgm.wav (131,1 s, RMS −12,8 dBFS, keine Anhebung) → VGAudioCli
  `-l 0-6293999` → suche_bgm.hca; bgm_hub.py viertes Stück **BGM_nhsuche = Cue 220** (AWB-Id 3), BGM.xfbin 13 081 132 Byte.
  bgm_suche(1) bei Posenstart (Stopp + Cue 220), bgm_suche(0) beim Ende → wieder BGM_adv00 (nur wenn 220 lief).
- **Abbrechen-Ton:** RequestPlaySE_Cancel = 0x780460 → 0x934d40([0x21c8ca0], 0x14, 0, 0). Nur bei Ende durch Laufen/Dreieck
  (nicht beim Menü).
- **„Suche Gegner“:** dritte Kopie nh_namepl3.gfx (build_namepl_gfx.py, ABC unverändert, md5 wie nh_namepl), Lader lädt
  NP_PATH3. g_sp/sp_step in np_step: Schild anlegen beim ersten Posenstart, SetName("Suche Gegner"), jedes Bild Kopf-Knochen
  „head“ +20 cm (sonst Füße +175 cm) projizieren, 34 px darüber, Set3Line(x, y, halbe Breite, 1). Deckkraft über die
  Flash-Eigenschaft alpha (RVA_UI_SET): ein in 0,25 s, aus in 0,5 s; bei 0 aus dem Bild. np_free gibt es mit frei.
- Tests: test_ablauf (Modell-Attrappe 0x3400 Byte, +0x32e0 −1 → 0; Pose: Cue 220/217, Ton 1×/2×, Schild an/aus,
  Ausblenden 0,1 s → 0,80; Musikzähler beim Verlassen +4). Alle 6 ok, build_log_v83.txt leer, DLL md5 945566d5.
- Backups: ninjaheroes_v83pre.c.bak, test_ablauf_v83pre.c.bak, bgm_hub_v83pre.py.bak, BGM_v83pre.xfbin.bak,
  build_namepl_gfx_v83pre.py.bak, install_v83pre.py.bak, INHALT_v83pre.md.bak, NOTIZEN_v83pre.md.bak, Spiel
  XInput9_1_0_v82.dll.bak + sound_v82.cpk.bak. install.py „fertig: normal“. **Ungetestet im Spiel.**

## v84 (14.12.) – Fehler nach Test v83
- **Zubehör (2. Ursache):** Log v83 „Modell-Figur 0“. Szenen per ccCreateCastByChunk haben im Modell [+0x208]+0x18 = 0
  (und ccCharacter +0xcc8 = 0); der Abruf 0x120a90(mgr, [+0x32e0], [+0x18]) suchte unter (0, 0). v84 trägt die Figur ein,
  wenn +0x18 == 0 (Log „-> Figur eingetragen“).
- **Farbe nach Neustart:** hx_step lief beim ersten Hub-Bild vor inv_load → Team leer → „nicht der Team-Anführer“.
  hx_step ruft jetzt inv_load(). Außerdem verdoppelte inv_save die teamraw.-Zeilen (Filter nur „team.“) → Filter „team“.
- **Online Profil Rang:** Karte liest KP aus [karte+0xa8]+0x60 (0x62f200, offline 0), Rang über 0x845bd0 (NetRankParam,
  gleich NB_RANK_KP; 0x7c0f0e / 0x7c0653). op_card_kp schreibt g_kp nach OPEN und vor jedem vt[6]-Update.
  Unschärfe der Figur: vermutlich native Karten-Ansicht (X = Anzeige wechseln) – beim Nutzer nachgefragt.
- **Aura** +50 cm (FL_AURA_LIFT). **Schild** pulsiert nach dem Einblenden cos-förmig 0,15..1 (1,6 s). **Track 03** +6 dB
  mit Spitzenbegrenzer (−0,54 dBFS, 2 ms/60 ms) → RMS −12,8 → −10,0 dBFS (Stück war schon voll ausgesteuert);
  BGM.xfbin neu (Backups suche_bgm_v83.wav/.hca.bak).
- Startmenü Punkt 5 heißt „Ausrüstung“ (Hilfe „Rüste deine Ninjas mit Ausrüstung aus.“), noch ohne Funktion.
- Tests: Text, Puls 0,15..1, Karte KP, Modell-Figur 0 → 25. Alle 6 ok, build_log_v84 leer, DLL md5 b912a4b4.
- Backups: ninjaheroes_v84pre.c.bak, INHALT_v84pre, NOTIZEN_v84pre, Spiel XInput9_1_0_v83.dll.bak, sound_v83.cpk.bak,
  ninjaheroes_save_v83.txt.bak. install „fertig: normal“. **Ungetestet im Spiel.**

## v85 (14.12.) – Wünsche nach Test v84
- **Zubehör verschwindet** (Log v84: „3 von 3 angehängt“, Nutzer sah es kurz): Ursache offen → Wächter hx_watch
  (Zustand 3 nach dem Anhängen): jedes Bild Modell-Seite +0x32e0, Modell-Figur +0x18 und Zahl der Zubehör-Objekte
  +0x32d8 lesen; verstellte Felder zurücksetzen (Log „… zurueck“), Zahl >0 → 0 oder anderes Modell → abnehmen + neu
  anhängen (höchstens 10×, Log „Zubehoer verschwunden - haenge neu an“). Log bei Bild 1/30/120/600 und jeder Änderung.
  **Im nächsten Log nachsehen**, welches Feld sich ändert.
- **Pose-Leuchten:** pose_glow = gleiche Storm-4-Aura wie die Herausforderer (3efadv_aura_v_eff00, Objekte
  nh_pose_aura0..3) an Unterarmen/Oberschenkeln (Knochen, sonst NB_FX_FB in Blickrichtung), solange g_pose.st; aus bei
  Menü, Hub-Ende, neuer Szene; nur in Konoha (3efadv lädt der Laden nicht).
- **Beute „Erhalten!“ nebeneinander:** m_str = „Erhalten!“; loot_layout misst 30 Bilder lang txt_mtr.GetTextFieldWidth
  und setzt per Skript-x: mc_item_txt x 86, dmy_icon_mtr + mc_eff x = 86 + Breite + 50 (cutin_get Bild 11: Hintergrund ab
  x 0, Breite Text + 300; nativ Bild 126, Text 170). Skript-x hält Scaleform gegen die Zeitstrahl-Bewegung (AcceptAnimMoves)
  – **im Spiel prüfen**.
- **Reise-NPC (Konoha-Wache):** Anm-Objekt nh_travel = Anm nh_mob_033 (Storm-4-Konoha-Chunin dkcn01, ktnn01bod1,
  xmennut14) aus nh_mob_konoha.xfbin bei (-4, -833, 11), Blick +y, Revolution-Sprechblase nh_travel_icon darüber.
  A in 220 cm + Blickwinkel → einander zuwenden → Ja/Nein nh_tv_ask „Möchtest du reisen?“ → Ja: Sprechfenster
  nh_tv_soon (Name „Konoha-Wache“) „Reisen ist bald möglich. Komm später wieder!“. Kollision wie Herausforderer.
  Achtung: nh_mob_033 hängt an der Bewohner-Auswahl in tools/mob_crowd.py (KEEP_EVERY) – bei Änderungen prüfen.
- Log v84: Ende „ABSTURZ exe+f86129“ = bekannt Alt+F4 (v75e). „Set3Line OHNE ANTWORT“ bei allen Schildern im Spiel
  (Test ok) – Schilder waren laut Nutzer sichtbar; Rückgabe beobachten.
- Tests: test_ablauf (Wächter inkl. Grenze 10, Pose-Leuchten an/aus, Beute-Lage, Wache Ja/Nein/Sprechfenster/Kollision).
  Alle 6 ok, build_log_v85.txt leer, DLL md5 ff39082b.
- Backups: ninjaheroes_v85pre.c.bak, test_ablauf_v85pre.c.bak, NOTIZEN_v85pre, INHALT_v85pre, dll/XInput9_1_0_v84.dll.bak,
  Spiel XInput9_1_0_v84.dll.bak + ninjaheroes_save_v84.txt.bak, Log log_v84_test.txt. install „fertig: normal“.
  **Ungetestet im Spiel.** Danach: Ausrüstung + Shop (Beute-Kunais; Effekte/Preise noch klären).

## v85b (14.12.) – Absturz nach Test v85
- Log v85: ABSTURZ exe+72c906 beim 2. Beute-Item (Bombenkugel), im nativen RequestPlayEff (0x7757d1) → unser loot_eff →
  0x72c850 (Eigenschaft setzen). 0x72c850 holt das Objekt mit GetVariable 0xea5d40 und liest [Wert+0x10] ohne Prüfung →
  Objekt fehlte → Lesefehler bei 0. Fix: cut_has/cut_need (Film per ui_movie + GetVariable, nur bei Objekt) vor jedem
  Zugriff in loot_eff, loot_text (sonst nächstes Bild nochmal) und loot_layout. Breite < 40 px zählt nicht (Log: 2. Messung
  „Breite 4“ → Bild sprang auf x 140).
- Zubehör (Log v85): Felder blieben richtig (Seite 0, Figur 47), aber Modell +0x32d8 = 0 vom ersten Bild an → der Wächter
  sah nie eine Änderung. Befund 0x5fa800: +0x32d0/+0x32d8 sind modell-eigene Teile; das Manager-Zubehör aktualisiert
  0x120a90(mgr, [+0x32e0], [+0x18]) nur bei [+0x30ec] != 0 (Ctor 0x5f2644 setzt 1; Kampf schaltet über 0x99a3d0/0x11dd40 /
  0x11f830); danach jedes Bild 0x11fa90(mgr, Seite, Figur). Nächster Schritt: +0x30ec loggen, 0x120a90/0x11fa90 genauer.
- Tests ok (Einblendung fehlt → kein Zugriff), build_log_v85b leer, DLL md5 b2ec3f9b. Backups ninjaheroes_v85b_pre.c.bak,
  test_ablauf_v85b_pre.c.bak, dll/XInput9_1_0_v85.dll.bak, Spiel XInput9_1_0_v85.dll.bak + ninjaheroes_save_v85.txt.bak,
  log_v85_test.txt. install „fertig: normal“. **Ungetestet im Spiel.**

## v86 (14.12.) – Zubehör: Verwalter statt Modellfeld, fremdes ClearAccesory abfangen
- Verwalter [0x21d75f0]: std::map Seite (Objekt mgr+0x20, Kopf [mgr+0x38], Schlüssel Knoten+0x20) → innere map Figur
  (Kopf [Knoten+0x40]) → Knoten [+0x40] = 11 Plätze Zubehör-Modelle (je +0xe0/+0xe4/+0xe8 Sichtbarkeit; 0x120a90 setzt
  +0xe0/+0xe4 abhängig vom Kampf-Spieler 0xad8880(Seite), 0x5fa780 zeichnet nur bei +0xe4 && +0xe8).
- Schlüssel ist (Seite, Figur-Nr.) – NICHT das Modell. ClearAccesory 0x11e3a0 (16 Aufrufer, u. a. Modell-Abbau
  0x5f3965/0x5fa308 mit Seite/Figur des abgebauten Modells, 0x647a89 ccCharacter) löscht alles unter dem Schlüssel →
  Verdacht: anderes Modell/Herausforderer mit gleicher Figur löscht unser Zubehör.
- DLL: Haken 0x11e3a0 (HOOK_SKIP, Prolog 48 89 5c 24 20): während Zustand 3, angehängt, nicht beim Verlassen, Hub-Figur
  lief < 250 ms und Modell unverändert → fremde Aufrufe für (0, unsere Figur) überspringen; Log mit exe+Aufrufer
  („UEBERSPRUNGEN“ bzw. „nicht unseres“). Wächter zählt jetzt die Plätze im Verwalter + Merker e0/e4/e8 (3 Bit je Platz),
  Log bei jeder Änderung, Bild 1/30/120/600 und alle 3600 Bilder mit Zahl abgefangener Löschungen.
- **Im nächsten Log prüfen:** „ClearAccesory … von exe+…“ (wer löscht), „Merker … -> …“ (wird versteckt statt gelöscht?).
- Tests ok (Baum-Attrappe, Haken: fremd/anderer Schlüssel/DLL/Verlassen/Abbau/alt), build_log_v86 leer, DLL md5 935c7fbe.
  Backups test_ablauf_v86pre.c.bak, dll/XInput9_1_0_v85b.dll.bak, Spiel XInput9_1_0_v85b.dll.bak +
  ninjaheroes_save_v85b.txt.bak. install „fertig: normal“. **Ungetestet im Spiel.**

## Launcher 1.0 (14.12.) – Updates über GitHub Releases
- Quelle `launcher/` (nh_core.py Kern, nh_dev.py Hochladen, nh_launcher.py Fenster, vendor/ = cpk_patch/cc2crypt/cpk_list).
  Bauen: `launcher/.venv/Scripts/python.exe -m PyInstaller --noconfirm --clean --onefile --windowed --name "Ninja Heroes Launcher" --paths vendor --hidden-import nh_dev --hidden-import cpk_patch --distpath dist --workpath build --specpath build nh_launcher.py` (in launcher/). EXE liegt auf dem Desktop.
- Update = GitHub-Release: Anlage manifest.json + je Datei c_<sha16>. Inhaltsliste kommt aus install.py (main("normal") mit
  Attrappen, schreibt nichts) → install.py bleibt einzige Quelle. Unveränderte Dateien werden nicht neu hochgeladen
  (URL aus dem vorigen Manifest). Release erst Entwurf, nach allen Anlagen veröffentlicht.
- Spieler: Prüfen (schnell über state.json + Größen, sonst Inhalt lesen aus den CPKs), nur abweichende Dateien laden
  (SHA256 geprüft), Archive aus <archiv>.orig neu bauen, lose Originale einmalig nach `<Spiel>/ninjaheroes_launcher/orig`.
  Mod aus = .orig/Originale zurück, neue Dateien löschen; Mod an = aus Cache (offline). Spiel läuft → blockiert.
  Start über steam://rungameid/1020790. Neuer Launcher im Manifest → Selbst-Update per .cmd.
- Entwickler: Strg+Umschalt+E (Projektordner, Repo name/repo, Schlüssel per Windows-DPAPI, Version aus NOTIZEN).
  „Spiel als installiert übernehmen“ für den Entwickler-PC (Originale aus original/). Auf diesem PC schon erledigt (v86).
- Tests: tests/test_launcher.py (40 Prüfungen, JSON-Archiv- und GitHub-Attrappe) ok. Echt am Spiel: Mod aus (192 s)
  → alles Original, Mod an (200 s) → 0 Abweichungen, DLL md5 935c7fbe. `--selftest` der EXE: 40 Dateien, 0 Abweichung.
- Fehler gefunden+behoben: tasklist-Ausgabe (OEM-Codepage, Umlaute) → Bytes vergleichen.
- **Offen:** GitHub-Repo (öffentlich) + Schlüssel vom Nutzer; dann core.DEFAULT_REPO eintragen und EXE neu bauen,
  damit Spieler-Launcher das Repo kennen. Design später. Mehrspieler über Steam = eigenes Vorhaben.
- **Design (14.12., Launcher 1.0):** nh_ui.py: randloses 1280×720-Fenster (auf kleinen Bildschirmen kleiner), Taskleisten-Eintrag
  über WS_EX_APPWINDOW. Hintergrund: 4 echte Titel-Keyarts aus data3.cpk (gametitle_e3/je/brt1_I11/brt2_I1D), Überblendung
  alle 10 s; Blitze (gametitle_brt1 I14/I17) + Aufhellung alle 5–11 s; Menü = goldene Connections-Leiste modesel_IA +
  oranger Pfeil modesel_I5 (gedreht); Logo tex_final. Assets: `launcher/make_assets.py` (liest *.orig). PyInstaller mit
  `--icon <abs>/assets/nh.ico --add-data "<abs>/assets;assets"` (Windows-Pfade, sonst „Unable to find“).
- Musik: assets/bgm.mp3 (Nutzer, „04. Game Installation“), Endlosschleife, Einblenden, ♫ an/aus, beim Spielstart
  Ausblenden. MCI-mpegvideo ging hier nicht (Fehler 277) → Rückfall: einmal per mp3wav.exe (Media Foundation) nach
  %LOCALAPPDATA%/NinjaHeroesLauncher/bgm.wav, Wiedergabe als waveaudio, Lautstärke waveOutSetVolume. Getestet: spielt.

### Launcher: Töne, Schrift, Ladebildschirm (14.12.)
- Menü-Töne: `launcher/make_sounds.py` holt aus sound.cpk(.orig) `data/sound/Se/common.xfbin` (ACB, AWB eingebettet) die Cues
  S_menu_modeSlct (Cursor → se_move), S_menu_modeFix (Bestätigen → se_ok), S_menu_cancel, S_menu_window (Einstellungen),
  S_menu_err (Fehlermeldung), S_menu_slct, S_menu_fix (Knöpfe in Fenstern). HCA → WAV mit VGAudioCli. Abspielen per winsound async
  (läuft neben der BGM-MCI). Pfeil hoch/runter + Enter steuern das Menü wie im Spiel.
- Schrift: `make_font.py` → assets/nh_font.ttf ("NH Storm", FOT-Matisse ProN EB aus font.gfx). OS/2- + Windows-Namen nötig,
  sonst nimmt GDI (AddFontResourceExW FR_PRIVATE) sie nicht an. Gilt für Knöpfe (Pillow), Statuszeilen und Einstellungs-/Entwicklerfenster.
- Ladebildschirm (load_cmn): Hintergrund load_cmn_I5, ziehender Nebel xcmn_eff_fog1_I1 (4 Schwaden), goldene Ziffern num_l_I3
  (Atlas-Zeilen 0/1 = 51346 / 27890), Prozent load_cmn_I6, dunkle Pinselleiste load_contents_I1. Erscheint bei langen Arbeiten
  (Installieren, Prüfen, Mod aus, Hochladen, Launcher-Update) mit Überblendung, zeigt Prozent + Datei.

## v87 (14.12.) – Test v86: „Erhalten!“ + Item-Bild unsichtbar; Launcher-Navigationston
- Ursache: cutin_get Sprite 11 (all_cutin_get) blendet mc_item_txt (Tiefe 4) und dmy_icon_mtr (Tiefe 6) per
  Farbtransformation ein/aus: Alpha Text Bild1..14 = 0,0,.25,.5,.75,1,1,1,1,.8,.6,.4,.2,0 (Bild ab Bild 1 = 1), x-Versatz
  0,-10,-7.5,-5,-2.5,0,0,0,0,-4,-8,-12,-16,-20 (Ruhe: Text 170, Bild 126). v85 setzte x per Skript → Scaleform hält danach
  auch Alpha fest (Stand Bild 1 = 0) → unsichtbar. Fix loot_layout: Breite wie bisher 30 Bilder messen, danach jedes Bild
  all_cutin_get.currentFrame lesen (cut_num über GetVariable 0xea5d40, erst _currentframe, dann currentFrame) und x + alpha
  für Text/Bild selbst setzen (Text ab 86, Bild 86 + Breite + 50). Log „Beute-Anzeige Bild 1/6/14 …“.
- Log v86 (log_v86_test.txt): Zubehör im 2. Hub-Besuch „3 Zubehoer im Verwalter“ (1. Besuch 0); Ende ABSTURZ exe+f86129
  = bekanntes Alt+F4.
- Launcher: Navigationston war S_menu_modeSlct (Nutzer: falsch) → S_menu_slct (CCD_SE_ID_MENU_SELECT 23). EXE-Befund:
  RequestPlaySE_Select = 0x7803e0 → 0x934d40(id 0x10), Cancel 0x780460 id 0x14, Fix 0x780390 (id aus Argument); 0x9354c0:
  Bank = id>>12, Cue = id&0xfff – Bank 0 ist nicht common.acb (dort 16 = S_menu_cancel), Quelle noch offen.
  Alternativen zum Anhören im Scratchpad se_auswahl/.
- Tests alle 6 ok, build_log_v87 leer, DLL md5 77ccd381. Backups ninjaheroes_v87pre.c.bak, test_ablauf_v87pre.c.bak,
  dll/XInput9_1_0_v86.dll.bak, Spiel XInput9_1_0_v86.dll.bak + ninjaheroes_save_v86.txt.bak. install „fertig: normal“.
  **Ungetestet im Spiel.**
- Online-Hub (Wunsch 14.12.): EXE hat native Einladungen (ccSceneNetworkBattleInvited, ccSystemDialogInvited,
  GameLobbyJoinRequested, ccNetPlayerMatchLobbyState_New) und „ccRequstAdvVirtualLobby“ – Grundlage für echten Kampf.

## v88 – Online-Hub Schritt 1: andere Spieler im Hub sehen (14.12.2026)
Neu: `dll/nh_online.h` (eingebunden vor `np_step`). Nur Steam (flache API aus steam_api64.dll, Abfrage statt Rückrufe).
- **Server = Steam-Lobby**, max. 100 Spieler. Suche: zuerst Steam-Freund mit Rich Presence `nh_hub` → dessen Lobby;
  sonst Lobby-Liste (`nh_hub` = "1", weltweit) → die vollste mit Platz; sonst neue öffentliche Lobby (`nh_hub=1`, `nh_srv=1`).
  Beitritt abgelehnt → 10 s warten, diese Lobby meiden. Steam fehlt → alle 10 s neu versuchen (Log höchstens 3×).
- Bleibt in der Lobby, solange die Hub-Szene läuft (auch im Laden: Gebiet 255 = „nicht zeigen“). Hub-Ende → Lobby verlassen.
- Daten: ISteamNetworkingMessages Kanal 4711, alle 6 Bilder (10/s) unzuverlässig an jedes Mitglied, 36 Byte `OpPos`
  (Gebiet, Bewegung 0–3, Pose + Variante, Rang, Figur, Kostüm, x/y/z/Blick, KP, Folge-Nr.; ältere Folge-Nr. verworfen).
- Anzeige (nur in Konoha, nur wenn die eigene Hub-Figur steht): Darsteller `nhop<NN>`, gleiche Dateien wie die eigene
  Hub-Figur (Kostüm-Modell, Stehen, Gehen, Rennen, Sprint, bod1c-Pose), höchstens 3 laden gleichzeitig.
  Weich nachziehen (25 %/Bild, > 8 m springen). Pose → winX0, danach winX1 + Revolution-Blase über dem Kopf.
  6 s ohne Daten / anderes Gebiet → Figur weg und Dateien entladen, außer sie werden noch gebraucht (eigene Figur,
  Herausforderer, andere Online-Spieler). Herausforderer nehmen keine Figur, die ein Online-Spieler zeigt.
- Namensschilder: 16 eigene Filme `xcmn_subtitle/nh_nameop00..15.gfx` (Kopien von nh_namepl, build_namepl_gfx.py,
  install.py NP_GFX), an die 16 nächsten Spieler innerhalb NP_FAR; Steam-Name; bei Pose unter der Blase.
- Log-Zeilen beginnen mit „Online:“.
- Test: tests/test_ablauf.c Abschnitt 20 mit nachgebautem Steam (anlegen, Liste, Ablehnung, Freund zuerst, Senden,
  Empfangen, Laden/Anlegen/Bewegen/Pose/Szenenwechsel/Zeitüberschreitung/Verlassen, unbekannte Figur).
- Noch nicht: Herausforderungs-Fenster beider Seiten, echter PvP-Kampf (Team-Formation, Lohn ×3), mehrere Server.
- Backups: dll/ninjaheroes_v88pre.c.bak, tests/test_ablauf_v88pre.c.bak, install_v88pre.py.bak,
  build_namepl_gfx_v88pre.py.bak; Spiel: XInput9_1_0_v87.dll.bak. DLL md5 b2e60d0d…

## Launcher: Offline-Paket (14.12.2026)
- Ordner `Ninja Heroes Paket` (manifest.json + Dateien <sha256>) neben der Launcher-EXE hat Vorrang vor GitHub
  (`nh_core.offline_dir/load_offline_manifest`, `fetch_latest_manifest(repo, offline=True)`; Hochladen nutzt offline=False).
  Aus dem Paket wird nie der Launcher getauscht. Bauen: `nh_dev.build_offline(projekt, ziel, version)`.
- Desktop: `Ninja Heroes Launcher v88.zip` (285 MB: EXE + Paket v88 mit 56 Einträgen + LIESMICH.txt) für den zweiten PC.
  Paket gegen das installierte Spiel geprüft: 0 Abweichungen. Test: tests/test_launcher.py (Offline-Teil).
- Backups: launcher/nh_core_v2.py.bak, nh_launcher_v2.py.bak, nh_dev_v2.py.bak, tests/test_launcher_v2.py.bak.

## v89 (14.12.) – Test v88: Beute-Bild zu weit rechts, „Erhalten!“ unsichtbar, Zubehör/Farbe
- Log v88 (log_v88_test.txt): Textbreite 276 → Bild x 412; Text trotz Alpha 1 unsichtbar. Seit v85 (Skript-x auf
  mc_item_txt) war der Text weg, v84 zeigte ihn. Fix: mc_item_txt nie mehr per Skript anfassen (Zeitstrahl, Ruhelage 170);
  nur dmy_icon_mtr + mc_eff bei 170 + Breite + 50 (+ Zeitstrahl-Versatz), Bild-Alpha laut Datei (Bild 1/2 = 0).
  cutin_get Sprite 11: Text/Bild-Farbtransformation nur Multiplikator (kein Add). Diagnose-Log je Beute Bild 1/6/14:
  Text x/Alpha/sichtbar (txt_mtr.visible), mc_bg.width.
- Zubehör im Hub fehlte nach Spielstart und nach dem Kampf („3 von 3 angehaengt“, Verwalter −1 → 0); klappte nur, wenn
  wir vorher selbst ClearAccesory gemacht hatten. Fix: vor dem Anhängen alten Eintrag (Seite 0, Figur) entfernen;
  Wächter: Bild 3 noch 0 → neu anhängen. Kampf (nh_acc_attach): ebenso alten Eintrag vor dem Anhängen entfernen.
- Farbe: Team-Formation beginnt immer mit Grundfarbe → nach Neustart + Bestätigen war die Farbe 0 (Log v84: 1 → 0).
  Fix tf_after: gleiche Figur + Kostüm auf demselben Platz und Grundfarbe gemeldet → bisherige Farbe behalten
  (Grundfarbe wieder: andere Farbe/Figur wählen). Anpassung kam schon richtig (0).
- GitHub-Ordner: Desktop „Ninja Heroes GitHub“ (Quellcode ohne Spieldateien/Bau/Backups, Benutzername in Pfaden →
  DEIN_NAME, README, .gitignore, ANLEITUNG_GITHUB.md). DEFAULT_REPO in launcher/nh_core.py noch leer – Name vom Nutzer.
- Tests alle 6 ok (v89-Teile: Beute, Farbe behalten, alter Zubehör-Eintrag Hub/Kampf), build_log_v89 leer,
  DLL md5 e7dcb870. Backups ninjaheroes_v89pre.c.bak, test_ablauf_v89pre.c.bak, Spiel XInput9_1_0_v88.dll.bak +
  ninjaheroes_save_v88.txt.bak. install „fertig: normal“.
