#!/usr/bin/env python3
"""Committed US-110 marketing label suppression proof runner.

Launches the fresh packaged game on CombatTestMap with `-MordecaiMarketingCapture`
through `agent_bridge.Bridge.launch` (which enforces the fresh-build gate and
the 1920x1080 marketing DPI/resolution preflight), walks to TestDummy, attacks
with a real LMB click, and runs `capture_us090_marketing._label_proof` both
before and after the hit to prove world labels (`EnemyIndicator`, `NameTag`,
`actor_widgets`, `text_labels`) remain suppressed during marketing capture even
after aggro/damage.

Writes `<output-dir>/<commit_short>-label-proof.json`.
"""

import argparse
import datetime
import json
import os
import sys
import time

SCRIPTS_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, SCRIPTS_DIR)

import agent_bridge  # noqa: E402
import capture_us090_marketing  # noqa: E402
import playtest_boot  # noqa: E402
import playtest_kit as kit  # noqa: E402

DUMMY = "TestDummy"
DUMMY_MELEE_SPOT = (460.0, 600.0)
ENEMY_RADIUS = 3000.0


def _find_dummy(actors):
    for a in actors or ():
        if a.get("kind") != "enemy":
            continue
        label = str(a.get("label") or "")
        cls = str(a.get("class") or "")
        if DUMMY.lower() in label.lower() or DUMMY.lower() in cls.lower():
            return a
    return None


def _dummy_hp(state):
    d = _find_dummy((state or {}).get("actors"))
    cur = (d or {}).get("health", {}).get("current")
    return float(cur) if cur is not None else None


def run_proof(bridge, commit_short="unknown", map_path=playtest_boot.COMBAT_TEST_MAP):
    """Run before/after-hit marketing label proof through an open AgentBridge."""
    bridge.wait_until("game.experience!=null", timeout_s=20.0)
    bridge.walk_to(DUMMY_MELEE_SPOT[0], DUMMY_MELEE_SPOT[1], tol=55.0, timeout_s=18.0)
    bridge.wait(0.3)

    before_state = bridge.state(
        ("game", "player", "actors", "widgets"), radius=ENEMY_RADIUS
    )
    before_proof = capture_us090_marketing._label_proof(before_state)
    before_hp = _dummy_hp(before_state)

    kit.aim_world_positive_x(bridge)
    bridge.click(640, 120, button="Left")

    after_state = before_state
    after_hp = before_hp
    deadline = time.monotonic() + 3.0
    while time.monotonic() < deadline:
        st = bridge.state(
            ("game", "player", "actors", "widgets"), radius=ENEMY_RADIUS
        )
        after_state = st
        cur = _dummy_hp(st)
        if cur is not None and before_hp is not None and cur < before_hp:
            after_hp = cur
            break
        bridge.wait(0.08)

    after_proof = capture_us090_marketing._label_proof(after_state)
    hp_delta = (
        int(round(before_hp - after_hp))
        if (before_hp is not None and after_hp is not None)
        else 0
    )

    problems = []
    if not before_proof.get("passed"):
        problems.append(f"before_hit label proof failed: {before_proof}")
    if not after_proof.get("passed"):
        problems.append(f"after_hit label proof failed: {after_proof}")
    if hp_delta <= 0:
        problems.append(f"TestDummy HP did not drop on hit ({before_hp} -> {after_hp})")

    return {
        "schema": 1,
        "commit": commit_short,
        "map": map_path,
        "captured_at": datetime.datetime.now(datetime.timezone.utc).isoformat(),
        "passed": not problems,
        "problems": problems,
        "dummy_hp_before": before_hp,
        "dummy_hp_after": after_hp,
        "dummy_hp_delta": hp_delta,
        "before_hit": before_proof,
        "after_hit": after_proof,
    }


def parse_args(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--map", default=playtest_boot.COMBAT_TEST_MAP)
    parser.add_argument("--output-dir", default=None)
    parser.add_argument("--allow-stale", action="store_true")
    return parser.parse_args(argv)


def _load_build_info():
    path = playtest_boot.find_build_info(playtest_boot.DEFAULT_EXE)
    if not path or not os.path.isfile(path):
        return {}
    with open(path, encoding="utf-8") as handle:
        return json.load(handle)


def main(argv=None):
    args = parse_args(argv)
    info = _load_build_info()
    commit_full = str((info or {}).get("commit") or "unknown")
    commit_short = commit_full[:8] if commit_full != "unknown" else "unknown"

    ts = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    run_dir = args.output_dir or os.path.join(
        playtest_boot.PLAYTESTS_DIR, f"{ts}-marketing-label-proof"
    )
    os.makedirs(run_dir, exist_ok=True)
    proof_path = os.path.abspath(
        os.path.join(run_dir, f"{commit_short}-label-proof.json")
    )

    bridge = None
    try:
        bridge = agent_bridge.Bridge.launch(
            map=args.map,
            expect_experience=kit.DEFAULT_EXPERIENCE,
            run_suffix="marketing-label-proof",
            run_dir=run_dir,
            allow_stale=bool(args.allow_stale),
            extra_args=(
                "-MordecaiMarketingCapture",
                f"-ExecCmds={playtest_boot.quote_value('r.SetRes 1920x1080f')}",
            ),
        )
        bridge.wait(0.8)
        report = run_proof(bridge, commit_short=commit_short, map_path=args.map)
        report["commit_full"] = commit_full
        report["run_dir"] = os.path.abspath(run_dir)
        report["allow_stale"] = bool(args.allow_stale)
        with open(proof_path, "w", encoding="utf-8") as handle:
            json.dump(report, handle, indent=2)
            handle.write("\n")
        print(
            f"[MarketingProof] Wrote {proof_path} (passed={report['passed']})",
            flush=True,
        )
        if not report["passed"]:
            for problem in report["problems"]:
                print(f"[MarketingProof] FAIL: {problem}", file=sys.stderr)
            return 1
        return 0
    except agent_bridge.BridgeError as exc:
        print(f"[MarketingProof] ERROR ({exc.kind}): {exc}", file=sys.stderr)
        return 2 if exc.kind == "infra" else 1
    finally:
        if bridge is not None:
            bridge.close()


if __name__ == "__main__":
    sys.exit(main())
