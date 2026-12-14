# Ninja Heroes – Inhaltsliste (Entscheidungen vom 2026-11-29)

## Grundsätze
| Thema | Entscheidung |
|---|---|
| Logo „Ninja Heroes“ | aus nativen Logo-Buchstaben, **bunt gemischt** (Originalfarben, nicht umgefärbt) |
| Speicherort Level/Rang | **erst lokal** (eigene Datei, getrennt vom Connections-Spielstand), später eigener Server |
| Online-Status | wird gelesen; Server-Anbindung folgt später |
| Level | pro Charakter, **1–130** (wie im Spiel), eigenes System – das normale Connections-Level bleibt unangetastet |
| Rang | **Spieler-Rang**, kombiniert: Ninja-Rang als Titel (Akademie-Schüler → Ge-Nin → Chu-Nin → Tokubetsu-Jo-Nin → Jo-Nin → ANBU → Kage) + Missionsrang D–S als Unterstufe |
| EP-Quellen | Kämpfe in der Welt, Missionen/Aufträge, Online-Kämpfe, Training/Sammeln |
| Level-Anzeige | Charakterauswahl, in der Welt (HUD), Menü „Charakter wechseln“, nach dem Kampf |
| Erste Charakterauswahl | nur Kinder-Charaktere (Bild 1); Erwachsene **und Haku + Zabuza ganz ausgeblendet** |
| Musik in der Welt | Storm-4-Abenteuer-Musik |
| Charakter wechseln in der Welt | ja, über das Menü „Charakter wechseln“ (nur freigeschaltete) |
| Kämpfe gegen Gegner | Wechsel in einen normalen Connections-Kampf, danach zurück in die Welt |
| Speichern | automatisch (Gebietswechsel, nach Kämpfen) |

## Abenteuerwelt (Storm 4) – DRIN ✅
**Dörfer**
- ✅ Konoha-Gakure (Storm 4)
- ✅ Suna-Gakure
- ✅ Kumo-Gakure

**Gebiete**
- ✅ Feuer-Reich (Wald um Konoha, Trainingsplatz, großer Wald)
- ✅ Wind-Reich (Wüste, Wald der toten Riesenbäume, Übergang Wald → Wüste)
- ✅ Blitz-Reich (Wüste mit Felsen, großer Wald, Wolkenschlucht)
- ✅ Eisen-Reich (Gipfel-Halle, Steinbrücke, Schneefelder)
- ✅ Schildkröteninsel (Wasserfall der Wahrheit, Ruinen, Inselwald, Unterkünfte)
- ✅ Stalaktitenhöhle
- ✅ Innenräume (Ho-Kage-/Rai-Kage-Büro, Kaze-Kage-Dach, Narutos Zimmer)
- ✅ Weltkarte / Schnellreise

**Läden & Einrichtungen**
- ✅ Werkzeugläden (Werkzeug + Spezialwerkzeug)
- ✅ Essen (Ichiraku, Imbisse in Suna/Kumo, Süßwarenladen)
- ✅ Lotterie
- ✅ Auftragsagentur (Missionen)

**Personen**
- ✅ NPCs aus Storm 4 an ihren Storm-4-Plätzen (Konoha: 136 Dorfbewohner mit Steh-/Sprech-Animationen – eingebaut 2026-12-06;
  Tiere, Gegenstände und Story-Figuren noch nicht)
- ✅ NPC-Gespräche
- ✅ Begleiter
- ✅ Navi-Figur

**Aufgaben & Kämpfe**
- ✅ Nebenquests
- ✅ Gegner in der Welt (Kämpfe/Bosse unterwegs)
- ✅ Kampffestival

**Sammeln**
- ✅ Materialien / Items
- ✅ Ninja-Infokarten

**Systeme**
- ✅ Minikarte + Ortsnamen-Einblendung
- ✅ Kostüme / Accessoires
- ✅ Spitznamen / Titel

## NICHT drin ❌ (du hast Nein gesagt)
- ❌ Konoha (Road to Boruto) mit Uzumaki-Herrenhaus / Borutos Zimmer
- ❌ Storm-4-Story-Sequenzen und -Ereignisse
- ❌ Quiz / plötzliche Ereignisse
- ❌ Erinnerungen (Erinnerungs-Sammlung)
- ❌ Figuren (Sammelfiguren)
- ❌ Tutorial-Buch
- ❌ Kämpfe direkt in der Welt (stattdessen Connections-Duell)
- ❌ Speicherpunkte / manuelles Speichern (stattdessen automatisch)
- ❌ Logo grün eingefärbt (stattdessen bunt gemischt)

## Reihenfolge der Umsetzung
1. Logo „Ninja Heroes“ (native Buchstaben, bunt)
2. Ninja-Heroes-Speicherdatei (lokal): Level 1–130 pro Charakter, Spieler-Rang – alle starten auf Level 1
3. Erste Charakterauswahl: nur Kinder (ohne Haku/Zabuza), Level-Anzeige
4. Abenteuerwelt: Storm-4-Gebiete nach Connections portieren, gewählter Charakter läuft darin herum,
   danach die Systeme aus der Liste oben Schritt für Schritt

## Neue Wünsche nach Test v69 (2026-12-13)
- Ninja Battles: Herausforderer mit Hilfscharakteren nach Stärke (Rangstufe 4–7: einer, 8–10: zwei); Beute im Kampf
  je nach Gegnerstärke mehr; neben Ninja-Werkzeugen auch Kunais (Ninja-Schatz) im Kampf; Einblendung mit „Erhalten“.
- Hauptmenü „Ninjas“: alle Charaktere mit Anzahl Karten; ab 40 Karten „Erwachen“ → in Team-Formation wählbar.
- „Team-Formation“: Charaktere neu wählen, Hilfscharaktere, Anpassen (Customizen).
- „Erhöhen“: Bento zum Leveln (Level-System später).
- Kunais später im Anpassen gegen neue Items eintauschen (Items folgen später).
- Open-Chat unten links (Select öffnet ihn, Select führt nicht mehr ins Spiel-Hauptmenü): Sieges-Meldungen und eigene
  Nachrichten – erst lokal mit erfundenen NPC-Spielern, echter Mehrspieler-Teil mit dem späteren Server.
- Reihenfolge: Ninjas + Erwachen → Team-Formation → Open-Chat → Erhöhen.

## Neue Wünsche nach Test v81 (2026-12-14)
- Online Profil: beim Öffnen läuft „Track 79.mp3“ (Nutzer-Datei, Ausnahme wie Title BGM 02) in Schleife, danach wieder Hub-Musik.
- Hub-Figur: Zubehör der Anpassung sichtbar (Farbe geht schon).
- Kamera im Hub auch nach oben/unten schwenkbar.
- Sprinten mit Chakra im Hub: Chakra-Sprint-Aura aus dem Kampf, bis man aufhört zu sprinten.
- Herumlaufende Bewohner erst in der Nähe der Figur erzeugen (Leistung).
- Fehler: im Bandai-Warenhaus überlappen zwei Menüs (Kaufen-Fenster über der Liste).
- Dreieck im Hub: Hub-Figur macht ihre Kampf-Siegerpose. Select bleibt für den Open-Chat (führt nicht mehr ins Hauptmenü).


## Neue Wünsche nach Test v82 (2026-12-14)
- Chakra-Sprint-Aura zu stark → nur ein leichter blauer Effekt (Wahl: ruhige Chakra-Aura 1efc_chakra01lb).
- Bewohner ploppen auf → mit Übergang (Wahl: weiter weg erscheinen, 80 m an / 90 m weg).
- Zubehör der Anpassung an der Hub-Figur weiterhin unsichtbar (Fehler).
- Siegerpose (Dreieck): Track 03.mp3 (Nutzer) spielen und über dem Spieler „Suche Gegner“ (Wahl: wie das Namensschild);
  beim Loslaufen/Abbrechen Musik aus, Text weich ausblenden, dazu „Verlassen“-Ton (Wahl: Menü-Abbrechen-Ton).

## Neue Wünsche nach Test v83 (2026-12-14)
- Chakra-Aura gut, aber zu tief (halb im Boden). Zubehör weiter unsichtbar (WICHTIGSTES). Farbe nach Neustart weg.
- „Suche Gegner“ soll während der Suche ein- und ausblenden (pulsieren). Track 03 lauter.
- Online Profil: **Rang** falsch (Lehrling/KP 0); Figur manchmal unscharf.
- **„Erhöhen“ → „Ausrüstung“**: Anpassen mit den Connections-Zubehören (sichtbar an der Figur). Jedes Teil hat einen
  besonderen Effekt im Kampf. **Anfangs besitzt man keins**, man muss sie kaufen.
- **Neuer Hauptmenü-Punkt „Shop“**: Zubehöre mit Bronze-/Silber-/Gold-Kunais … kaufen; je stärker der Effekt, desto mehr
  Kunais. (Details zu Effekten, Preisen, Kunai-Arten noch zu klären.)

## Neue Wünsche nach Test v84 (2026-12-14)
- Zubehör kurz sichtbar, dann wieder weg (Fehler; v85 Wächter).
- Bei der Gegnersuche (Pose) soll die eigene Figur genau so leuchten wie die Herausforderer-NPCs.
- Beute im Kampf: „Erhalten!“ und das Item-Bild **nebeneinander** (links Text, rechts Bild; Wahl).
- Reise-NPC an der letzten Hub-Stelle (-4, -833): ansprechbar, „Möchtest du reisen?“ – Wahl: **Konoha-Wache**,
  **erst nur die Frage** (Ja → „kommt bald“); Reiseziele legt der Nutzer später fest.
- Shop-Währung = die **Beute-Kunais** aus dem Ninja Battle (Bronze < Silber < Gold < Platin).

## Wünsche 14.12.
- Launcher wie FF13 Lightning Returns mit Update-Funktion (Hochladen + alle Inhalte aktualisieren) – v1 gebaut, Design später.
- Mehrspieler über Steam-Server (keine privaten Server).

### Wunsch 14.12. – Online-Spieler im Hub
- Online-Spieler werden im Hub angezeigt, jeder mit seinem Spielernamen über dem Kopf (wie bei den NPCs).
- Drückt ein Spieler die Pose-Taste, erscheint über ihm das Symbol.
- Spricht ein anderer Spieler ihn an: beim Posierenden „(Spielername) fordert dich heraus“ – Annehmen / Ablehnen;
  beim Anfragenden „(Spielername) herausfordern?“ – Ja / Nein.
- Danach kämpfen die zwei echten Spieler wie im Online-Modus (Steam, keine eigenen Server).
- Entscheidungen 14.12.: alle Spieler mit Mod sichtbar (Steam-Freunde zuerst); bis 100 Spieler je Server (Steam-Lobby),
  später mehrere Server; Kampf mit dem Team aus der Team-Formation; Belohnung wie Ninja Battles ×3.
