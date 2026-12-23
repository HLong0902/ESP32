---
name: xiaozhi-hermes-bridge
description: >-
  Runbook for connecting an ESP32-S3 XiaoZhi AI client to a local
  xiaozhi-esp32-server backed by Hermes Agent over the local network (Approach 1).
  Use when configuring Hermes api_server (:8642/v1), connecting xiaozhi-esp32-server
  to Hermes, checking local WebSocket/HTTP health, or debugging voice/PC-control loops.
---

# XiaoZhi + Hermes Local Bridge (Approach 1)

This skill documents the local architecture connecting:
`ESP32-S3 (XiaoZhi)` <-> `xiaozhi-esp32-server (LAN)` <-> `Hermes Agent api_server (:8642/v1)` <-> `windows-pc-control`.

## Pre-Flight Checklist

1. **Confirm ESP32 Hardware**: Read `BOARD_INFO.md` and ensure touch IC, display
   driver, speaker DAC/codec, and microphone pins are verified.
2. **Verify Hermes Agent Gateway**:
   - Ensure `~/.hermes/.env` sets `API_SERVER_ENABLED=true` and a strong `API_SERVER_KEY`.
   - Start gateway: `hermes gateway run --replace` (or `hermes gateway`).
   - Test health:
     ```bash
     curl -s http://127.0.0.1:8642/v1/models -H "Authorization: Bearer $API_SERVER_KEY"
     ```
3. **Verify `windows-pc-control` Skill**:
   - Ensure `xiaozhi-hermes-pc/hermes-skills/windows-pc-control/` is copied to `~/.hermes/skills/windows-pc-control/`.
   - If Hermes runs inside WSL2 while controlling Windows GUI/audio/apps, run the
     Windows host bridge or ensure `powershell.exe` interoperability is enabled and
     tested via `--dry-run`.
4. **Verify `xiaozhi-esp32-server` LLM Config**:
   - Confirm `config.yaml` sets `llm.provider: openai`, `model: hermes-agent`,
     `base_url: http://<HOST_OR_DOCKER_IP>:8642/v1`, and `api_key: <API_SERVER_KEY>`.
5. **Security Guardrails**:
   - Never expose `:8642` without `API_SERVER_KEY`.
   - Keep `tools.include` / `allowlist.json` scoped to approved actions.
   - Require explicit confirmation before `shutdown` or `restart`.

## References

- See `xiaozhi-hermes-pc/templates/hermes/` and `xiaozhi-hermes-pc/templates/xiaozhi-server/` in the workspace root
  for ready-to-use configuration templates.
