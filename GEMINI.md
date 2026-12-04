# GEMINI.md: Übergabe für Antigravity / Gemini

Stand: 04.12.2026, Branch `eu-installer`. Erstellt von Claude.

## Ziel

Eine **RecompLauncher-Variante** der EU-Version (PAL) von Pilotwings 64:
Recompiled, damit auch andere spielen können, ohne dass Spieldaten oder
rekompilierter Spielcode weitergegeben werden. Der Spieler wählt seine eigene
EU-ROM, gebaut wird auf seinem Rechner. Linux/Steam Deck zuerst, Windows später.

## Regeln

- Antworten und Notizen auf Deutsch.
- Tokens sparen: nur betroffene Dateien lesen, vorhandene `eu/`-Skripte aufrufen
  statt neu schreiben, nach jedem Paket ein Commit und kurzer Stopp.
- Nie committen oder in Releases packen: ROMs, ELF, `RecompiledFuncs/`,
  `RecompiledPatches/`, `eu/work/`, fertige Builds mit Spielcode.
- EU-Änderungen bleiben unter `eu/`, damit US-Updates konfliktfrei bleiben
  (siehe `eu/README.md`).

## Erledigt (Paket 1)

| Was | Warum |
|---|---|
| `eu-splitscreen-poc`: Standard-Relay in `eu/src/online_host.cpp` auf `dismissed-carey.tun.ply.gg:35476`, Hinweis in `eu/server/README.md` | Wunsch des Projektinhabers: andere sollen ohne Konfiguration online spielen können. Der Fallback-Port 46464 für Eingaben ohne Port und der Serverport bleiben unverändert |
| Branch `eu-installer` von `eu-splitscreen-poc` angelegt | Basis mit Splitscreen und Online-Multiplayer |
| `eu-gfx-modern` gemergt | Grafik-Mods (Classic/Modern-Umschaltung, HD-Texturpakete) sollen enthalten sein |
| Konflikt in `eu/tools/launch_pw64.sh`: GFX-Version übernommen | Ergänzt den Mod-Sync; Kanal-Umschaltung bleibt erhalten |
| `main` gemergt | Damit kein Stand fehlt |

### Prüfstand

- `bash -n eu/tools/launch_pw64.sh` ohne Fehler.
- Alle `pw64_eu_adapt_file`-Aufrufe aus `eu/CMakeLists.txt` und
  `eu/cmake/gfx_modern.cmake` mit `cmake -P` nachgestellt: jeder Textanker wird
  gefunden (Frontend, Runtime und rekompilierter Code an).
- **Nicht gebaut und nicht gespielt.** In der Cloud-Umgebung gab es keine ROM.

## Als Nächstes

0. **Build-Test des Merges** (WSL2, Ubuntu 24.04):
   `bash eu/tools/build_linux_eu.sh ~/roms/pw64.eu.z64`
   EU-ROM SHA-1: `fa4e0a1941eea83e09ca00197569e2464d70ecb0`.
   Prüfen: Splitscreen, Online-Lobby, GFX-Umschaltung.
1. **Paket 2:** ein Programm mit `--prepare` (ROM prüfen, bauen, Fortschritt
   melden) und `--play`; `recomplauncher.json`; optionales Relay.
2. **Paket 3:** Linux/Deck-Paket mit Toolchain und Sysroot, als `.tar.gz` und
   AppImage; glibc höchstens 2.41.
3. **Paket 4:** Windows. Erst Machbarkeit prüfen, Entscheidung offen.

## Vorgaben von RecompLauncher

Quelle:
https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md
und https://recomplauncher.com/schema/recomplauncher.json

- Kein separater Installer: **ein** Programm baut bei Bedarf und startet das
  Spiel. Was der Spieler startet, ändert sich nach dem Bauen nicht. Deshalb wird
  kein neues AppImage erzeugt.
- `recomplauncher.json` oben ins Release-Zip bzw. ins AppDir.
- `prepare` läuft ohne Fenster und ohne Rückfragen; Ausgabe `progress 0.4 Text`;
  bei falscher Datei `wrong-input <id> <Grund>` und Exit-Code ungleich 0;
  mindestens stündlich eine Ausgabe.
- Nach jedem neuen Release läuft `prepare` erneut: eigene Build-Version merken
  und bei unverändertem Stand `progress 1 Already built` ausgeben.
- Nur in `{install}` und `{data}` (`RECOMPLAUNCHER_DATA`) schreiben.
- Keine Adminrechte. Unter Linux wird das AppImage entpackt, `APPIMAGE` ist
  nicht gesetzt.
- N64-Formate `.z64`, `.n64`, `.v64`, auch gezippt.

## Entscheidungen und offene Punkte

- **RecompFrontend** bleibt (Menüs, Tab `Online`, Eingabe für Spieler 2 hängt am
  Frontend-Zweig). Es hat laut `THIRD_PARTY_NOTICES.md` keine veröffentlichte
  Lizenz: nicht mitliefern, sondern in `prepare` auf dem festgelegten
  Submodul-Commit laden, nach Zustimmung (`prepare.options`). Die Lizenzfrage
  ist damit nicht geklärt.
- **Relay optional setzen:** Das Schema sieht kein freies Textfeld vor. Idee:
  optionaler Input mit Rolle `other` (`relay.txt`) plus Schalter
  `--relay host:port`, intern über `PW64_ONLINE_RELAY`. Im Spiel gibt es im Tab
  `Online` bereits ein Textfeld.
- **Gespeicherte Einstellungen** können den neuen Standard vermutlich
  überdecken (alter Wert `127.0.0.1:46464`). Noch prüfen.
- Die Relay-Adresse ist für jeden lesbar, der Repo oder Release sieht. Limits
  und Zugriffsschutz des Relays prüfen.
- **Datenordner:** Der Port nutzt unter Linux `$XDG_DATA_HOME`, unter Windows
  `%LOCALAPPDATA%`. Beides muss auf `{data}` zeigen.
- **Windows-Risiken:** heutiger Weg braucht WSL und Visual Studio Build Tools;
  die EU-Skripte sind Bash für Linux; N64Recomp stürzt laut
  `tools/wsl_build_recompiler.sh` als Windows-Build ab.
