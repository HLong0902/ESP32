---
name: windows-pc-control
description: >-
  Safely control basic Windows PC functions over the local network using an
  allowlisted CLI helper: open websites or search in the default browser, launch
  approved desktop apps, adjust volume or media playback, check system status
  (CPU, RAM, uptime, IP), and trigger lock/sleep/shutdown with safety checks.
  Use when the user asks to control the PC, open a browser/URL, change volume,
  turn off/lock/sleep the computer, or inspect PC status.
compatibility: ">=v2026.3"
---

# Windows PC Control (Allowlisted)

Use the helper script `scripts/pc_actions.py` with `--json` output to execute
approved local Windows actions safely. **Never** run arbitrary raw shell strings
from voice transcripts; always map user intent to an explicit subcommand below.

## Supported Actions

1. **System Status** (`status`):
   ```bash
   python scripts/pc_actions.py status --json
   ```
   Returns hostname, local IPv4, OS version, RAM usage, and uptime.

2. **Browser & Web Search** (`browser`):
   - Open URL (only `http://` or `https://`):
     ```bash
     python scripts/pc_actions.py browser --url "https://example.com" --json
     ```
   - Web search (URL-encoded automatically):
     ```bash
     python scripts/pc_actions.py browser --search "esp32 s3 pinout" --json
     ```

3. **Volume & Media Keys** (`media`):
   - Allowed `--action`: `volume_up`, `volume_down`, `volume_mute`, `play_pause`, `next_track`, `prev_track`.
   - Optional `--steps N` (1..20) for `volume_up` / `volume_down`.
     ```bash
     python scripts/pc_actions.py media --action volume_down --steps 3 --json
     ```

4. **Launch Allowlisted Apps** (`app`):
   - Only app keys defined in `references/allowlist.json` are permitted (e.g.,
     `notepad`, `calc`, `explorer`, `terminal`, `browser`, `vscode`).
     ```bash
     python scripts/pc_actions.py app --name notepad --json
     ```

5. **Power & Screen Control** (`power`):
   - Allowed `--action`: `lock`, `sleep`, `display_off`, `shutdown`, `restart`, `cancel_shutdown`.
   - **Safety Rule**: `shutdown` and `restart` require `--confirm` and default to a
     30-second grace delay (`--delay 30`) so the user can say "cancel shutdown".
     Ask the user for confirmation (or require explicit spoken confirmation) before
     passing `--confirm` for `shutdown` or `restart`.
     ```bash
     python scripts/pc_actions.py power --action lock --json
     python scripts/pc_actions.py power --action shutdown --delay 30 --confirm --json
     ```

## Validation & Dry-Run

Always pass `--dry-run` when testing new mappings or verifying safety guards:
```bash
python scripts/pc_actions.py power --action shutdown --confirm --dry-run --json
```
