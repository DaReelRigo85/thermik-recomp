# GEMINI.md: Übergabe für Antigravity / Gemini

Stand: 04.12.2026. Erstellt von Claude.

## Ziel

Das Projekt heißt **Thermic64: Recompiled** (seit 04.12.2026). Ziel: eine
**RecompLauncher-Variante** der EU-Version (PAL) von Pilotwings 64, damit auch andere spielen können, ohne dass Spieldaten oder
rekompilierter Spielcode weitergegeben werden. Der Spieler wählt seine eigene
EU-ROM, gebaut wird auf seinem Rechner. Linux/Steam Deck zuerst, Windows später.

## Regeln

- Antworten und Notizen auf Deutsch.
- Name: „Thermic64: Recompiled“. Programm und Programm-ID `Thermic64Recomp`,
  Startprogramm `eu/launcher/Thermic64`, Datenordner `thermic64-recomp`, Mod-ID
  `thermic64`, Release-Dateien `thermic64-recomp-*`. Alte Installationen und
  Spielstände werden bewusst nicht übernommen. Im Code bleiben `pw64`/`PW64_`
  (Namensraum, Makros, Entwickler-Variablen) und im Relay-Protokoll die Kennung
  `PW64`, damit das laufende Relay weiter passt. Im Basiscode (`src/`) nichts
  umbenennen; `eu/CMakeLists.txt` ersetzt die Namen in den EU-Kopien.
  Ältere Notizen unten verwenden bereits die neuen Namen.
- Das Repo soll öffentlich werden: keine privaten Daten committen (Klarnamen,
  lokale Pfade mit Benutzernamen, Rechnernamen, IPs, Freigaben, Zugangsdaten).
  Eigene Sync-Werte für `eu/tools/launch_thermic64.sh` stehen in
  `~/.config/thermic64-sync.conf`.
- Tokens sparen: nur betroffene Dateien lesen, vorhandene `eu/`-Skripte aufrufen
  statt neu schreiben, nach jedem Paket ein Commit und kurzer Stopp.
- Entwickelt wird auf `nightly` oder einem Feature-Branch. Nach `main` kommt nur,
  was auf dem Steam Deck funktioniert: jeder Push dorthin mit Codeänderung
  veröffentlicht ein stabiles Release.
- Nie committen oder in Releases packen: ROMs, ELF, `RecompiledFuncs/`,
  `RecompiledPatches/`, `eu/work/`, fertige Builds mit Spielcode.
- EU-Änderungen bleiben unter `eu/`, damit US-Updates konfliktfrei bleiben
  (siehe `eu/README.md`).
- `README.md` beschreibt seit dem 04.12.2026 dieses Projekt, nicht mehr den
  US-Port. Bei Merges aus dem US-Repo die eigene Fassung behalten und neue
  Funktionen dort nachtragen. Der Hinweis auf Birdman64 (MIT) in
  `THIRD_PARTY_NOTICES.md` muss erhalten bleiben.

## Branches

| Branch | Inhalt | Release |
|---|---|---|
| `main` (Standard) | stabiler Stand | bei jeder Codeänderung `v0.1.0`, `v0.1.1`, ... |
| `nightly` | Entwicklungsstand: Multiplayer, GFX und Installer zusammen | höchstens 1x pro Nacht, Pre-Release |
| `eu-splitscreen-poc` | Feature-Branch Splitscreen und Online-Multiplayer | keins |
| `eu-gfx-modern` | Feature-Branch Grafik | keins |

`nightly` ist aus `eu-installer` plus `main` entstanden. `eu-installer`,
`ci/eu-nightly` und `ci/release-names` sind damit überflüssig.

Ablauf:

1. Auf `nightly` arbeiten. Wer in einem Feature-Branch arbeitet, merged vorher
   `nightly` hinein (beide hängen zurück) und danach den Branch nach `nightly`.
2. Nightly auf dem Steam Deck testen.
3. `nightly` nach `main` mergen und pushen: Das stabile Release entsteht von selbst.
4. Direkte Korrekturen auf `main` sofort wieder nach `nightly` mergen.

## Releases (`.github/workflows/eu-release.yml`)

- **Stabil:** Push auf `main`, wenn sich seit dem höchsten `v*`-Tag mehr als
  `*.md` und `.github/` geändert hat. Patchnummer zählt hoch, Start `v0.1.0`.
  Neue Minor-/Major-Version: "Run workflow", channel `stable`, Version angeben.
- **Nightly:** Zeitplan 02:23 UTC aus `nightly`, nur bei solchen Änderungen seit
  dem letzten Nightly. Tag `nightly-<Datum>-t<HHMM>-<Commit>` (UTC), die letzten 5 bleiben.
  Von Hand: "Run workflow", channel `nightly` (`force` baut ohne Änderung).
- Zeitplan und "Run workflow" nutzen die Datei auf `main`. Workflow-Änderungen
  immer auf `main` **und** `nightly` halten (auch `eu-windows-release-build.yml`).
- **Windows:** wird neben Linux gebaut, vorerst nur in Nightlies. Nach einem Test
  mit echter ROM `WINDOWS_IN_STABLE: true` setzen. Beide Builds laden in einen
  Entwurf (zu groß für Actions-Artefakte); veröffentlicht wird erst, wenn alle
  geklappt haben, sonst wird der Entwurf gelöscht. Scheitert Windows, gibt es
  also auch kein Linux-Release.
- Jeder Build hat einen eigenen Tag, weil RecompLauncher Updates am Tag erkennt.
- Dateinamen enthalten nur Version bzw. Datum, weder Commit noch Kanalnamen.
  Dadurch bleibt es beim Hinzufügen von Hand ein Bibliothekseintrag, den man
  zwischen stabil und Nightly wechseln kann.
- Prüfschritt (Version, Änderungen, Fehlerfälle) lokal mit Attrappe für `gh`
  getestet. Veröffentlichen und Aufräumen unverändert übernommen.
- Die interne Version in `eu/CMakeLists.txt` (0.1.1) ist nicht an den Tag gekoppelt.

## RecompLauncher: Updates und Kanalwahl

Aus dem Quellcode und der Doku des Launchers gelesen (Stand 04.12.2026), im
Launcher selbst nicht ausprobiert:

- Ein von Hand hinzugefügtes AppImage wird **einmalig in den Spielordner
  entpackt**. Die Datei zu ersetzen ändert nichts. Neues AppImage über
  "Bring Your Recomps" erneut hinzufügen; gleicher Name bis auf Version/Datum
  aktualisiert den Eintrag. Einträge aus den alten Namen mit Commit-Kennung
  gelten als anderes Spiel.
- Kanalwahl ohne eigenen Code: Spiel per **GitHub-Link** hinzufügen. Auf der
  Spielseite lassen sich unter "Updates" einzelne Releases wählen. Wer auf einem
  Pre-Release ist, bekommt das neueste Release überhaupt, sonst nur stabile.
  Dafür muss das Repo **öffentlich** sein (der Launcher fragt GitHub ohne
  Anmeldung).
- Ein Kanalschalter im Setup, der selbst etwas nachlädt und sich ersetzt, wäre
  ein Selbst-Update; das untersagen die Vorgaben des Launchers.
- Jeder Versionswechsel löst `prepare` und damit einen Neubau aus.

## Erledigt (Paket 1)

| Was | Warum |
|---|---|
| Standard-Relay in `eu/src/online_host.cpp` ist `127.0.0.1:46464` (Relay auf demselben Rechner); es gibt keinen öffentlichen Relay | Vor der ersten öffentlichen Veröffentlichung wurde der frühere private Standard entfernt. Hinweis in `eu/server/README.md`; der Fallback-Port 46464 für Eingaben ohne Port und der Serverport bleiben unverändert |
| Branch `eu-installer` von `eu-splitscreen-poc` angelegt | Basis mit Splitscreen und Online-Multiplayer |
| `eu-gfx-modern` gemergt | Grafik-Mods (Classic/Modern-Umschaltung, HD-Texturpakete) sollen enthalten sein |
| Konflikt in `eu/tools/launch_thermic64.sh`: GFX-Version übernommen | Ergänzt den Mod-Sync; Kanal-Umschaltung bleibt erhalten |
| `main` gemergt | Damit kein Stand fehlt |

### Prüfstand

- `bash -n eu/tools/launch_thermic64.sh` ohne Fehler.
- Alle `pw64_eu_adapt_file`-Aufrufe aus `eu/CMakeLists.txt` und
  `eu/cmake/gfx_modern.cmake` mit `cmake -P` nachgestellt: jeder Textanker wird
  gefunden (Frontend, Runtime und rekompilierter Code an).
- **Nicht gebaut und nicht gespielt.** In der Cloud-Umgebung gab es keine ROM.

## Erledigt (Paket 2)

| Was | Warum |
|---|---|
| `eu/launcher/Thermic64` (Python, nur Standardbibliothek): `--prepare`, `--play`, Standalone-Start, `--make-folder` | RecompLauncher verlangt **ein** Programm, das baut und startet |
| Quellen werden nach `{data}/src` kopiert, dort läuft unverändert `eu/tools/build_linux_eu.sh`; danach wird `src` gelöscht | Nichts in `{install}` verändern, vorhandene Skripte nicht neu schreiben |
| Jede Bibliothek unter `lib/` bekommt in der Kopie ein eigenes `git init` + `git add` | `tools/patch_*.py` nutzen `git apply` und `git checkout` |
| RecompFrontend wird beim Einrichten auf dem festgelegten Commit geladen (`--accept-downloads`), Cache in `{data}/cache` | Keine veröffentlichte Lizenz, daher nicht mitliefern |
| `XDG_DATA_HOME={data}` beim Start | Einstellungen und Spielstände bleiben im Datenordner, ohne C++-Änderung |
| ROM wird geprüft, als `{data}/build/pw64.eu.z64` behalten (`keeps_copy`) und beim Start übergeben | Neubau nach Updates ohne erneute Auswahl; `--launcher` öffnet das Menü |
| Relay: `--relay`, sonst `THERMIC64_ONLINE_RELAY`, sonst `--relay-file`, sonst `{data}/relay.txt`, sonst eingebauter Standard | Optional eigenes Relay |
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
| `Thermic64` baut innerhalb des Rootfs mit `bwrap`; RecompFrontend wird auch darin geladen | Spieler braucht weder Compiler noch Root. Vom System nötig: `python3`, `tar`, `xz`, `bwrap` |
| Parallele Jobs: etwa 2 GB RAM je Job (`THERMIC64_JOBS` überschreibt) | Speicherabbrüche vermeiden |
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

## Erledigt (Release-Pipeline, erste Fassung)

- Abgelöst durch `eu-release.yml` (siehe oben).
- `Thermic64 --play` zeigt bei abweichender build_id einen Hinweis (kdialog/zenity,
  max. 60 s) und startet dann den alten Bau. Mit Attrappen getestet.

## Erledigt (Fix: Leerzeichen im Pfad)

- Einrichtung im RecompLauncher brach auf dem Steam Deck beim Bauen ab: Der
  Bibliotheksordner `Recomp Library` hat ein Leerzeichen, RT64 ruft den
  Shader-Compiler dann als `"LD_LIBRARY_PATH=..."` auf (`/bin/sh: not found`).
- `Thermic64` bindet den Datenordner in der Sandbox nach `/thermic64data`; Ausgaben
  werden auf den echten Pfad zurückübersetzt. Ohne Sandbox: sofortiger Abbruch
  bei Leerzeichen.
- Geprüft: mit dem Rootfs aus dem Release unter `/thermic64data` alle 706 Schritte der
  Bibliotheken gebaut (ohne ROM); Sandbox-Aufruf mit Attrappe statt `bwrap`.
  **Nicht getestet:** Hauptprogramm bauen/linken, echtes `bwrap`, Steam Deck.
- Nachtrag: Der Nutzer meldet am 04.12.2026, dass es jetzt geht. Er hat dafür
  `Thermic64` und `submodules.json` aus dem neuen AppImage in den vorhandenen
  Spielordner kopiert.

## Paket 4: Windows

Zwei Wege:

- **Entwickler-Build** (`eu/WINDOWS.md`): `eu/tools/build_windows_eu.ps1` +
  `generate_eu_wsl.sh`; Erzeugen aus der ROM in WSL, Programm mit clang-cl.
- **Release** `thermic64-recomp-<x>-windows-x64.zip`, auch RecompLauncher-Paket
  (`eu/launcher/recomplauncher.windows.json`): baut ohne WSL und ohne
  Adminrechte beim Spieler.

| Was (Release) | Warum |
|---|---|
| `eu/launcher/make_release_windows.py`, Workflow `eu-windows-release-build.yml` | Packt Python+splat, Zig, llvm-rc/llvm-mt, CMake, Ninja, MIPS-binutils, N64Recomp/RSPRecomp, xwin und die schon gepatchten Quellen |
| `eu/launcher/win_stub.c` (`Thermic64.exe`), `t64_windows.py` | Startet das mitgelieferte Python; Einrichtung, Start, Dialoge |
| Zig ist der einzige Compiler (`eu/launcher/zig_stub.c` als `clang-cl`, `lld-link`, `llvm-lib`) | Wird für die MIPS-C-Patches ohnehin gebraucht; spart ca. 50 MB LLVM |
| Kein Git: Patches beim Paketbau angewendet, RecompFrontend als GitHub-Zip mit Prüfsumme je Submodul (`submodules.json`) | Spart ca. 45 MB |
| `eu/tools/build_eu_elf.py`, `recompile_eu.py` (die `.sh` rufen sie nur auf) | Eine Fassung für Linux und Windows, keine Shell nötig |
| xwin lädt C-Laufzeit und Windows SDK von Microsoft, erst nach Lizenz-Häkchen | Darf nicht mitgeliefert werden |
| `subst`-Laufwerk beim Bauen, `portable.txt` neben der `.exe` | Leerzeichen/lange Pfade; Spielstände bleiben im Datenordner |
| `tools.tar.xz`, `source.tar.xz`, Listen `UNNEEDED_*` in `make_release_windows.py` und `release_common.py` | Kleines Zip: gepackt, Unbenutztes weggelassen; nach dem Build wieder gelöscht |
| Linux: `prune_rootfs` in `make_release.sh`, Quellen als `source.tar.xz` | Kleines AppImage: ohne Grafiktreiber, GCC-Compiler, Handbücher; Clang ist auch `cc`/`c++`. Neu Benötigtes dort wieder aufnehmen und mit dem Setup-Test prüfen |
| `DEV_ONLY` in `eu/launcher/Thermic64` | Notizen und Doku (u. a. diese Datei) kommen in kein Release-Paket |
| `eu/tools/ci/dummy_rom_test.py` | Kompletter Setup-Lauf mit Ersatz-ROM (Windows und Linux) |
| `eu/CMakeLists.txt` Windows-Zweige, `eu/src/online_host.cpp` Winsock | |

Geprüft auf GitHub-Runnern mit **Ersatz-ROM** aus einem Pfad mit Leerzeichen:
Downloads, Patches, ROM-Schritte, Kompilieren, Linken, `--version`, zweiter Lauf
"Already built". Test: Push auf den Branch `eu-windows`.
**Offen:** Build mit echter ROM, Spieltest, RecompLauncher unter Windows.
Logs beim Spieler: `build.log` im Datenordner, `build\thermic64.log`.

## Freies Spiel (Branch `eu-freeplay`, seit 05.12.2026)

Wunsch des Projektinhabers: eigener Titelmenüpunkt „Freies Spiel“ (Insel
erkunden, allein oder zu zweit, jeder mit eigenem Fahrzeug), Raketen für alle
Fahrzeuge außer Cannonball, abschaltbares Duell auf Zielpunktzahl oder Zeit mit
Gewinner. Pakete: 0 Vorprüfung, 1 Erkunden allein, 2 zu zweit, 3 Raketen,
4 Duell, 5 Duell online, 6 Extras. Der Inhaber testet am Ende alles zusammen.

Paket 0:

- `eu/tools/freeplay_probe.py <EU-ROM>` listet Startplätze je Insel/Fahrzeug und
  die Level mit der Raketentextur `0x147`. Bericht (`freeplay_probe.txt`) nicht
  committen.
- Aus dem Code gelesen: höchstens 4 Effektspuren gleichzeitig (`D_8028AC40[4]`),
  also 2 Raketen je Spieler. Gyrocopter-Raketen werden in `func_802F7224` im
  Bewegungsschritt je Spieler berechnet, Daten liegen in den Fahrzeugdaten.
- Prüfbericht mit echter EU-ROM erzeugt (05.12.2026): ohne eigenen Startplatz nur
  Fallschirm/Little States und Jumble Hopper/Ever-Frost; Raketentextur in allen
  Insel-Leveln samt Basis.
- Offen beim Inhaber: aktuellen Nightly mit echter ROM bauen;
  Gyrocopter-Raketen im Splitscreen ausprobieren.

Paket 1 (erster Stand, **nur Patches übersetzt und gebunden, nicht gespielt**):

- `eu/patches/freeplay.c`/`.h`, Einhängepunkte in `splitscreen.c` (Titelmenü mit
  5 Einträgen, `gameUpdateStateTestSetup`, `gameUpdateStateTestUpdate`,
  `func_802ECE94`). Allein; Drachen, Raketenrucksack, Gyrocopter.
- Je Insel/Fahrzeug wird zur Laufzeit die Aufgabe der niedrigsten Klasse mit
  `TPAD` gesucht. Ihre Ziellisten werden geleert (`task->comm.count*`; Offsets an
  der EU-ROM geprüft), danach `unkA0 = 0`, Bonussterne entfernt.
- Kein Zeitlimit, Tank wird je Bild gefüllt, verstrichene Zeit geht als 0 an
  `func_802EDAF0` (sonst Flugende nach 30 s Stehen). Nach Landung, Absturz oder
  Wasser 3,5 s Ergebnisanimation, dann Neustart. Eigenes Pausemenü (Weiter,
  Karte, Neustart, Auswahl, Beenden). Kein `saveFileWrite`.
- Erster Test des Inhabers (05.12.2026, Nightly `92d8afb`): läuft auf den ersten
  Blick. Beanstandet: Stoß mit dem Raketenrucksack gegen eine Felswand gibt nur
  Punktabzug und keinen Neustart.

Absturz-Einstellung und Paket 1b (**übersetzt und gebunden, nicht gespielt**):

- Auswahlzeile „Bei Absturz“: Neustart (Standard) oder Weiterfliegen, gilt bis
  zum Beenden des Spiels. Als Absturz zählen die Stöße, die in einer Prüfung
  Punkte kosten (`unk8D`, `unkC1`, `unk91`, Wasser beim Jumble Hopper `unk4F`);
  Neustart nach 1,5 s, nicht in den ersten 2 s. Raketenrucksack erst ab Tempo 5
  vor dem Stoß, weil schon sanftes Aufsetzen neben dem Landeplatz zählt. Der
  Punktabzug-Hinweis wird ausgeblendet, der Ton bleibt.
- Jetzt auch Fallschirm, Jumble Hopper, Birdman. Fallschirm ohne Formation
  (`skydivingBelow` im ersten Bild, direkt über der Insel).
- Ohne eigene Aufgabe: Fallschirm/Little States nutzt eine Drachen-Aufgabe
  (Absprung über deren Landeplatz), Jumble Hopper/Ever-Frost eine
  Raketenrucksack-Aufgabe. Werte kommen zur Laufzeit aus der ROM.
- Auf `nightly` zum Testen: **nicht nach `main`**, bevor der Inhaber bestätigt
  (gilt auch für die folgenden Abschnitte).

Eingabe im 2-Spieler-Betrieb (05.12.2026, **nicht gespielt**):

- Fehler (Inhaber): Nach einmal „2 Spieler“ ließ sich das Menü nur noch mit dem
  Stick bedienen. Grund: Mit aktivem Splitscreen las der Host die Pads immer
  selbst und überging die Belegung aus dem Steuerungs-Tab.
- Getrennt gelesen wird nur noch im laufenden 2-Spieler-Flug am selben Gerät
  (`pw64_split_pads`). In Menüs, Ergebnisbild und online liest P1 wie allein.
  Das Pausemenü im Splitscreen-Flug zählt noch zum Flug.

Paket 2a: zu zweit am selben Gerät (05.12.2026, **übersetzt und gebunden, nicht
gespielt**):

- Auswahl in Seiten: Insel, Spieler (1/2), Bei Absturz; danach je Spieler
  Fahrzeug und Pilot. A weiter/Start, B zurück. „2 Spieler“ gilt unabhängig vom
  Titelmenüpunkt; beim Verlassen wird Splitscreen wieder abgeschaltet.
- Verschiedene Fahrzeuge: Startplatz je Spieler wird aus „seiner“ Aufgabe
  gelesen und vor `LoadLevel`/`EnterLeave` nach `TPAD[0]` geschrieben. Wetter,
  Thermik und Landeplätze kommen aus **einer** Aufgabe (Spieler 1; Spieler 2,
  wenn nur er Drachen fliegt oder Spieler 1 Fallschirm springt). Für das zweite
  Fahrzeug werden `0x1B` (Drachen/Birdman) und `levelComputeAppend` nachgeladen.
  Ob der Speicher bei jeder Kombination reicht, ist ungeprüft.
- Eigene Bildschleife `splitFreeUpdate`; jeder landet, stürzt und startet für sich
  neu. Dafür werden nach dem Aufbau Fahrzeugdaten, Kamera und der Spielerkontext
  gemerkt (`pw64_player_keep`/`pw64_player_reset` im Host). Vor dem Zurücksetzen
  `EnterLeave` und Rauch löschen; beim Fallschirm kein `EnterLeave`, weil das die
  Landeplätze für beide entladen würde (`skydivingBelow` läuft schon im Aufbau).
- Kollision nach der Splitscreen-Einstellung, nach einem Neustart 2 s Schonzeit.
  Pause nur Spieler 1; „Neustart“ im Menü startet beide.
- Online ist offen (Paket 2b).

### Rückmeldung 1b und Reihenfolge der Nightlies (05.12.2026)

Das freie Spiel allein läuft beim Inhaber (Auswahl, alle sechs Fahrzeuge,
Neustart, "Bei Absturz", Pause). 2a ist noch nicht getestet.

RecompLauncher sortiert nicht selbst: "neueste" Version ist der oberste Eintrag
der Release-Liste von GitHub (`catalog.rs`, `latest_for` und `update_for`).
GitHub ordnet Releases desselben Tages nach dem Tag-Namen. Mit
`nightly-<Datum>-<Commit>` entschied also die Commit-ID, und `296e081` galt als
älter als `d53825a`. Deshalb steht jetzt `t<HHMM>` vor der Commit-ID. Das "t"
sortiert auch über den alten Tags. Dateinamen bleiben beim Datum.

- Wer eine Version wählt, die nicht oben steht, hat sie in RecompLauncher
  "gewählt" und bekommt keine Updates, bis er wieder die oberste installiert.
- Ungeprüft: Stable und Nightly am selben Tag. Dann steht `v...` über
  `nightly-...`, und ein späteres Nightly dieses Tages wird vermutlich erst
  nach dem nächsten Datum angeboten.

Paket 2b: zu zweit über das Internet (05.12.2026, **übersetzt und gebunden,
nicht gespielt**):

- Auswahlzeile „Spieler“: 1, 2 oder Online. Nutzt den Raum des Wettkampfs (Relay
  unverändert) mit eigenen Phasen 16–18 in den Lobby-Wörtern. Jeder wählt
  Fahrzeug und Pilot, der Gastgeber zusätzlich Insel und „Bei Absturz“.
- Im Flug fliegt jedes Gerät nur sein Fahrzeug (`splitFreeOnlineUpdate`), das
  andere folgt den Paketen; Flugnummer in den Zustands-Flags.
- Pause hält nur den eigenen Flug an (der andere fliegt weiter). „Neustart“ gilt
  nur für sich, „Auswahl“ holt beide zurück (Verbindung bleibt), „Beenden“ trennt.
- Mitbehobene Fehler im Wettkampf online: Nach erneutem Versuch verwarf eine
  Seite die Pakete (`sOnlineStateSeq` wurde zurückgesetzt); ein neuer Gast bekam
  nach einem Abbruch seine Ereignisse verworfen.
- Grenzen: Das andere Fahrzeug wird nur nach Lage gezeigt (kein Absturzbild),
  kein Einstieg in einen laufenden Flug.

Paket 3: Raketen (05.12.2026, **übersetzt und gebunden, nicht gespielt**):

- `eu/patches/freerockets.c`/`.h`. Flug, Rauchspur, Wind, Geländetreffer und
  Explosion sind der Code des Gyrocopters (`func_802F6EE0`, `func_802F7224`).
  Andere Fahrzeuge bekommen dafür einen eigenen Datenblock `GyrocopterData`, in
  dem nur die Raketenfelder gefüllt werden.
- Abschuss mit L (Tastatur im Splitscreen: V bzw. R), beim Gyrocopter wie bisher
  auch Z. Fadenkreuz immer sichtbar (gelb bereit, schwarz lädt); das eigene
  Fadenkreuz des Gyrocopters bei Z wird ausgeblendet. Je Spieler 2 Raketen,
  0,5 s Abstand; alle zusammen höchstens 4 Rauchspuren.
- Zwei Spieler am selben Gerät: Treffer, wenn die Bahn näher als Fahrzeugradius
  + 2 am anderen vorbeigeht. Punkt für den Schützen, der Getroffene startet nach
  1,5 s neu (unabhängig von „Bei Absturz“), 3 s Schutz nach jedem Start.
  Anzeige „TREFFER n“ je Hälfte. Der Stand wird bei Neustart/Verlassen des Flugs
  gelöscht.
- Online noch ohne Raketen (L tut nichts; Abgleich ist Paket 5).
- Ungeprüft: Lage der Anzeigen, Fadenkreuz je Fahrzeug, Trefferradius,
  Abschussgeräusch.

Paket 4: Duell am selben Gerät (06.12.2026, **übersetzt und gebunden, nicht
gespielt**):

- Eigene Auswahlseite „Duell“ (Seite 1, nur bei 2 Spieler und für den Gastgeber
  online): Modus Aus / Punkteziel / Zeit, Ziel 3–50 Treffer bzw. 1–15 Minuten.
  Seitennummern: `FREE_PAGE_COMMON` 0, `FREE_PAGE_DUEL` 1, `FREE_PAGE_PLAYER1` 2
  (Spieler 2 danach). Der Gast überspringt die Seite und sieht die Einstellung
  des Gastgebers als Zeile.
- Einstellung steht gepackt im Lobby-Wort `test`: Bit 0 „Bei Absturz“, Bits 4–5
  Modus, Bits 8–15 Zahl (Treffer oder Minuten). So kommt sie ohne Relay-Änderung
  zum Gast (`freeDuelPack`/`freeDuelUnpack`).
- Ablauf in `freerockets.c`: Uhr läuft ab Flugbeginn (nicht in der Pause).
  Sieger, sobald das Ziel erreicht ist und die Stände sich unterscheiden; nach
  Ablauf der Zeit bei Gleichstand „Verlängerung“ bis zum nächsten Treffer.
  Anzeige „TREFFER n/Ziel“ bzw. „TREFFER n  m:ss“ je Hälfte.
- Ergebnismenü (`freePauseMenu` mit Sieger): Sieger-Zeile, Stand, dann Revanche
  (nur am selben Gerät), Auswahl, Beenden. B schließt es nicht; die ersten 40
  Bilder nehmen keine Eingabe an. Die Lage der Menüeinträge bei weniger als 5
  Zeilen ist **ungeprüft** (Höhe aus `menuUtilRender`: Schrifthöhe 18 + 1).
- Dritte Zeile der Duellseite: „Zusammenstöße“ Aus (Standard) / Abprallen /
  Absturz, gilt im freien Spiel zu zweit auch ohne Duell. Lokal liest
  `splitUpdatePlayersAndCollision` `freeplayCollisionMode()` statt der
  Splitscreen-Einstellung, online geht der Wert über `collMode` der Lobby.

Paket 5: Raketen und Duell online (06.12.2026, **übersetzt und gebunden, nicht
gespielt**):

- Jedes Gerät fliegt seine Raketen mit dem Spielcode und prüft Treffer selbst
  (Schütze entscheidet). Treffer geht als Ereignis `ONLINE_EVENT_FREE_HIT` (a =
  Flugnummer, b = Zähler der Treffer des Senders; Zähler dient dem Doppelfilter)
  zum Getroffenen, der neu startet. Nur wer gerade fliegt und keinen Schutz hat,
  lässt sich abschießen. Der Schütze sperrt den Gegner 5 s.
- Pakete: die 21 Wörter ab `status` (im freien Spiel frei) tragen Punkte, Uhr,
  Urteil und je Rakete 7 Wörter (Flag, Ort, Richtung). Der Empfänger startet
  dafür eine Rakete seines „Launchers“ des Gegners und setzt die Matrix aus dem
  Paket; Rauch, Glühen, Geländetreffer macht der Spielcode.
- Der Gastgeber führt Uhr und Urteil (Wort 1 und 2); der Gast folgt. Das Urteil
  steht in jedem Paket, geht also nicht verloren. Ergebnismenü online mit
  Revanche: beide müssen sie wollen (`ONLINE_EVENT_FREE_REMATCH`, a = Flugnummer,
  wird beim Warten jede Sekunde wiederholt; B bricht ab). Dann starten beide den
  Flug neu mit Flugnummer + 1, damit alte Pakete (auch das alte Urteil) verworfen
  werden. `sFreeSeq` wird angehoben, damit die nächste Auswahl keine Nummer
  doppelt vergibt. Ungeprüft: ob der volle Neustart online (TEST_SETUP) sauber
  läuft; er wurde bisher nur am selben Gerät benutzt.
- Ungeprüft: Anzeige oben (y 212), Aussehen fremder Raketen, Verzögerung bei
  Treffern, Verhalten bei Paketverlust.

## Als Nächstes

0. Vor dem Öffentlichmachen: Ältere Stände (Releases `v0.1.0` und
   `nightly-20261204-5026a92`, alle Tags `nightly-20261204-*`, die Branches
   `eu-installer`, `ci/eu-nightly`, `ci/release-names` und der Git-Verlauf)
   enthalten noch die entfernte Anleitung und die alten Sync-Werte. Löschen bzw.
   Verlauf bereinigen; Entscheidung beim Projektinhaber.
1. Nach `v0.1.0`: Release auf dem Steam Deck einmal frisch einrichten (die
   Sandbox wurde bisher nur über die kopierte Datei genutzt), Spiel, Online und
   Grafikumschaltung prüfen.
2. `saves` sind in beiden Launcher-Dateien eingetragen (Ordner `saves`, `general.json`, `online.json`; Reihenfolge nicht ändern, Sicherungen ordnen nach Position zu). Offen: Knöpfe/Einstellungen/Relay-Standard, siehe Projektdokument zum RecompLauncher. Vom Inhaber auf Deck und Windows noch zu prüfen (Speichern, Sichern, Wiederherstellen).
3. Vor Veröffentlichung: Weitergabe des Rootfs prüfen (Ubuntu-Pakete u. a. unter
   GPL; Copyright-Dateien bleiben enthalten, Paketliste in
   `rootfs-packages.txt`, Quellcode-Bereitstellung klären). GitHub-Assets
   höchstens 2 GiB.
4. **Windows:** Nightly mit echter ROM testen (Einrichtung, Spiel, Online,
   RecompLauncher), danach `WINDOWS_IN_STABLE: true`.
5. Vor Veröffentlichung auch fürs Windows-Zip: Quellcode-Bereitstellung für die
   GPL-Werkzeuge (binutils, PortableGit) klären.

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
- **Datenordner:** Linux über `XDG_DATA_HOME`, Windows über `portable.txt` im
  Build-Ordner (siehe Paket 4).
