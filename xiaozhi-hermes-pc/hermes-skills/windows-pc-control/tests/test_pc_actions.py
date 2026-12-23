import sys
import unittest
from pathlib import Path

SCRIPTS_DIR = Path(__file__).resolve().parent.parent / "scripts"
sys.path.insert(0, str(SCRIPTS_DIR))

import pc_actions  # noqa: E402


class TestWindowsPcControl(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.allowlist = pc_actions.load_allowlist()

    def test_status_returns_basic_fields(self):
        res = pc_actions.action_status()
        self.assertTrue(res["ok"])
        self.assertEqual(res["action"], "status")
        self.assertTrue(res["hostname"])
        self.assertTrue(res["local_ip"])

    def test_browser_allows_https_and_search_dry_run(self):
        res = pc_actions.action_browser("https://example.com", None, self.allowlist, dry_run=True)
        self.assertEqual(res["target_url"], "https://example.com")

        search_res = pc_actions.action_browser(None, "esp32 s3", self.allowlist, dry_run=True)
        self.assertIn("q=esp32+s3", search_res["target_url"])

    def test_browser_rejects_disallowed_schemes(self):
        for bad_url in ["file:///C:/Windows/System32", "javascript:alert(1)", "cmd://calc"]:
            with self.assertRaises(pc_actions.ActionError):
                pc_actions.action_browser(bad_url, None, self.allowlist, dry_run=True)

    def test_app_allowlist_enforcement(self):
        ok_res = pc_actions.action_app("notepad", self.allowlist, dry_run=True)
        self.assertTrue(ok_res["ok"])
        with self.assertRaises(pc_actions.ActionError):
            pc_actions.action_app("powershell", self.allowlist, dry_run=True)

    def test_power_requires_confirm_for_shutdown_and_restart(self):
        with self.assertRaises(pc_actions.ActionError):
            pc_actions.action_power("shutdown", self.allowlist, dry_run=True)
        with self.assertRaises(pc_actions.ActionError):
            pc_actions.action_power("restart", self.allowlist, dry_run=True)

        ok_shutdown = pc_actions.action_power(
            "shutdown", self.allowlist, delay=30, confirm=True, dry_run=True
        )
        self.assertEqual(ok_shutdown["delay_seconds"], 30)

        ok_lock = pc_actions.action_power("lock", self.allowlist, dry_run=True)
        self.assertEqual(ok_lock["power_action"], "lock")

    def test_media_bounds(self):
        res = pc_actions.action_media("volume_up", steps=5, dry_run=True)
        self.assertEqual(res["repeat"], 5)
        with self.assertRaises(pc_actions.ActionError):
            pc_actions.action_media("volume_up", steps=25, dry_run=True)

    def test_cli_flags_accepted_after_subcommand(self):
        parser = pc_actions.build_parser()
        args = parser.parse_args(["browser", "--url", "https://example.com", "--dry-run", "--json"])
        self.assertTrue(args.dry_run)
        self.assertTrue(args.json)
        self.assertEqual(pc_actions.main(["status", "--json"]), 0)


if __name__ == "__main__":
    unittest.main()
