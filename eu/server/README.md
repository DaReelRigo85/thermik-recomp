# Pilotwings 64 (EU) — Online Multiplayer Relay Server

Leichtgewichtiger UDP-Relay- & Matchmaking-Server für echte Internet-Multiplayer-Sessions mit **6-stelligen Lobby-Codes** (Zeichensatz `A-Z` ohne `I/O`, `2-9`, z. B. `K7M4P9`).

Spieler (PC, Linux, Steam Deck) benötigen **kein Port-Forwarding** — beide Clients verbinden sich per ausgehendem UDP über diesen Relay-Server.

## Schnellstart (lokal oder VPS)

```bash
python3 thermic64_relay.py --host 0.0.0.0 --port 46464
```

## Docker (z. B. VPS, Raspberry Pi, Homelab)

```bash
docker build -t thermic64-relay .
docker run -d --name thermic64-relay --restart unless-stopped -p 46464:46464/udp thermic64-relay
```

## Im Spiel konfigurieren

Standard-Relay im Client: `dismissed-carey.tun.ply.gg:35476` (UDP). Ein eigener Server kann wie folgt eingestellt werden; ein bereits gespeicherter Wert im Tab `Online` muss ggf. von Hand geändert werden.

1. Im Spiel **Einstellungen (`Esc` / Launcher) → Tab `Online`** öffnen.
2. **Relay Server** auf `<deine-domain-oder-ip>:46464` setzen (oder per Umgebungsvariable `THERMIC64_ONLINE_RELAY=host:46464`).
3. Im Titelbildschirm **Online** wählen:
   - **Host Game**: Erzeugt einen 6-stelligen Lobby-Code.
   - **Join Game**: 6-stelligen Code per Controller oder Tastatur eingeben und verbinden.
