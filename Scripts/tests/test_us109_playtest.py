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
        self.assertEqual(self._check_status(report, "dialog_open_safe_default")[0], "PASS")
        self.assertEqual(self._check_status(report, "dialog_focus_nav_kbm")[0], "PASS")
        self.assertEqual(self._check_status(report, "dialog_back_cancels_kbm")[0], "PASS")
        self.assertEqual(self._check_status(report, "dialog_open_gamepad")[0], "PASS")
        self.assertEqual(self._check_status(report, "dialog_focus_and_back_gamepad")[0], "PASS")
        self.assertEqual(self._check_status(report, "dialog_confirm_safe_gamepad")[0], "PASS")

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
        self.assertEqual(self._check_status(report, "dialog_open_safe_default")[0], "FAIL")

    def test_dialogs_fails_on_wrong_default_focus(self):
        world = fb.FakeWorld(
            map="L_LyraFrontEnd",
            experience="B_LyraFrontEnd_Experience",
            enemies=(),
            pickups=(),
        )
        world.device_switching = True
        world.simulate_frontend_dialog = True
        world.frontend_dialog_initial_focus = 0
        code, report = self._run_script(us109_dialogs.Us109DialogsRun, world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "dialog_open_safe_default")
        self.assertEqual(status, "FAIL")
        self.assertIn("focused_index=0", detail)

    def test_dialogs_fails_when_back_does_not_cancel(self):
        world = fb.FakeWorld(
            map="L_LyraFrontEnd",
            experience="B_LyraFrontEnd_Experience",
            enemies=(),
            pickups=(),
        )
        world.device_switching = True
        world.simulate_frontend_dialog = True
        world.frontend_dialog_back_cancels = False
        code, report = self._run_script(us109_dialogs.Us109DialogsRun, world)
        self.assertEqual(code, kit.EXIT_FAIL)
        self.assertEqual(self._check_status(report, "dialog_back_cancels_kbm")[0], "FAIL")

    def test_dialogs_mutation_fails_when_title_wraps(self):
        world = fb.FakeWorld(
            map="L_LyraFrontEnd",
            experience="B_LyraFrontEnd_Experience",
            enemies=(),
            pickups=(),
        )
        world.device_switching = True
        world.simulate_frontend_dialog = True
        world.mordecai_frontend_title_wraps = True
        code, report = self._run_script(us109_dialogs.Us109DialogsRun, world)
        self.assertEqual(code, kit.EXIT_FAIL)
        status, detail = self._check_status(report, "title_no_wrap")
        self.assertEqual(status, "FAIL")
        self.assertIn("wrapped", detail)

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

    def test_inventory_geometry_helper_checks_centering_and_padding(self):
        # 1080p scale = 1.0: centered tag & 8/8 filter padding -> PASS
        good_tab = {
            "list_area_rect": [100, 200, 400, 400],
            "list_empty_tag_rect": [200, 380, 200, 40],
            "filter_rects": [
                [100, 100, 60, 30], [168, 100, 60, 30], [236, 100, 60, 30], [304, 100, 60, 30],
                [100, 138, 60, 30], [168, 138, 60, 30], [236, 138, 60, 30], [304, 138, 60, 30],
            ],
        }
        ok, _ = us109_inventory_cards.verify_empty_inventory_geometry(good_tab, viewport_h=1080.0)
        self.assertTrue(ok)

        # Bottom-pinned tag -> FAIL
        low_tag = dict(good_tab, list_empty_tag_rect=[200, 540, 200, 40])
        ok, detail = us109_inventory_cards.verify_empty_inventory_geometry(low_tag, viewport_h=1080.0)
        self.assertFalse(ok)
        self.assertIn("not centered", detail)

        # Wrong horizontal filter padding (2dp instead of 8dp) -> FAIL
        bad_pad = dict(
            good_tab,
            filter_rects=[
                [100, 100, 60, 30], [162, 100, 60, 30], [224, 100, 60, 30], [286, 100, 60, 30],
                [100, 138, 60, 30], [162, 138, 60, 30], [224, 138, 60, 30], [286, 138, 60, 30],
            ],
        )
        ok, detail = us109_inventory_cards.verify_empty_inventory_geometry(bad_pad, viewport_h=1080.0)
        self.assertFalse(ok)
        self.assertIn("horizontal padding", detail)

    def test_dialog_hint_bar_inside_plate_geometry(self):
        good_dlg = {
            "plate_rect": [320, 220, 640, 320],
            "hint_bar_rect": [460, 485, 360, 34],
        }
        ok, _ = us109_dialogs.verify_dialog_hint_bar_geometry(good_dlg)
        self.assertTrue(ok)

        outside_dlg = {
            "plate_rect": [320, 220, 640, 280],
            "hint_bar_rect": [460, 524, 360, 34],
        }
        ok, detail = us109_dialogs.verify_dialog_hint_bar_geometry(outside_dlg)
        self.assertFalse(ok)
        self.assertIn("outside plate_rect", detail)

        missing_dlg = {"plate_rect": [320, 220, 640, 280]}
        ok, detail = us109_dialogs.verify_dialog_hint_bar_geometry(missing_dlg)
        self.assertFalse(ok)
        self.assertIn("hint_bar_rect missing", detail)

    def test_item_card_last_text_inside_card_geometry(self):
        good_card = {
            "item_card": {
                "card_rect": [740, 220, 320, 400],
                "last_text": "An amulet of unknown power.",
                "last_text_rect": [762, 550, 276, 48],
                "all_texts_inside_card": True,
            }
        }
        ok, _ = us109_inventory_cards.verify_item_card_text_bounds(good_card)
        self.assertTrue(ok)

        clipped_card = {
            "item_card": {
                "card_rect": [740, 220, 320, 360],
                "last_text": "A humming charm sealed with arcane wax.",
                "last_text_rect": [762, 550, 276, 52],
                "all_texts_inside_card": False,
            }
        }
        ok, detail = us109_inventory_cards.verify_item_card_text_bounds(clipped_card)
        self.assertFalse(ok)
        self.assertIn("clipped outside card_rect", detail)

        missing_meta = {"rect": [740, 220, 320, 400]}
        ok, detail = us109_inventory_cards.verify_item_card_text_bounds(missing_meta)
        self.assertFalse(ok)
        self.assertIn("missing item_card geometry", detail)


if __name__ == "__main__":
    unittest.main()
