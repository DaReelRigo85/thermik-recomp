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

## Erledigt (Paket 2)

| Was | Warum |
|---|---|
| `eu/launcher/PW64EU` (Python, nur Standardbibliothek): `--prepare`, `--play`, Standalone-Start, `--make-folder` | RecompLauncher verlangt **ein** Programm, das baut und startet |
| Quellen werden nach `{data}/src` kopiert, dort läuft unverändert `eu/tools/build_linux_eu.sh`; danach wird `src` gelöscht | Nichts in `{install}` verändern, vorhandene Skripte nicht neu schreiben |
| Jede Bibliothek unter `lib/` bekommt in der Kopie ein eigenes `git init` + `git add` | `tools/patch_*.py` nutzen `git apply` und `git checkout` |
| RecompFrontend wird beim Einrichten auf dem festgelegten Commit geladen (`--accept-downloads`), Cache in `{data}/cache` | Keine veröffentlichte Lizenz, daher nicht mitliefern |
| `XDG_DATA_HOME={data}` beim Start | Einstellungen und Spielstände bleiben im Datenordner, ohne C++-Änderung |
| ROM wird geprüft, als `{data}/build/pw64.eu.z64` behalten (`keeps_copy`) und beim Start übergeben | Neubau nach Updates ohne erneute Auswahl; `--launcher` öffnet das Menü |
| Relay: `--relay`, sonst `PW64_ONLINE_RELAY`, sonst `--relay-file`, sonst `{data}/relay.txt`, sonst eingebauter Standard | Optional eigenes Relay |
| `eu/launcher/recomplauncher.json` | Einrichtung und Start im Launcher |

### Prüfstand Paket 2

- `recomplauncher.json` ohne Fehler gegen `docs/recomplauncher.schema.json`.
- Echter Lauf mit Testdatei statt ROM (Prüfsumme in einer Testkopie ersetzt):
  Download von RecompFrontend, Kopie, alle Submodul-Patches und Bau von
  N64Recomp/RSPRecomp erfolgreich; Abbruch erwartungsgemäß, weil
  `mips-linux-gnu-as` fehlte.
- Mit Ersatz-Buildskript: Installation, "Already built", Neubau aus behaltener
  ROM, Start, Relay-Rangfolge.
- **Nicht getestet:** vollständiger Build mit echter ROM, Spielstart,
  RecompLauncher selbst, Steam Deck, Dialoge im Standalone-Start.

## Erledigt (Paket 3)

| Was | Warum |
|---|---|
| `eu/launcher/make_release.sh <Version>`: Ubuntu-24.04-Rootfs per `debootstrap` mit Toolchain, Headern und splat, dazu Release-Ordner, `.tar.gz` und AppImage | SteamOS hat keine verlässliche Build-Umgebung; ein Rootfs vermeidet Pfad-Umbauten. glibc 2.39 liegt unter SteamOS 2.41 |
| `PW64EU` baut innerhalb des Rootfs mit `bwrap`; RecompFrontend wird auch darin geladen | Spieler braucht weder Compiler noch Root. Vom System nötig: `python3`, `tar`, `xz`, `bwrap` |
| Parallele Jobs: etwa 2 GB RAM je Job (`PW64_JOBS` überschreibt) | Speicherabbrüche vermeiden |
| Rootfs wird nach erfolgreichem Build gelöscht | Platz sparen; nach Updates neu entpackt |
| `--make-folder` kopiert nur von git verfolgte Dateien | Eine US-ROM oder Bauergebnisse in `lib/Pilotwings64Decomp` dürfen nie ins Release |
| Aus gemountetem AppImage werden die Quellen nach `{data}/cache/release` kopiert | FUSE-Mounts lassen sich vermutlich nicht zuverlässig in die Sandbox binden |
| Standalone: Fortschrittsfenster (zenity) und Fehlerdialog | Doppelklick ohne Terminal |

### Prüfstand Paket 3

- `make_release.sh` komplett mit **Attrappe statt Rootfs**: Ordner, `.tar.gz`
  (ca. 133 MB ohne echtes Rootfs) und AppImage entstehen.
- Entpacktes Release mit **Attrappe statt `bwrap`** und Ersatz-Buildskript:
  Entpacken, Kopie aus AppImage, Download, Installation, Start, Fehlerfall.
- `recomplauncher.json` besteht die Schemaprüfung.
- **Nicht getestet:** `debootstrap` und Paketinstallation, echte `bwrap`-Sandbox,
  Build mit echter ROM, Steam Deck, RecompLauncher (insbesondere als Flatpak,
  verschachtelte Sandbox), zenity-Fenster.

## Erledigt (Release-Pipeline)

- `.github/workflows/eu-nightly.yml` baut `eu-installer` (AppImage, tar.gz,
  SHA256SUMS).
- Jeder Build hat einen eigenen Tag, weil RecompLauncher Updates am Tag erkennt.
- Dateinamen enthalten nur Datum bzw. Version, nie den Commit: Von Hand
  hinzugefügte AppImages erkennt RecompLauncher sonst als neues Spiel.
- Ein von Hand ersetztes AppImage (Tag "own") löst im Launcher vermutlich keinen
  Neubau aus (aus dem Quellcode gelesen). `PW64EU --play` zeigt deshalb bei
  abweichender build_id einen Hinweis (kdialog/zenity, max. 60 s) und startet
  dann den alten Bau. Mit Attrappen getestet, nicht auf dem Deck.
  - Nightly: `nightly-<Datum>-<Commit>`, Pre-Release, die letzten 5 bleiben.
    1x pro Nacht (02:23 UTC), nur wenn sich seit dem letzten Release mehr als
    `*.md` und `.github/` geändert hat. Kein Push-Trigger (Nutzerwunsch).
  - Stabil: "Run workflow" mit Version `0.1.0`, normales Release `v0.1.0`.
    Erst vergeben, wenn Bau und Spiel auf dem Steam Deck funktionieren.
- Das alte rollende Release `nightly` wird beim ersten neuen Nightly gelöscht.
- Zeitplan und "Run workflow" wirken erst, wenn die Datei auf `main` liegt
  (PR #1). Änderungen am Workflow immer auf `main` **und** `eu-installer` halten.
- Erster Lauf (alte Fassung) am 04.12.2026 erfolgreich, ca. 11 Min., AppImage
  ca. 401 MB. Neue Fassung: Prüf-, Veröffentlichungs- und Aufräumschritt lokal
  getestet (Veröffentlichung mit Attrappe für `gh`), noch kein Lauf auf GitHub.
  Nicht getestet: Build mit echter ROM, Steam Deck, RecompLauncher-Update.
- Repo ist privat, soll später öffentlich werden. Vorher: Weitergabe des Rootfs
  klären (siehe unten).

## Erledigt (Fix: Leerzeichen im Pfad)

- Einrichtung im RecompLauncher brach auf dem Steam Deck beim Bauen ab: Der
  Bibliotheksordner `Recomp Library` hat ein Leerzeichen, RT64 ruft den
  Shader-Compiler dann als `"LD_LIBRARY_PATH=..."` auf (`/bin/sh: not found`).
- `PW64EU` bindet den Datenordner in der Sandbox nach `/pw64data`; Ausgaben
  werden auf den echten Pfad zurückübersetzt. Ohne Sandbox: sofortiger Abbruch
  bei Leerzeichen.
- Geprüft: mit dem Rootfs aus dem Release unter `/pw64data` alle 706 Schritte der
  Bibliotheken gebaut (ohne ROM); Sandbox-Aufruf mit Attrappe statt `bwrap`.
  **Nicht getestet:** Hauptprogramm bauen/linken, echtes `bwrap`, Steam Deck.

## Als Nächstes

0. **Release holen:** neuestes `nightly-*` auf GitHub (oder selbst bauen:
   `bash eu/launcher/make_release.sh 0.1.0`).
1. **Auf dem Steam Deck testen** (Desktop-Modus): AppImage starten, EU-ROM
   wählen. Log: `~/.local/share/pw64eu-recomp/build.log`.
   Danach im RecompLauncher (Developer tools, "Add a build").
2. In `recomplauncher.json` noch `saves` ergänzen.
3. Vor Veröffentlichung: Weitergabe des Rootfs prüfen (Ubuntu-Pakete u. a. unter
   GPL; Copyright-Dateien bleiben enthalten, Paketliste in
   `rootfs-packages.txt`, Quellcode-Bereitstellung klären). GitHub-Assets
   höchstens 2 GiB.
4. **Paket 4:** Windows. Erst Machbarkeit prüfen, Entscheidung offen.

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
- **Relay:** Das Schema sieht kein freies Textfeld vor, daher optionaler Input
  `relay.txt`. Im Spiel gibt es im Tab `Online` zusätzlich ein Textfeld.
- **Gespeicherte Einstellungen** können den neuen Standard vermutlich
  überdecken (alter Wert `127.0.0.1:46464`). Noch prüfen.
- Die Relay-Adresse ist für jeden lesbar, der Repo oder Release sieht. Limits
  und Zugriffsschutz des Relays prüfen.
- **Datenordner:** Linux ist über `XDG_DATA_HOME` gelöst; Windows
  (`%LOCALAPPDATA%`) ist offen.
- **Windows-Risiken:** heutiger Weg braucht WSL und Visual Studio Build Tools;
  die EU-Skripte sind Bash für Linux; N64Recomp stürzt laut
  `tools/wsl_build_recompiler.sh` als Windows-Build ab.
