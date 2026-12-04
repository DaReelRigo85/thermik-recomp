#!/usr/bin/env bash
# Steam Deck Auto-Sync Launcher fuer Pilotwings 64 Recompiled (EU)
# Quelle: SMB-Share (oder lokaler Mount) mit Kanal-Umschaltung (stable / nightly / gfx)
#
# Funktion:
#   1. Waehlt den Kanal: "stable" (main), "nightly" (Entwicklungsstand) oder "gfx" (eu-gfx-modern).
#   2. Prueft beim Start (mit kurzem Timeout), ob im jeweiligen Kanal-Ordner auf
#      dem SMB-Share (stable/, nightly/ bzw. gfx/) ein neueres AppImage liegt, und
#      aktualisiert atomar.
#   3. Speichert pro Kanal ein eigenes lokales AppImage, sodass Umschalten auch
#      offline sofort ohne erneuten Download funktioniert.
#   4. Startet das lokale AppImage (auch offline, falls SMB nicht erreichbar).
#   5. Laedt nach Spielende/Crash pw64.log, pw64_crash.log und sync.log in den
#      Unterordner logs/ auf dem Share hoch.
#
# Einrichtung auf dem Steam Deck:
#   1. Diese Datei nach ~/Applications/launch_pw64.sh kopieren und ausfuehrbar machen:
#        chmod +x ~/Applications/launch_pw64.sh
#   2. Eigene Werte in ~/.config/pw64-sync.conf eintragen (sie gehoeren nicht ins
#      Repository):
#        SMB_HOST="<hostname-oder-ip>"
#        SMB_SHARE="<freigabe>"
#        SMB_SUBDIR="<ordner/in/der/freigabe>"
#      Fuer einen lokalen Mount stattdessen SYNC_MODE="mount" und MOUNT_DIR="<pfad>".
#      SMB-Zugangsdaten in ~/.config/pw64-smb.creds (chmod 600).
#      Ohne diese Datei startet das Skript nur das lokale AppImage.
#   3. Kanal-Auswahl in Steam:
#        - Standard: "stable" (oder ueber ~/.config/pw64-channel aenderbar)
#        - Zweiter Steam-Eintrag oder Startoptionen:  --nightly / --gfx
#        - Oder Startoptionen:                        --stable
#        - Oder Auswahl-Dialog beim Start:            --select
#        - Oder Umgebungsvariable in Steam:           PW64_CHANNEL=gfx %command%
#        - Oder dauerhaft im Terminal umschalten:     launch_pw64.sh --set-channel gfx

set -uo pipefail

# =============================================================================
#  Konfiguration
# =============================================================================
# Eigene Einstellungen (Shell-Syntax), siehe Kopf dieser Datei
CONFIG_FILE="${PW64_SYNC_CONFIG:-$HOME/.config/pw64-sync.conf}"
if [ -r "$CONFIG_FILE" ]; then
    . "$CONFIG_FILE"
fi

# Sync-Modus: "smb" (direkt per smbclient) oder "mount" (lokaler Mount)
SYNC_MODE="${PW64_SYNC_MODE:-${SYNC_MODE:-smb}}"

# Standard-Kanal ("stable" oder "nightly")
DEFAULT_CHANNEL="stable"
CHANNEL_FILE="${PW64_CHANNEL_FILE:-$HOME/.config/pw64-channel}"

# --- Einstellungen fuer SYNC_MODE="smb" ---
SMB_HOST="${SMB_HOST:-}"                        # IP oder Hostname des SMB-Servers
SMB_SHARE="${SMB_SHARE:-}"                      # Freigabename (ohne fuehrende //)
SMB_SUBDIR="${SMB_SUBDIR:-}"                    # Basisordner im Share (stable/, nightly/, gfx/, logs/)
CREDS_FILE="$HOME/.config/pw64-smb.creds"       # Datei mit username/password (chmod 600)

# --- Einstellungen fuer SYNC_MODE="mount" ---
MOUNT_DIR="${PW64_MOUNT_DIR:-${MOUNT_DIR:-}}"

# --- Lokale Pfade auf dem Steam Deck ---
LOCAL_DIR="$HOME/Applications"
LOG_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/Pilotwings64Recomp"
MODS_DIR="$LOG_DIR/mods"
SYNC_LOG="$LOG_DIR/sync.log"

# Timeouts (Sekunden), damit der Gaming Mode offline nie haengt
TCP_TIMEOUT=2
SMB_META_TIMEOUT=10
SMB_DL_TIMEOUT=60
SMB_MOD_DL_TIMEOUT=180
SMB_UL_TIMEOUT=15

# =============================================================================
#  CLI-Argumente parsen
# =============================================================================
CLI_CHANNEL=""
SET_CHANNEL=""
SELECT_DIALOG=0
OFFLINE_MODE=0
APP_ARGS=()

print_help() {
    cat <<EOF
Verwendung: $(basename "$0") [OPTIONEN] [-- SPIEL_ARGUMENTE...]

Optionen:
  --stable                Startet den Kanal "stable" (SMB-Ordner: stable/)
  --nightly               Startet den Kanal "nightly" (SMB-Ordner: nightly/)
  --gfx                   Startet den Kanal "gfx" (SMB-Ordner: gfx/)
  --channel <name>        Startet einen beliebigen Kanal-Unterordner
  --set-channel <name>    Speichert den Standard-Kanal in $CHANNEL_FILE und beendet sich
  --select                Zeigt vor dem Start einen Auswahl-Dialog (stable / nightly / gfx)
  --offline               Ueberspringt die SMB-Update-Pruefung und den Log-Upload
  -h, --help              Diese Hilfe anzeigen

Umgebungsvariablen:
  PW64_CHANNEL            Kanal-Override (z.B. PW64_CHANNEL=nightly %command% in Steam)
  PW64_SYNC_MODE          "smb" (Standard) oder "mount"
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
        --stable)
            CLI_CHANNEL="stable"
            shift
            ;;
        --nightly)
            CLI_CHANNEL="nightly"
            shift
            ;;
        --gfx)
            CLI_CHANNEL="gfx"
            shift
            ;;
        --channel=*)
            CLI_CHANNEL="${1#*=}"
            shift
            ;;
        --channel)
            if [ $# -lt 2 ]; then
                echo "Fehler: --channel erwartet einen Wert." >&2
                exit 2
            fi
            CLI_CHANNEL="$2"
            shift 2
            ;;
        --set-channel=*)
            SET_CHANNEL="${1#*=}"
            shift
            ;;
        --set-channel)
            if [ $# -lt 2 ]; then
                echo "Fehler: --set-channel erwartet einen Wert (stable oder nightly)." >&2
                exit 2
            fi
            SET_CHANNEL="$2"
            shift 2
            ;;
        --select)
            SELECT_DIALOG=1
            shift
            ;;
        --offline)
            OFFLINE_MODE=1
            shift
            ;;
        -h|--help)
            print_help
            exit 0
            ;;
        --)
            shift
            while [ $# -gt 0 ]; do
                APP_ARGS+=("$1")
                shift
            done
            ;;
        *)
            APP_ARGS+=("$1")
            shift
            ;;
    esac
done

normalize_channel() {
    printf '%s' "$1" | tr '[:upper:]' '[:lower:]' | tr -d '\r\n' | sed 's/^[[:space:]]*//;s/[[:space:]]*$//'
}

if [ -n "$SET_CHANNEL" ]; then
    SET_CHANNEL="$(normalize_channel "$SET_CHANNEL")"
    if [ -z "$SET_CHANNEL" ]; then
        echo "Fehler: Kanal darf nicht leer sein." >&2
        exit 2
    fi
    mkdir -p "$(dirname "$CHANNEL_FILE")"
    printf '%s\n' "$SET_CHANNEL" > "$CHANNEL_FILE"
    echo "Standard-Kanal gesetzt auf: $SET_CHANNEL ($CHANNEL_FILE)"
    exit 0
fi

# =============================================================================
#  Hilfsfunktionen
# =============================================================================
mkdir -p "$LOCAL_DIR" "$LOG_DIR"

log() {
    printf '[%s] %s\n' "$(date '+%Y-%m-%d %H:%M:%S')" "$*" >> "$SYNC_LOG"
}

# Steam Runtime setzt LD_LIBRARY_PATH / LD_PRELOAD; Host-Tools wie smbclient
# muessen ohne Steam-Bibliotheken laufen, sonst brechen sie im Gaming Mode ab.
run_host() {
    env -u LD_LIBRARY_PATH -u LD_PRELOAD "$@"
}

SMB_ACTIVE_HOST="$SMB_HOST"

run_smb() {
    local t="$1"
    shift
    timeout "$t" env -u LD_LIBRARY_PATH -u LD_PRELOAD \
        smbclient "//${SMB_ACTIVE_HOST}/${SMB_SHARE}" -A "$CREDS_FILE" "$@"
}

tcp445_ok() {
    local host="$1"
    timeout "$TCP_TIMEOUT" bash -c "exec 3<>/dev/tcp/${host}/445" 2>/dev/null
}

is_smb_reachable() {
    if tcp445_ok "$SMB_ACTIVE_HOST"; then
        return 0
    fi
    # Fallback 1: mDNS (.local) - auf vielen NAS-Systemen aktiv
    if [[ "$SMB_HOST" != *.* ]] && tcp445_ok "${SMB_HOST}.local"; then
        SMB_ACTIVE_HOST="${SMB_HOST}.local"
        log "INFO: Hostname ueber mDNS aufgeloest: $SMB_ACTIVE_HOST"
        return 0
    fi
    # Fallback 2: NetBIOS-Lookup (wie unter Windows), falls nmblookup vorhanden
    if [[ "$SMB_HOST" != *.* ]] && command -v nmblookup >/dev/null 2>&1; then
        local ip
        ip="$(timeout "$TCP_TIMEOUT" run_host nmblookup "$SMB_HOST" 2>/dev/null \
              | awk '/^[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+[[:space:]]/{print $1; exit}')"
        if [ -n "$ip" ] && tcp445_ok "$ip"; then
            SMB_ACTIVE_HOST="$ip"
            log "INFO: Hostname ueber NetBIOS aufgeloest: $SMB_HOST -> $SMB_ACTIVE_HOST"
            return 0
        fi
    fi
    return 1
}

is_valid_elf() {
    local f="$1"
    [ -s "$f" ] || return 1
    local magic
    magic="$(head -c 4 "$f" 2>/dev/null | od -An -tx1 | tr -d ' \n')"
    [ "$magic" = "7f454c46" ]
}

is_valid_zip() {
    local f="$1"
    [ -s "$f" ] || return 1
    local magic
    magic="$(head -c 2 "$f" 2>/dev/null | od -An -tx1 | tr -d ' \n')"
    [ "$magic" = "504b" ]
}

sha256_of() {
    sha256sum "$1" 2>/dev/null | awk '{print $1}'
}

show_error_dialog() {
    local msg="$1"
    if [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
        if command -v zenity >/dev/null 2>&1; then
            run_host zenity --error --title="Pilotwings 64 Launcher" --text="$msg" >/dev/null 2>&1 || true
        elif command -v kdialog >/dev/null 2>&1; then
            run_host kdialog --title "Pilotwings 64 Launcher" --error "$msg" >/dev/null 2>&1 || true
        fi
    fi
}

# =============================================================================
#  Kanal bestimmen (Prioritaet: CLI > Env > ~/.config/pw64-channel > Default)
# =============================================================================
CHANNEL=""
if [ -n "$CLI_CHANNEL" ]; then
    CHANNEL="$CLI_CHANNEL"
elif [ -n "${PW64_CHANNEL:-}" ]; then
    CHANNEL="$PW64_CHANNEL"
elif [ -r "$CHANNEL_FILE" ]; then
    CHANNEL="$(awk 'NF {print $1; exit}' "$CHANNEL_FILE" 2>/dev/null || true)"
fi
[ -z "$CHANNEL" ] && CHANNEL="$DEFAULT_CHANNEL"
CHANNEL="$(normalize_channel "$CHANNEL")"

# Optionaler Auswahl-Dialog (--select)
if [ "$SELECT_DIALOG" = "1" ] && [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
    chosen=""
    if command -v zenity >/dev/null 2>&1; then
        s_sel="FALSE"; n_sel="FALSE"; g_sel="FALSE"
        [ "$CHANNEL" = "stable" ] && s_sel="TRUE"
        [ "$CHANNEL" = "nightly" ] && n_sel="TRUE"
        [ "$CHANNEL" = "gfx" ] && g_sel="TRUE"
        chosen="$(run_host zenity --list --radiolist \
            --title="Pilotwings 64 - Kanal waehlen" \
            --text="Welche Version soll gestartet werden?" \
            --column="Aktiv" --column="Kanal" --column="Beschreibung" \
            "$s_sel" "stable" "Stabile Hauptversion (main)" \
            "$n_sel" "nightly" "Entwicklerversion / Split-Screen PoC" \
            "$g_sel" "gfx" "Grafik-Modernisierung / Live-Toggle (eu-gfx-modern)" \
            --width=520 --height=270 2>/dev/null || true)"
    elif command -v kdialog >/dev/null 2>&1; then
        chosen="$(run_host kdialog --title "Pilotwings 64 - Kanal waehlen" \
            --radiolist "Welche Version soll gestartet werden?" \
            stable "Stable (main)" "$([ "$CHANNEL" = "stable" ] && echo on || echo off)" \
            nightly "Nightly (Split-Screen / Dev)" "$([ "$CHANNEL" = "nightly" ] && echo on || echo off)" \
            gfx "GFX (Grafik-Modernisierung / Live-Toggle)" "$([ "$CHANNEL" = "gfx" ] && echo on || echo off)" \
            2>/dev/null || true)"
    fi
    if [ -n "$chosen" ]; then
        CHANNEL="$(normalize_channel "$chosen")"
        mkdir -p "$(dirname "$CHANNEL_FILE")"
        printf '%s\n' "$CHANNEL" > "$CHANNEL_FILE"
    else
        # Benutzer hat Dialog abgebrochen
        exit 0
    fi
fi

SAFE_CHANNEL="$(printf '%s' "$CHANNEL" | tr -c 'a-z0-9._-' '_')"
APPIMAGE_NAME="Pilotwings64Recomp-${SAFE_CHANNEL}.AppImage"
LOCAL_APPIMAGE="$LOCAL_DIR/$APPIMAGE_NAME"

# Migration von altem Dateinamen fuer "stable" (damit Offline-Start direkt klappt)
LEGACY_APPIMAGE="$LOCAL_DIR/Pilotwings64Recomp-0.1.1-eu-x86_64.AppImage"
if [ "$CHANNEL" = "stable" ] && [ ! -f "$LOCAL_APPIMAGE" ] && [ -f "$LEGACY_APPIMAGE" ]; then
    cp -p "$LEGACY_APPIMAGE" "$LOCAL_APPIMAGE" 2>/dev/null || true
    chmod +x "$LOCAL_APPIMAGE" 2>/dev/null || true
fi

# Subdir normalisieren (fuehrende/abschliessende Slashes entfernen)
SMB_SUBDIR="${SMB_SUBDIR#/}"
SMB_SUBDIR="${SMB_SUBDIR%/}"
if [ -n "$SMB_SUBDIR" ]; then
    SMB_CD_BASE="cd \"${SMB_SUBDIR}\"; "
    SMB_CD_CHANNEL="cd \"${SMB_SUBDIR}/${SAFE_CHANNEL}\"; "
    SMB_CD_MODS="cd \"${SMB_SUBDIR}/${SAFE_CHANNEL}/mods\"; "
    SMB_CD_LOGS="cd \"${SMB_SUBDIR}/logs\"; "
else
    SMB_CD_BASE=""
    SMB_CD_CHANNEL="cd \"${SAFE_CHANNEL}\"; "
    SMB_CD_MODS="cd \"${SAFE_CHANNEL}/mods\"; "
    SMB_CD_LOGS="cd \"logs\"; "
fi

# =============================================================================
#  Sync: AppImage herunterladen / aktualisieren
# =============================================================================
sync_from_smb() {
    if ! command -v smbclient >/dev/null 2>&1; then
        log "WARN: smbclient nicht gefunden - ueberspringe Sync."
        return 0
    fi
    if [ ! -r "$CREDS_FILE" ]; then
        log "WARN: Zugangsdaten fehlen ($CREDS_FILE) - ueberspringe Sync."
        return 0
    fi
    if ! is_smb_reachable; then
        log "INFO: SMB-Host $SMB_HOST:445 nicht erreichbar (offline?) - starte lokal."
        return 0
    fi

    local local_hash=""
    if [ -f "$LOCAL_APPIMAGE" ]; then
        local_hash="$(sha256_of "$LOCAL_APPIMAGE")"
    fi

    local tmp_sha="$LOCAL_DIR/.${APPIMAGE_NAME}.sha256.tmp"
    local tmp_app="$LOCAL_DIR/.${APPIMAGE_NAME}.tmp"
    local remote_hash=""
    rm -f "$tmp_sha" "$tmp_app"

    # 1. Kleine .sha256-Datei im Kanal-Ordner pruefen (spart unnoetigen Download)
    if run_smb "$SMB_META_TIMEOUT" -c "${SMB_CD_CHANNEL}get \"${APPIMAGE_NAME}.sha256\" \"${tmp_sha}\"" >>"$SYNC_LOG" 2>&1; then
        remote_hash="$(awk 'NR==1 {print $1}' "$tmp_sha" 2>/dev/null | tr '[:upper:]' '[:lower:]')"
        rm -f "$tmp_sha"
        if [[ "$remote_hash" =~ ^[0-9a-f]{64}$ ]] && [ "$remote_hash" = "$local_hash" ]; then
            log "OK: Kanal '$CHANNEL' ist aktuell (${local_hash:0:12})."
            return 0
        fi
        local local_short="keine" remote_short="unbekannt"
        [ -n "$local_hash" ] && local_short="${local_hash:0:12}"
        [ -n "$remote_hash" ] && remote_short="${remote_hash:0:12}"
        log "INFO: Neue Version fuer Kanal '$CHANNEL' (lokal=${local_short}, remote=${remote_short}) - lade herunter..."
    else
        rm -f "$tmp_sha"
        log "INFO: Keine .sha256 in ${SAFE_CHANNEL}/ gefunden - lade AppImage zum Vergleich herunter..."
    fi

    # 2. AppImage in temporaere Datei laden
    if ! run_smb "$SMB_DL_TIMEOUT" -c "${SMB_CD_CHANNEL}get \"${APPIMAGE_NAME}\" \"${tmp_app}\"" >>"$SYNC_LOG" 2>&1; then
        log "WARN: Download aus ${SAFE_CHANNEL}/${APPIMAGE_NAME} fehlgeschlagen - behalte lokale Version."
        rm -f "$tmp_app"
        return 0
    fi

    # 3. Integritaet pruefen (ELF-Header + optional SHA-256)
    if ! is_valid_elf "$tmp_app"; then
        log "WARN: Heruntergeladene Datei ist kein gueltiges ELF/AppImage - verwerfe."
        rm -f "$tmp_app"
        return 0
    fi

    local dl_hash
    dl_hash="$(sha256_of "$tmp_app")"
    if [[ "$remote_hash" =~ ^[0-9a-f]{64}$ ]] && [ "$dl_hash" != "$remote_hash" ]; then
        log "WARN: SHA-256 stimmt nicht (erwartet=${remote_hash:0:12}, erhalten=${dl_hash:0:12}) - verwerfe."
        rm -f "$tmp_app"
        return 0
    fi

    if [ "$dl_hash" = "$local_hash" ]; then
        log "OK: Heruntergeladenes AppImage ($CHANNEL) ist identisch zur lokalen Kopie."
        rm -f "$tmp_app"
        return 0
    fi

    # 4. Atomar ersetzen
    chmod +x "$tmp_app"
    mv -f "$tmp_app" "$LOCAL_APPIMAGE"
    log "OK: Kanal '$CHANNEL' aktualisiert -> ${dl_hash:0:12}."
}

sync_mods_smb() {
    command -v smbclient >/dev/null 2>&1 || return 0
    [ -r "$CREDS_FILE" ] || return 0
    is_smb_reachable || return 0

    local ls_out
    ls_out="$(run_smb "$SMB_META_TIMEOUT" -c "${SMB_CD_MODS}ls" 2>/dev/null || true)"
    local mod_list
    mod_list="$(printf '%s\n' "$ls_out" | awk '$1 ~ /\.(rtz|nrm)$/ {print $1}')"
    [ -n "$mod_list" ] || return 0

    mkdir -p "$MODS_DIR"
    local mod_name
    while IFS= read -r mod_name; do
        [ -n "$mod_name" ] || continue
        local target="$MODS_DIR/$mod_name"
        local local_hash=""
        if [ -f "$target" ]; then
            local_hash="$(sha256_of "$target")"
        fi

        local tmp_sha="$MODS_DIR/.${mod_name}.sha256.tmp"
        local tmp_mod="$MODS_DIR/.${mod_name}.tmp"
        local remote_hash=""
        rm -f "$tmp_sha" "$tmp_mod"

        if run_smb "$SMB_META_TIMEOUT" -c "${SMB_CD_MODS}get \"${mod_name}.sha256\" \"${tmp_sha}\"" >>"$SYNC_LOG" 2>&1; then
            remote_hash="$(awk 'NR==1 {print $1}' "$tmp_sha" 2>/dev/null | tr '[:upper:]' '[:lower:]')"
            rm -f "$tmp_sha"
            if [[ "$remote_hash" =~ ^[0-9a-f]{64}$ ]] && [ "$remote_hash" = "$local_hash" ]; then
                log "OK: Mod '$mod_name' ist aktuell (${local_hash:0:12})."
                continue
            fi
        else
            rm -f "$tmp_sha"
        fi

        log "INFO: Lade Mod '$mod_name' herunter..."
        if ! run_smb "$SMB_MOD_DL_TIMEOUT" -c "${SMB_CD_MODS}get \"${mod_name}\" \"${tmp_mod}\"" >>"$SYNC_LOG" 2>&1; then
            log "WARN: Download von Mod '$mod_name' fehlgeschlagen - behalte lokalen Stand."
            rm -f "$tmp_mod"
            continue
        fi

        if ! is_valid_zip "$tmp_mod"; then
            log "WARN: Mod '$mod_name' ist kein gueltiges ZIP/RTZ/NRM-Archiv - verwerfe."
            rm -f "$tmp_mod"
            continue
        fi

        local dl_hash
        dl_hash="$(sha256_of "$tmp_mod")"
        if [[ "$remote_hash" =~ ^[0-9a-f]{64}$ ]] && [ "$dl_hash" != "$remote_hash" ]; then
            log "WARN: Mod '$mod_name' SHA-256 stimmt nicht (erwartet=${remote_hash:0:12}, erhalten=${dl_hash:0:12}) - verwerfe."
            rm -f "$tmp_mod"
            continue
        fi

        if [ "$dl_hash" = "$local_hash" ]; then
            log "OK: Mod '$mod_name' ist bereits aktuell (${dl_hash:0:12})."
            rm -f "$tmp_mod"
            continue
        fi

        mv -f "$tmp_mod" "$target"
        log "OK: Mod '$mod_name' aktualisiert -> ${dl_hash:0:12}."
    done <<< "$mod_list"
}

sync_from_mount() {
    local src="$MOUNT_DIR/$SAFE_CHANNEL/$APPIMAGE_NAME"
    if [ ! -f "$src" ]; then
        log "INFO: Mount-Quelle nicht verfuegbar ($src) - starte lokal."
        return 0
    fi

    local local_hash="" remote_hash=""
    [ -f "$LOCAL_APPIMAGE" ] && local_hash="$(sha256_of "$LOCAL_APPIMAGE")"
    if [ -f "${src}.sha256" ]; then
        remote_hash="$(awk 'NR==1 {print $1}' "${src}.sha256" 2>/dev/null | tr '[:upper:]' '[:lower:]')"
    else
        remote_hash="$(sha256_of "$src")"
    fi

    if [ -n "$remote_hash" ] && [ "$remote_hash" = "$local_hash" ]; then
        log "OK: Kanal '$CHANNEL' ist aktuell (${local_hash:0:12})."
        return 0
    fi

    local tmp_app="$LOCAL_DIR/.${APPIMAGE_NAME}.tmp"
    rm -f "$tmp_app"
    if cp "$src" "$tmp_app" && is_valid_elf "$tmp_app"; then
        chmod +x "$tmp_app"
        mv -f "$tmp_app" "$LOCAL_APPIMAGE"
        log "OK: Kanal '$CHANNEL' vom Mount aktualisiert."
    else
        log "WARN: Kopieren vom Mount fehlgeschlagen - behalte lokale Version."
        rm -f "$tmp_app"
    fi
}

sync_mods_mount() {
    local src_dir="$MOUNT_DIR/$SAFE_CHANNEL/mods"
    [ -d "$src_dir" ] || return 0

    local src
    for src in "$src_dir"/*.rtz "$src_dir"/*.nrm; do
        [ -f "$src" ] || continue
        local mod_name
        mod_name="$(basename "$src")"
        mkdir -p "$MODS_DIR"
        local target="$MODS_DIR/$mod_name"
        local local_hash="" remote_hash=""
        [ -f "$target" ] && local_hash="$(sha256_of "$target")"
        if [ -f "${src}.sha256" ]; then
            remote_hash="$(awk 'NR==1 {print $1}' "${src}.sha256" 2>/dev/null | tr '[:upper:]' '[:lower:]')"
        else
            remote_hash="$(sha256_of "$src")"
        fi

        if [ -n "$remote_hash" ] && [ "$remote_hash" = "$local_hash" ]; then
            log "OK: Mod '$mod_name' ist aktuell (${local_hash:0:12})."
            continue
        fi

        local tmp_mod="$MODS_DIR/.${mod_name}.tmp"
        rm -f "$tmp_mod"
        if cp "$src" "$tmp_mod" && is_valid_zip "$tmp_mod"; then
            local dl_hash
            dl_hash="$(sha256_of "$tmp_mod")"
            if [[ "$remote_hash" =~ ^[0-9a-f]{64}$ ]] && [ "$dl_hash" != "$remote_hash" ]; then
                log "WARN: Mod '$mod_name' SHA-256 vom Mount stimmt nicht - verwerfe."
                rm -f "$tmp_mod"
                continue
            fi
            mv -f "$tmp_mod" "$target"
            log "OK: Mod '$mod_name' vom Mount aktualisiert -> ${dl_hash:0:12}."
        else
            log "WARN: Kopieren von Mod '$mod_name' vom Mount fehlgeschlagen."
            rm -f "$tmp_mod"
        fi
    done
}

# =============================================================================
#  Logs nach Spielende zurueck auf Share laden
# =============================================================================
upload_logs_smb() {
    local crash_changed="$1"
    [ "$OFFLINE_MODE" = "1" ] && return 0
    command -v smbclient >/dev/null 2>&1 || return 0
    [ -r "$CREDS_FILE" ] || return 0
    is_smb_reachable || return 0

    # logs/-Unterordner anlegen (Fehler ignorieren, falls bereits vorhanden)
    run_smb "$SMB_META_TIMEOUT" -c "${SMB_CD_BASE}mkdir \"logs\"" >/dev/null 2>&1 || true

    local cmds="${SMB_CD_LOGS}"
    [ -f "$LOG_DIR/pw64.log" ] && cmds+="put \"${LOG_DIR}/pw64.log\" \"pw64.log\"; "
    if [ -f "$LOG_DIR/pw64_crash.log" ]; then
        cmds+="put \"${LOG_DIR}/pw64_crash.log\" \"pw64_crash.log\"; "
        if [ "$crash_changed" = "1" ]; then
            local ts
            ts="$(date '+%Y%m%d-%H%M%S')"
            cmds+="put \"${LOG_DIR}/pw64_crash.log\" \"pw64_crash_${ts}.log\"; "
        fi
    fi
    [ -f "$SYNC_LOG" ] && cmds+="put \"${SYNC_LOG}\" \"sync.log\"; "

    if [ "$cmds" != "$SMB_CD_LOGS" ]; then
        run_smb "$SMB_UL_TIMEOUT" -c "$cmds" >/dev/null 2>&1 || true
    fi
}

upload_logs_mount() {
    local crash_changed="$1"
    [ "$OFFLINE_MODE" = "1" ] && return 0
    [ -d "$MOUNT_DIR" ] || return 0
    mkdir -p "$MOUNT_DIR/logs" 2>/dev/null || return 0
    [ -f "$LOG_DIR/pw64.log" ] && cp -f "$LOG_DIR/pw64.log" "$MOUNT_DIR/logs/pw64.log" 2>/dev/null || true
    if [ -f "$LOG_DIR/pw64_crash.log" ]; then
        cp -f "$LOG_DIR/pw64_crash.log" "$MOUNT_DIR/logs/pw64_crash.log" 2>/dev/null || true
        if [ "$crash_changed" = "1" ]; then
            cp -f "$LOG_DIR/pw64_crash.log" "$MOUNT_DIR/logs/pw64_crash_$(date '+%Y%m%d-%H%M%S').log" 2>/dev/null || true
        fi
    fi
    [ -f "$SYNC_LOG" ] && cp -f "$SYNC_LOG" "$MOUNT_DIR/logs/sync.log" 2>/dev/null || true
}

# =============================================================================
#  Ablauf
# =============================================================================
: > "$SYNC_LOG"
log "=== Pilotwings64 Launcher Start (mode=$SYNC_MODE, channel=$CHANNEL) ==="

if { [ "$SYNC_MODE" = "smb" ] && { [ -z "$SMB_HOST" ] || [ -z "$SMB_SHARE" ]; }; } ||
   { [ "$SYNC_MODE" = "mount" ] && [ -z "$MOUNT_DIR" ]; }; then
    log "INFO: Sync nicht eingerichtet ($CONFIG_FILE) - starte lokal."
    SYNC_MODE="none"
fi

if [ "$OFFLINE_MODE" = "1" ]; then
    log "INFO: Offline-Modus aktiv (--offline) - ueberspringe Sync."
else
    case "$SYNC_MODE" in
        smb)   sync_from_smb; sync_mods_smb ;;
        mount) sync_from_mount; sync_mods_mount ;;
        none)  ;;
        *)     log "WARN: Unbekannter SYNC_MODE='$SYNC_MODE' - ueberspringe Sync." ;;
    esac
fi

if [ ! -x "$LOCAL_APPIMAGE" ]; then
    ERR_MSG="Lokales AppImage fuer Kanal '$CHANNEL' fehlt: $LOCAL_APPIMAGE\n\nPruefe:\n- SMB-Verbindung zu $SMB_HOST ($SMB_SHARE/$SMB_SUBDIR/$SAFE_CHANNEL)\n- Zugangsdaten in $CREDS_FILE\n- Details in $SYNC_LOG"
    log "ERROR: Lokales AppImage fehlt oder ist nicht ausfuehrbar: $LOCAL_APPIMAGE"
    [ "$SYNC_MODE" = "smb" ] && upload_logs_smb 0
    [ "$SYNC_MODE" = "mount" ] && upload_logs_mount 0
    show_error_dialog "$ERR_MSG"
    exit 1
fi

CRASH_BEFORE="$(stat -c %Y "$LOG_DIR/pw64_crash.log" 2>/dev/null || echo 0)"
log "Starte ($CHANNEL): $LOCAL_APPIMAGE ${APP_ARGS[*]:-}"

"$LOCAL_APPIMAGE" ${APP_ARGS[@]+"${APP_ARGS[@]}"}
EXIT_CODE=$?

CRASH_AFTER="$(stat -c %Y "$LOG_DIR/pw64_crash.log" 2>/dev/null || echo 0)"
CRASH_CHANGED=0
if [ "$CRASH_AFTER" != "$CRASH_BEFORE" ] && [ -s "$LOG_DIR/pw64_crash.log" ]; then
    CRASH_CHANGED=1
fi
log "Beendet mit Exit-Code $EXIT_CODE (Kanal=$CHANNEL, neuer Crash=$CRASH_CHANGED)."

case "$SYNC_MODE" in
    smb)   upload_logs_smb "$CRASH_CHANGED" ;;
    mount) upload_logs_mount "$CRASH_CHANGED" ;;
esac

exit "$EXIT_CODE"
