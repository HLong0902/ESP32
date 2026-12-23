#!/usr/bin/env python3
"""Safe, allowlisted Windows PC control helper for the Hermes windows-pc-control skill."""

from __future__ import annotations

import argparse
import ctypes
import json
import os
import platform
import shutil
import socket
import subprocess
import sys
import urllib.parse
import webbrowser
from pathlib import Path
from typing import Any

SKILL_DIR = Path(__file__).resolve().parent.parent
DEFAULT_ALLOWLIST_PATH = SKILL_DIR / "references" / "allowlist.json"

# Windows Virtual-Key codes for media & volume control
VK_MEDIA_CODES = {
    "volume_mute": 0xAD,
    "volume_down": 0xAE,
    "volume_up": 0xAF,
    "next_track": 0xB0,
    "prev_track": 0xB1,
    "play_pause": 0xB3,
}

KEYEVENTF_KEYUP = 0x0002
HWND_BROADCAST = 0xFFFF
WM_SYSCOMMAND = 0x0112
SC_MONITORPOWER = 0xF170
MONITOR_OFF = 2


class ActionError(ValueError):
    """Raised when an action violates allowlist or input validation rules."""


def load_allowlist(path: Path = DEFAULT_ALLOWLIST_PATH) -> dict[str, Any]:
    """Load allowlist configuration from JSON."""
    with path.open("r", encoding="utf-8") as f:
        return json.load(f)


def validate_url(url: str, allowed_schemes: list[str]) -> str:
    """Validate URL syntax and enforce allowed HTTP/HTTPS schemes."""
    cleaned = url.strip()
    if not cleaned:
        raise ActionError("URL cannot be empty.")
    parsed = urllib.parse.urlparse(cleaned)
    if parsed.scheme.lower() not in {s.lower() for s in allowed_schemes}:
        raise ActionError(f"Disallowed URL scheme '{parsed.scheme}'. Allowed: {allowed_schemes}")
    if not parsed.netloc:
        raise ActionError("URL must include a valid host.")
    return cleaned


def build_search_url(query: str, template: str) -> str:
    """Construct a safe URL-encoded search URL."""
    cleaned = query.strip()
    if not cleaned:
        raise ActionError("Search query cannot be empty.")
    encoded = urllib.parse.quote_plus(cleaned)
    return template.format(query=encoded)


def _get_windows_memory_info() -> dict[str, Any]:
    """Read physical memory stats using Windows GlobalMemoryStatusEx when on Windows."""
    if os.name != "nt":
        return {"supported": False}

    class MEMORYSTATUSEX(ctypes.Structure):
        _fields_ = [
            ("dwLength", ctypes.c_ulong),
            ("dwMemoryLoad", ctypes.c_ulong),
            ("ullTotalPhys", ctypes.c_ulonglong),
            ("ullAvailPhys", ctypes.c_ulonglong),
            ("ullTotalPageFile", ctypes.c_ulonglong),
            ("ullAvailPageFile", ctypes.c_ulonglong),
            ("ullTotalVirtual", ctypes.c_ulonglong),
            ("ullAvailVirtual", ctypes.c_ulonglong),
            ("sullAvailExtendedVirtual", ctypes.c_ulonglong),
        ]

    stat = MEMORYSTATUSEX()
    stat.dwLength = ctypes.sizeof(MEMORYSTATUSEX)
    ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(stat))
    total_gb = round(stat.ullTotalPhys / (1024**3), 2)
    avail_gb = round(stat.ullAvailPhys / (1024**3), 2)
    return {
        "supported": True,
        "memory_load_percent": int(stat.dwMemoryLoad),
        "total_gb": total_gb,
        "available_gb": avail_gb,
    }


def _get_local_ipv4() -> str:
    """Determine primary local LAN IPv4 address without sending external packets."""
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            sock.connect(("192.0.2.1", 80))
            return sock.getsockname()[0]
    except OSError:
        return "127.0.0.1"


def action_status() -> dict[str, Any]:
    """Collect safe host status summary."""
    uptime_seconds = None
    if os.name == "nt":
        uptime_seconds = int(ctypes.windll.kernel32.GetTickCount64() // 1000)
    return {
        "ok": True,
        "action": "status",
        "hostname": socket.gethostname(),
        "local_ip": _get_local_ipv4(),
        "os": f"{platform.system()} {platform.release()}",
        "uptime_seconds": uptime_seconds,
        "memory": _get_windows_memory_info(),
    }


def action_browser(
    url: str | None,
    search: str | None,
    allowlist: dict[str, Any],
    dry_run: bool = False,
) -> dict[str, Any]:
    """Open an allowlisted URL or web search in the default browser."""
    browser_cfg = allowlist.get("browser", {})
    allowed_schemes = browser_cfg.get("allowed_schemes", ["http", "https"])
    template = browser_cfg.get("search_url_template", "https://www.google.com/search?q={query}")

    if bool(url) == bool(search):
        raise ActionError("Provide exactly one of --url or --search.")

    target_url = (
        validate_url(url, allowed_schemes)
        if url is not None
        else build_search_url(search or "", template)
    )

    if not dry_run:
        opened = webbrowser.open(target_url, new=2)
        if not opened:
            raise ActionError(f"Failed to launch browser for URL: {target_url}")

    return {
        "ok": True,
        "action": "browser",
        "target_url": target_url,
        "dry_run": dry_run,
    }


def action_media(action: str, steps: int = 1, dry_run: bool = False) -> dict[str, Any]:
    """Trigger Windows media or volume virtual key events."""
    if action not in VK_MEDIA_CODES:
        raise ActionError(f"Unknown media action '{action}'. Valid: {sorted(VK_MEDIA_CODES)}")
    if not 1 <= steps <= 20:
        raise ActionError("--steps must be between 1 and 20.")

    repeat = steps if action in {"volume_up", "volume_down"} else 1
    vk = VK_MEDIA_CODES[action]

    if not dry_run:
        if os.name != "nt":
            raise ActionError("Media key injection requires Windows (os.name == 'nt').")
        user32 = ctypes.windll.user32
        for _ in range(repeat):
            user32.keybd_event(vk, 0, 0, 0)
            user32.keybd_event(vk, 0, KEYEVENTF_KEYUP, 0)

    return {
        "ok": True,
        "action": "media",
        "media_action": action,
        "repeat": repeat,
        "dry_run": dry_run,
    }


def action_app(name: str, allowlist: dict[str, Any], dry_run: bool = False) -> dict[str, Any]:
    """Launch an application strictly from the JSON allowlist."""
    apps = allowlist.get("apps", {})
    key = name.strip().lower()
    if key not in apps:
        raise ActionError(f"App '{name}' is not in allowlist. Allowed: {sorted(apps)}")

    entry = apps[key]
    exe = entry["executable"]
    resolved = shutil.which(exe)
    if resolved is None and entry.get("fallback"):
        exe = entry["fallback"]
        resolved = shutil.which(exe)

    cmd = [resolved or exe, *entry.get("args", [])]
    if not dry_run:
        if os.name != "nt":
            raise ActionError("Windows app launching requires Windows (os.name == 'nt').")
        subprocess.Popen(cmd, shell=False)

    return {
        "ok": True,
        "action": "app",
        "app_name": key,
        "command": cmd,
        "dry_run": dry_run,
    }


def action_power(
    action: str,
    allowlist: dict[str, Any],
    delay: int | None = None,
    confirm: bool = False,
    dry_run: bool = False,
) -> dict[str, Any]:
    """Execute Windows power/session commands with confirmation guards."""
    valid_actions = {"lock", "sleep", "display_off", "shutdown", "restart", "cancel_shutdown"}
    if action not in valid_actions:
        raise ActionError(f"Unknown power action '{action}'. Valid: {sorted(valid_actions)}")

    power_cfg = allowlist.get("power", {})
    requires_confirm = set(power_cfg.get("actions_requiring_confirm", ["shutdown", "restart"]))
    if action in requires_confirm and not confirm:
        raise ActionError(
            f"Power action '{action}' requires explicit --confirm flag."
        )

    effective_delay = (
        delay if delay is not None else int(power_cfg.get("default_shutdown_delay_seconds", 30))
    )
    min_delay = int(power_cfg.get("min_delay_seconds", 5))
    max_delay = int(power_cfg.get("max_delay_seconds", 3600))
    if action in {"shutdown", "restart"} and not (min_delay <= effective_delay <= max_delay):
        raise ActionError(f"--delay must be between {min_delay} and {max_delay} seconds.")

    detail = action
    if not dry_run:
        if os.name != "nt":
            raise ActionError("Windows power controls require Windows (os.name == 'nt').")
        if action == "lock":
            ctypes.windll.user32.LockWorkStation()
        elif action == "display_off":
            ctypes.windll.user32.SendMessageW(
                HWND_BROADCAST, WM_SYSCOMMAND, SC_MONITORPOWER, MONITOR_OFF
            )
        elif action == "sleep":
            subprocess.run(
                ["rundll32.exe", "powrprof.dll,SetSuspendState", "0,1,0"],
                check=True,
                shell=False,
            )
        elif action == "shutdown":
            subprocess.run(
                ["shutdown.exe", "/s", "/t", str(effective_delay)],
                check=True,
                shell=False,
            )
        elif action == "restart":
            subprocess.run(
                ["shutdown.exe", "/r", "/t", str(effective_delay)],
                check=True,
                shell=False,
            )
        elif action == "cancel_shutdown":
            subprocess.run(["shutdown.exe", "/a"], check=True, shell=False)

    return {
        "ok": True,
        "action": "power",
        "power_action": detail,
        "delay_seconds": effective_delay if action in {"shutdown", "restart"} else None,
        "dry_run": dry_run,
    }


def build_parser() -> argparse.ArgumentParser:
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument("--allowlist", type=Path, default=DEFAULT_ALLOWLIST_PATH)
    common.add_argument(
        "--dry-run",
        action="store_true",
        default=argparse.SUPPRESS,
        help="Validate without executing OS side effects.",
    )
    common.add_argument(
        "--json",
        action="store_true",
        default=argparse.SUPPRESS,
        help="Emit JSON output.",
    )

    parser = argparse.ArgumentParser(
        description="Allowlisted Windows PC control helper.",
        parents=[common],
    )
    parser.set_defaults(dry_run=False, json=False)

    sub = parser.add_subparsers(dest="command", required=True)

    sub.add_parser("status", parents=[common], help="Show local PC system info.")

    p_browser = sub.add_parser("browser", parents=[common], help="Open URL or search in default browser.")
    p_browser.add_argument("--url", help="HTTP/HTTPS URL to open.")
    p_browser.add_argument("--search", help="Search query to open in browser.")

    p_media = sub.add_parser("media", parents=[common], help="Adjust volume or playback.")
    p_media.add_argument("--action", required=True, choices=sorted(VK_MEDIA_CODES))
    p_media.add_argument("--steps", type=int, default=1)

    p_app = sub.add_parser("app", parents=[common], help="Launch an allowlisted app.")
    p_app.add_argument("--name", required=True)

    p_power = sub.add_parser("power", parents=[common], help="Session and power actions.")
    p_power.add_argument(
        "--action",
        required=True,
        choices=["lock", "sleep", "display_off", "shutdown", "restart", "cancel_shutdown"],
    )
    p_power.add_argument("--delay", type=int, default=None)
    p_power.add_argument("--confirm", action="store_true")
    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    allowlist = load_allowlist(args.allowlist)

    try:
        if args.command == "status":
            result = action_status()
        elif args.command == "browser":
            result = action_browser(args.url, args.search, allowlist, dry_run=args.dry_run)
        elif args.command == "media":
            result = action_media(args.action, steps=args.steps, dry_run=args.dry_run)
        elif args.command == "app":
            result = action_app(args.name, allowlist, dry_run=args.dry_run)
        elif args.command == "power":
            result = action_power(
                args.action,
                allowlist,
                delay=args.delay,
                confirm=args.confirm,
                dry_run=args.dry_run,
            )
        else:
            raise ActionError(f"Unsupported command: {args.command}")
    except ActionError as exc:
        payload = {"ok": False, "error": str(exc)}
        print(json.dumps(payload, ensure_ascii=False) if args.json else f"ERROR: {exc}")
        return 2

    if args.json:
        print(json.dumps(result, ensure_ascii=False))
    else:
        print(result)
    return 0


if __name__ == "__main__":
    sys.exit(main())
