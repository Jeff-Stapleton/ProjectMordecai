#!/usr/bin/env python3
"""Offline unit tests for Scripts/ue_engine_path.py."""

import json
import os
import sys
import tempfile
import unittest

SCRIPT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import ue_engine_path as uep  # noqa: E402


class TestResolveEngineDir(unittest.TestCase):
    def test_env_override_wins_when_present(self):
        with tempfile.TemporaryDirectory() as tmp:
            project = os.path.join(tmp, "ProjectMordecai")
            os.makedirs(project)
            override = os.path.join(tmp, "CustomUE")
            os.makedirs(override)
            got = uep.resolve_engine_dir(
                project,
                env={"MORDECAI_ENGINE_DIR": override},
                registry_lookup=lambda _: None,
            )
            self.assertEqual(got, os.path.normpath(override))

    def test_sibling_preferred_before_registry(self):
        with tempfile.TemporaryDirectory() as tmp:
            project = os.path.join(tmp, "ProjectMordecai")
            sibling = os.path.join(tmp, "UnrealEngine")
            os.makedirs(project)
            os.makedirs(sibling)
            got = uep.resolve_engine_dir(
                project,
                env={},
                registry_lookup=lambda _: os.path.join(tmp, "OtherUE"),
            )
            self.assertEqual(got, os.path.normpath(sibling))

    def test_uproject_association_registry_fallback(self):
        with tempfile.TemporaryDirectory() as tmp:
            project = os.path.join(tmp, "ProjectMordecai")
            reg_ue = os.path.join(tmp, "D_UnrealEngine")
            os.makedirs(project)
            os.makedirs(reg_ue)
            with open(os.path.join(project, "ProjectMordecai.uproject"), "w", encoding="utf-8") as f:
                json.dump({"EngineAssociation": "{TEST-GUID}"}, f)
            seen = []

            def fake_lookup(assoc):
                seen.append(assoc)
                return reg_ue

            got = uep.resolve_engine_dir(project, env={}, registry_lookup=fake_lookup)
            self.assertEqual(seen, ["{TEST-GUID}"])
            self.assertEqual(got, os.path.normpath(reg_ue))


if __name__ == "__main__":
    unittest.main()
