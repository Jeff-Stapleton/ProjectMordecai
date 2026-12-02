"""Offline contract for the Tier 2 editor-reuse regression check."""

import os
import sys
import unittest
from unittest import mock


SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if SCRIPTS not in sys.path:
    sys.path.insert(0, SCRIPTS)

import check_pie_editor_reuse as reuse  # noqa: E402


class TestPieEditorReuseCheck(unittest.TestCase):
    def test_runs_affected_suites_twice_in_one_editor(self):
        commands = []

        def fake_run(command):
            commands.append(command)
            return mock.Mock(returncode=0)

        self.assertEqual(reuse.run_reuse_check(runs=2, runner=fake_run), 0)
        self.assertEqual(len(commands), 2)
        for command in commands:
            self.assertEqual(
                command[command.index("--tests") + 1],
                ",".join(reuse.AFFECTED_TESTS),
            )
        self.assertNotIn("--no-launch", commands[0])
        self.assertIn("--no-launch", commands[1])

    def test_runs_every_repetition_and_fails_if_any_run_fails(self):
        results = iter((mock.Mock(returncode=1), mock.Mock(returncode=0)))
        runner = mock.Mock(side_effect=lambda command: next(results))

        self.assertEqual(reuse.run_reuse_check(runs=2, runner=runner), 1)
        self.assertEqual(runner.call_count, 2)


if __name__ == "__main__":
    unittest.main()
