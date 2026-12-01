# Pilotwings 64: Recompiled — EU-Erweiterung (Anleitung)

Diese Erweiterung ergänzt das Upstream-Projekt [pilotwings-64-recomp](https://github.com/danielgomesvieira2000/pilotwings-64-recomp) um die **europäische PAL-Version** (`NPWP`, Revision 0) — inklusive aller 23 C-Patches (Widescreen, HUD-Ausrichtung, Frame-Interpolation, Busy-Wait-Fix, Framerate-Messung) und AppImage-Build für SteamOS.

Alle EU-Dateien liegen **vollständig isoliert im Unterordner `eu/`**. Am US-Code werden **0 Zeilen** verändert, sodass spätere Updates aus dem US-Upstream-Repository ohne Merge-Konflikte nachgezogen werden können.

---

## 1. Inhalt dieses Ordners

```text
eu-recomp/
├── ANLEITUNG.md                         # Diese Anleitung
└── eu/                                  # Isolierte EU-Erweiterung (direkt ins Repo kopierbar)
    ├── .gitignore                       # Schließt ROMs, ELFs, Recompiled*, Builds & AppImages aus
    ├── CMakeLists.txt                   # Eigenständiger EU-Build (adaptiert 5 US-Dateien im Build-Ordner)
    ├── README.md                        # Kurzreferenz (Englisch)
    ├── config/
    │   ├── pilotwings64.eu.yaml         # splat-Konfiguration (reine Disassembly, byte-identisch)
    │   ├── symbol_addrs.txt             # 1.975 geprüfte EU-Funktionen (inkl. libultra-Statics & EU-Funktionen)
    │   └── symbol_addrs_data.txt        # 52 EU-Daten-/BSS-Symbole für die C-Patches
    ├── include/pw64/
    │   └── rom.h                        # EU-ROM-Metadaten (NPWP, CRC, XXH3-64, Game-ID)
    ├── recomp/
    │   ├── pilotwings64.eu.toml         # N64Recomp-Konfiguration inkl. 3 EU-Hardware-Patches & 23 ignored-Funktionen
    │   ├── aspMain.eu.toml              # RSPRecomp-Konfiguration für EU-Audio-Microcode (ROM 0x48E90)
    │   ├── patches.eu.toml              # N64Recomp-Konfiguration für EU-C-Patches (strict_patch_mode)
    │   └── eu_data_syms.toml            # Daten-/BSS-Referenzsymbole für das Patch-Linking
    └── tools/
        ├── build_eu_elf.sh              # Meilenstein 1: splat + binutils -> byte-identische EU-ELF
        ├── recompile_eu.sh              # Meilenstein 2: N64Recomp + RSPRecomp für EU
        ├── gen_reimplemented_decls_eu.py# Deklarationen für Runtime-libultra & gepatchte Funktionen
        ├── build_patches_eu.py          # Meilenstein 3: C-Patches (inkl. EU-Anpassung für hud.c & widescreen.c)
        ├── build_linux_eu.sh            # Komplett-Build unter Linux/WSL2 (optional --no-patches)
        └── make_appimage_eu.sh          # Verpackt das fertige EU-Binary als SteamOS-AppImage (glibc <= 2.41)
```

> **Wichtig:** Der Unterordner `eu/` enthält **keine** ROMs, ELFs, rekompilierten Dateien oder AppImages und kann direkt in einen eigenen Git-Fork kopiert werden. Das fertig gebaute `Pilotwings64Recomp-0.1.1-eu-x86_64.AppImage` liegt direkt neben `ANLEITUNG.md` (nur für den privaten Einsatz auf dem Steam Deck — **nicht** mit committen!).

---

## 2. Eigenen Fork aufsetzen & später US-Updates nachziehen

1. Upstream-Repo auf GitHub forken (oder neu anlegen) und in WSL2 klonen:
   ```bash
   cd ~
   git clone --recurse-submodules https://github.com/<DEIN-USER>/pilotwings-64-recomp
   cd pilotwings-64-recomp
   ```
2. Den Ordner `eu/` aus `eu-recomp/eu/` direkt in das Projektverzeichnis kopieren und committen:
   ```bash
   cp -r /mnt/c/Users/CHalt/Documents/Projects/Pilotwings64/eu-recomp/eu ./eu
   git status          # sollte nur ?? eu/ anzeigen (keine geänderten US-Dateien)
   git add eu
   git commit -m "Add isolated Europe (PAL) build extension under eu/"
   ```
   *(Falls du direkt das vorbereitete WSL2-Repo `~/pilotwings-64-recomp` nutzen möchtest: dort ist `origin` bereits entfernt — du kannst einfach `git remote add origin <DEINE-REPO-URL>` setzen, `git add eu` prüfen und pushen.)*
3. **Spätere US-Updates nachziehen (ohne Merge-Konflikte):**
   ```bash
   git remote add upstream https://github.com/danielgomesvieira2000/pilotwings-64-recomp
   git fetch upstream
   git merge upstream/main
   ```
   Da `eu/` keine einzige Datei des US-Baums überschreibt, läuft der Merge konfliktfrei durch. Sollte sich im Upstream einmal eine der 5 adaptierten Stellen in `src/` oder `patches/` ändern, bricht `eu/CMakeLists.txt` bzw. `eu/tools/build_patches_eu.py` mit einer klaren Meldung ab, statt still falsch zu bauen.

---

## 3. Voraussetzungen (WSL2 mit Ubuntu 24.04)

Für SteamOS 3.7 / 3.8 (**glibc 2.41**) muss in **Ubuntu 24.04** (glibc 2.39) gebaut werden — **nicht** in Ubuntu 26.04 (glibc 2.43).

Einmalige Paketinstallation in WSL2:
```bash
cd ~/pilotwings-64-recomp
bash tools/setup_linux.sh --install
sudo apt install -y build-essential file wget
```

Benötigte eigene ROM-Dumps (z. B. unter `~/roms/`):
- **EU:** *Pilotwings 64 (Europe)* (`NPWP`, Rev 0, 8 MiB) — Big-Endian (`.z64`) SHA-1: `fa4e0a1941eea83e09ca00197569e2464d70ecb0`
  - `.z64`, `.v64`, `.n64` oder `.zip` (mit genau einer ROM) werden von `build_eu_elf.sh` automatisch erkannt und nach Big-Endian `.z64` konvertiert.
- **US (optional, unverändert):** *Pilotwings 64 (USA)* (`NPWE`, Rev 0) — SHA-1: `ec771aedf54ee1b214c25404fb4ec51cfd43191a`

---

## 4. Bauen unter WSL2

### EU-Version komplett bauen (alle 3 Meilensteine)
```bash
cd ~/pilotwings-64-recomp
bash eu/tools/build_linux_eu.sh ~/roms/pw64.eu.z64
```

Danach reichen für reine Code-/Konfig-Änderungen inkrementelle Rebuilds ohne ROM-Argument:
```bash
bash eu/tools/build_linux_eu.sh
```

### Einzelschritte (zum Debuggen / Entwickeln)
1. **Meilenstein 1 (EU-ELF aus splat-Disassembly, byte-identisch):**
   ```bash
   bash eu/tools/build_eu_elf.sh ~/roms/pw64.eu.z64
   ```
   Erzeugt `eu/pilotwings64.eu.z64` (Big-Endian) und `eu/pilotwings64.eu.elf` und prüft per `objcopy -O binary` + `sha1sum` auf exakte Byte-Identität.
2. **Meilenstein 2 (Rekompilierung ohne Patches):**
   ```bash
   bash eu/tools/recompile_eu.sh
   bash eu/tools/build_linux_eu.sh --no-patches
   ```
3. **Meilenstein 3 (C-Patches kompilieren & mit Patches bauen):**
   ```bash
   python3 eu/tools/build_patches_eu.py
   bash eu/tools/build_linux_eu.sh
   ```

### Lokal in WSL2 testen
```bash
# Dump prüfen
./eu/build-linux/Pilotwings64Recomp --identify eu/pilotwings64.eu.z64

# Starten (mit Launcher oder direkt mit ROM)
./eu/build-linux/Pilotwings64Recomp
./eu/build-linux/Pilotwings64Recomp eu/pilotwings64.eu.z64
```

### US-Version bauen (unverändert)
```bash
bash tools/build_linux.sh ~/roms/pw64.us.z64
```

---

## 5. AppImage für SteamOS bauen

```bash
cd ~/pilotwings-64-recomp
bash eu/tools/make_appimage_eu.sh 0.1.1-eu
```

Das Skript:
- lädt bei Bedarf `appimagetool` nach `~/tools/`,
- prüft automatisch, dass die benötigte `glibc`-Version **≤ 2.41** ist (unter Ubuntu 24.04: `glibc 2.38`),
- prüft, dass keine ROMs oder Spielstände im AppDir liegen,
- erzeugt `eu/dist/Pilotwings64Recomp-0.1.1-eu-x86_64.AppImage`.

Kurzer Test in WSL2:
```bash
./eu/dist/Pilotwings64Recomp-0.1.1-eu-x86_64.AppImage --appimage-extract-and-run --version
./eu/dist/Pilotwings64Recomp-0.1.1-eu-x86_64.AppImage --appimage-extract-and-run --identify eu/pilotwings64.eu.z64
```

---

## 6. Einrichtung auf dem Steam Deck

1. In den **Desktop-Modus** wechseln.
2. Folgende zwei Dateien auf das Steam Deck kopieren (z. B. nach `~/Applications/`):
   - `Pilotwings64Recomp-0.1.1-eu-x86_64.AppImage`
   - Deine EU-ROM (`.z64`, `.v64` oder `.n64` — der Launcher konvertiert byte-swapped Dumps beim Laden automatisch in Big-Endian `.z64`; nur beim direkten Aufruf per Kommandozeile wie `--identify <rom>` muss die Datei bereits `.z64` sein, z. B. `eu/pilotwings64.eu.z64`).
3. Im Terminal ausführbar machen und einmal starten:
   ```bash
   cd ~/Applications
   chmod +x Pilotwings64Recomp-0.1.1-eu-x86_64.AppImage
   ./Pilotwings64Recomp-0.1.1-eu-x86_64.AppImage
   ```
4. Im Launcher auf **Load ROM** klicken und die EU-`.z64`-Datei auswählen (wird nach `~/.local/share/Pilotwings64Recomp` kopiert).
5. In Steam: **Spiele → Steam-fremdes Spiel hinzufügen** → das AppImage auswählen (**kein** Proton erzwingen).
6. Im Spielemodus spielen. Spielstände (EEPROM) und Einstellungen landen in `~/.local/share/Pilotwings64Recomp`.

---

## 7. Rechtlicher Hinweis

- **Niemals committen oder weitergeben:** ROMs (`*.z64`, `*.v64`, `*.n64`), `*.elf`, `RecompiledFuncs/`, `RecompiledPatches/`, `eu/work/`, `eu/dist/` und das fertige AppImage (enthält rekompilierten Spielcode).
- Alle generierten Dateien sind in `eu/.gitignore` bereits ausgeschlossen.
