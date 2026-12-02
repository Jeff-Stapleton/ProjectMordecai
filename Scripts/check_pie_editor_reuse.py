#!/usr/bin/env python3
"""Run the Tier 2 suites from issue #197 repeatedly in one editor process.

Each repetition gets a new PIE world.  Only the first command may launch the
editor; later commands require that same editor to still be running.
"""

import argparse
import os
import subprocess
import sys


SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
RUN_PIE_VERIFY = os.path.join(SCRIPT_DIR, "run_pie_verify.py")
AFFECTED_TESTS = ("defenses", "gamepad_jump", "hud", "magic")


def build_command(run_index):
    command = [
        sys.executable,
        RUN_PIE_VERIFY,
        "--tests",
        ",".join(AFFECTED_TESTS),
    ]
    if run_index > 1:
        command.append("--no-launch")
    return command


def run_reuse_check(runs=2, runner=subprocess.run):
    results = []
    for run_index in range(1, runs + 1):
        command = build_command(run_index)
        print(
            f"[PIE-Reuse] Run {run_index}/{runs}: {' '.join(command)}",
            flush=True,
        )
        result = runner(command)
        results.append(result.returncode)
        print(
            f"[PIE-Reuse] Run {run_index}/{runs} exit code: {result.returncode}",
            flush=True,
        )

    failed = [index for index, code in enumerate(results, start=1) if code != 0]
    if failed:
        print(f"[PIE-Reuse] FAIL: run(s) {failed} failed", flush=True)
        return 1
    print(f"[PIE-Reuse] PASS: all {runs} runs passed in one editor process", flush=True)
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(
        description="Repeat issue #197's affected Tier 2 suites in one editor process."
    )
    parser.add_argument(
        "--runs",
        type=int,
        default=2,
        choices=range(2, 4),
        metavar="{2,3}",
        help="number of fresh PIE sessions in the reused editor (default: 2)",
    )
    args = parser.parse_args(argv)
    return run_reuse_check(args.runs)


if __name__ == "__main__":
    sys.exit(main())
