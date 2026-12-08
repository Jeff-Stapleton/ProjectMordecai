"""Offline unit tests for US-109 Tier 4 playtest scripts (dialogs + inventory cards)."""

import json
import os
import sys
import tempfile
import unittest

TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
SCRIPTS_DIR = os.path.dirname(TESTS_DIR)
PLAYTESTS_DIR = os.path.join(SCRIPTS_DIR, "playtests")
for p in (SCRIPTS_DIR, PLAYTESTS_DIR, TESTS_DIR):
    if p not in sys.path:
        sys.path.insert(0, p)

import fake_bridge as fb  # noqa: E402
import playtest_kit as kit  # noqa: E402
import us109_dialogs  # noqa: E402
import us109_inventory_cards  # noqa: E402


class TestUs109Playtests(unittest.TestCase):
    def _run_script(self, run_cls, world):
        with fb.FakeBridgeServer(world) as srv, tempfile.TemporaryDirectory() as tmp:
            code = kit.main(
                run_cls,
                [
                    "--attach-port", str(srv.port),
                    "--token", srv.token,
                    "--run-dir", tmp,
                ],
            )
            report_path = os.path.join(tmp, "report.json")
            report = None
            if os.path.isfile(report_path):
                with open(report_path, encoding="utf-8") as fh:
                    report = json.load(fh)
            return code, report

    def _check_status(self, report, check_name):
        for c in (report or {}).get("checks") or []:
            if c.get("name") == check_name:
                return c.get("status"), c.get("detail") or ""
        return None, ""

    def test_dialogs_passes_on_fake_bridge(self):
        world = fb.FakeWorld(
            map="L_LyraFrontEnd",
            experience="B_LyraFrontEnd_Experience",
            enemies=(),
            pickups=(),
        )
        world.device_switching = True
        world.simulate_frontend_dialog = True
        code, report = self._run_script(us109_dialogs.Us109DialogsRun, world)
        self.assertEqual(code, kit.EXIT_PASS)
        self.assertEqual(self._check_status(report, "dialog_open_safe_default_kbm")[0], "PASS")
        self.assertEqual(self._check_status(report, "dialog_focus_nav_kbm")[0], "PASS")
        self.assertEqual(self._check_status(report, "dialog_back_cancels_kbm")[0], "PASS")
        self.assertEqual(self._check_status(report, "dialog_open_gamepad")[0], "PASS")
        self.assertEqual(self._check_status(report, "dialog_focus_and_back_gamepad")[0], "PASS")

    def test_dialogs_fails_when_dialog_does_not_open(self):
        world = fb.FakeWorld(
            map="L_LyraFrontEnd",
            experience="B_LyraFrontEnd_Experience",
            enemies=(),
            pickups=(),
        )
        world.device_switching = True
        world.simulate_frontend_dialog = False
        code, report = self._run_script(us109_dialogs.Us109DialogsRun, world)
        self.assertEqual(code, kit.EXIT_FAIL)
        self.assertEqual(self._check_status(report, "dialog_open_safe_default_kbm")[0], "FAIL")

    def test_inventory_cards_passes_on_fake_bridge(self):
        world = fb.FakeWorld(
            map=kit.DEFAULT_MAP,
            experience=kit.DEFAULT_EXPERIENCE,
            enemies=(),
        )
        world.simulate_item_card = True
        code, report = self._run_script(us109_inventory_cards.Us109InventoryCardsRun, world)
        self.assertEqual(code, kit.EXIT_PASS)
        self.assertEqual(self._check_status(report, "empty_inventory_polish")[0], "PASS")
        self.assertEqual(self._check_status(report, "item_card_unidentified")[0], "PASS")
        self.assertEqual(self._check_status(report, "item_card_identified")[0], "PASS")
        self.assertEqual(self._check_status(report, "item_card_filter_empty")[0], "PASS")

    def test_inventory_cards_fails_when_card_missing(self):
        world = fb.FakeWorld(
            map=kit.DEFAULT_MAP,
            experience=kit.DEFAULT_EXPERIENCE,
            enemies=(),
        )
        world.simulate_item_card = False
        code, report = self._run_script(us109_inventory_cards.Us109InventoryCardsRun, world)
        self.assertEqual(code, kit.EXIT_FAIL)
        self.assertEqual(self._check_status(report, "empty_inventory_polish")[0], "FAIL")


if __name__ == "__main__":
    unittest.main()
