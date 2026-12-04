"""Static source-contract tests for Issue #208 Shipping marketing-capture gates."""

import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCE_ROOT = os.path.join(ROOT, "Source")
TESTS_ROOT = os.path.join(SOURCE_ROOT, "LyraGame", "Tests")

CAPTURE_SUBSYSTEM_H = os.path.join(
    SOURCE_ROOT, "LyraGame", "Mordecai", "Playtest", "MordecaiPlaytestCaptureSubsystem.h"
)
EXPECTED_HELPER_CALLERS = (
    os.path.join(SOURCE_ROOT, "LyraGame", "Mordecai", "UI", "MordecaiEnemyIndicatorComponent.cpp"),
    os.path.join(SOURCE_ROOT, "LyraGame", "Mordecai", "Camera", "MordecaiCameraMode_Diorama.cpp"),
    os.path.join(SOURCE_ROOT, "LyraGame", "Mordecai", "Enemy", "MordecaiEnemyCharacter.cpp"),
    os.path.join(SOURCE_ROOT, "LyraGame", "Mordecai", "MordecaiCharacter.cpp"),
    os.path.join(SOURCE_ROOT, "LyraGame", "Mordecai", "Playtest", "MordecaiAgentBridgeState.cpp"),
    os.path.join(SOURCE_ROOT, "LyraGame", "Mordecai", "Playtest", "MordecaiPlaytestCaptureSubsystem.cpp"),
)
DIORAMA_CPP = os.path.join(
    SOURCE_ROOT, "LyraGame", "Mordecai", "Camera", "MordecaiCameraMode_Diorama.cpp"
)
ENEMY_CPP = os.path.join(
    SOURCE_ROOT, "LyraGame", "Mordecai", "Enemy", "MordecaiEnemyCharacter.cpp"
)

MARKETING_FLAG_RE = re.compile(r'TEXT\(\s*"(MordecaiMarketing[^"]*)"\s*\)')
DIRECTIVE_RE = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)$")


def _strip_comments_preserve_lines(text):
    """Replace C/C++ comments with spaces while preserving line numbers."""
    result = []
    i = 0
    n = len(text)
    in_string = False
    while i < n:
        ch = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if in_string:
            result.append(ch)
            if ch == "\\" and i + 1 < n:
                result.append(nxt)
                i += 2
                continue
            if ch == '"':
                in_string = False
            i += 1
        elif ch == '"':
            in_string = True
            result.append(ch)
            i += 1
        elif ch == "/" and nxt == "/":
            while i < n and text[i] != "\n":
                result.append(" ")
                i += 1
        elif ch == "/" and nxt == "*":
            result.append("  ")
            i += 2
            while i < n:
                if text[i] == "*" and i + 1 < n and text[i + 1] == "/":
                    result.append("  ")
                    i += 2
                    break
                result.append("\n" if text[i] == "\n" else " ")
                i += 1
        else:
            result.append(ch)
            i += 1
    return "".join(result)


def _eval_shipping_condition(directive, expr):
    """Evaluate a preprocessor condition when UE_BUILD_SHIPPING == 1.

    Returns True (definitely active in Shipping), False (definitely stripped
    in Shipping), or None (unknown; caller treats conservatively as active).
    """
    cleaned = re.sub(r"\s+", " ", expr.strip())
    if directive == "ifdef":
        if cleaned == "UE_BUILD_SHIPPING":
            return True
        return None
    if directive == "ifndef":
        if cleaned == "UE_BUILD_SHIPPING":
            return False
        return None
    # Strip outer parens for simple conditions
    while cleaned.startswith("(") and cleaned.endswith(")"):
        cleaned = cleaned[1:-1].strip()
    if cleaned in ("UE_BUILD_SHIPPING", "UE_BUILD_SHIPPING == 1", "1 == UE_BUILD_SHIPPING"):
        return True
    if cleaned in ("!UE_BUILD_SHIPPING", "UE_BUILD_SHIPPING == 0", "0 == UE_BUILD_SHIPPING"):
        return False
    # Handle conjunctive guards like "!UE_BUILD_SHIPPING && ..."
    if re.search(r"(^|&&\s*)!\s*UE_BUILD_SHIPPING(\s*&&|$)", cleaned):
        return False
    return None


def find_ungated_marketing_flags_in_text(text):
    """Return list of (line_no, flag_name, line_text) reachable when UE_BUILD_SHIPPING == 1."""
    cleaned = _strip_comments_preserve_lines(text)
    raw_lines = text.splitlines()
    # Stack entries: [parent_active, current_active, definitely_taken_earlier]
    stack = []
    findings = []

    def is_active():
        return all(frame[1] for frame in stack)

    for line_no, line in enumerate(cleaned.splitlines(), 1):
        match = DIRECTIVE_RE.match(line)
        if match:
            directive, rest = match.group(1), match.group(2)
            if directive in ("if", "ifdef", "ifndef"):
                parent = is_active()
                val = _eval_shipping_condition(directive, rest)
                active = parent and (val is not False)
                taken = (val is True)
                stack.append([parent, active, taken])
            elif directive == "elif" and stack:
                parent, _, taken = stack[-1]
                if taken:
                    stack[-1][1] = False
                else:
                    val = _eval_shipping_condition("if", rest)
                    stack[-1][1] = parent and (val is not False)
                    if val is True:
                        stack[-1][2] = True
            elif directive == "else" and stack:
                parent, _, taken = stack[-1]
                stack[-1][1] = parent and (not taken)
                stack[-1][2] = True
            elif directive == "endif" and stack:
                stack.pop()
            continue

        if not is_active():
            continue

        for flag_match in MARKETING_FLAG_RE.finditer(line):
            findings.append((line_no, flag_match.group(1), raw_lines[line_no - 1].strip()))
    return findings


def iter_non_test_source_files():
    for dirpath, _, filenames in os.walk(SOURCE_ROOT):
        abs_dir = os.path.abspath(dirpath)
        if abs_dir == os.path.abspath(TESTS_ROOT) or abs_dir.startswith(
            os.path.abspath(TESTS_ROOT) + os.sep
        ):
            continue
        for name in sorted(filenames):
            if name.endswith((".h", ".cpp")):
                yield os.path.join(dirpath, name)


class Issue208MarketingShippingGateTests(unittest.TestCase):
    def test_analyzer_flags_ungated_and_allows_shipping_gated_snippets(self):
        ungated = 'bool b = FParse::Param(FCommandLine::Get(), TEXT("MordecaiMarketingCapture"));\n'
        self.assertEqual(len(find_ungated_marketing_flags_in_text(ungated)), 1)

        gated_not_shipping = (
            "#if !UE_BUILD_SHIPPING\n"
            'bool b = FParse::Param(FCommandLine::Get(), TEXT("MordecaiMarketingCapture"));\n'
            "#endif\n"
        )
        self.assertEqual(find_ungated_marketing_flags_in_text(gated_not_shipping), [])

        gated_else = (
            "#if UE_BUILD_SHIPPING\n"
            "return false;\n"
            "#else\n"
            'return FParse::Param(FCommandLine::Get(), TEXT("MordecaiMarketingCapture"));\n'
            "#endif\n"
        )
        self.assertEqual(find_ungated_marketing_flags_in_text(gated_else), [])

    def test_all_marketing_flags_in_source_are_shipping_gated(self):
        violations = []
        for path in iter_non_test_source_files():
            with open(path, "r", encoding="utf-8", errors="replace") as stream:
                text = stream.read()
            if "MordecaiMarketing" not in text:
                continue
            for line_no, flag, snippet in find_ungated_marketing_flags_in_text(text):
                rel = os.path.relpath(path, ROOT).replace("\\", "/")
                violations.append(f"{rel}:{line_no} ({flag}): {snippet}")
        self.assertEqual(
            violations,
            [],
            "Found MordecaiMarketing* flag reader(s) reachable in UE_BUILD_SHIPPING:\n"
            + "\n".join(violations),
        )

    def test_marketing_capture_readers_share_one_shipping_gated_helper(self):
        with open(CAPTURE_SUBSYSTEM_H, "r", encoding="utf-8") as stream:
            header = stream.read()
        self.assertIn(
            "IsMarketingCaptureRequested(",
            header,
            "MordecaiPlaytestCaptureSubsystem.h must declare the shared IsMarketingCaptureRequested helper",
        )
        self.assertEqual(
            find_ungated_marketing_flags_in_text(header),
            [],
            "Shared helper in MordecaiPlaytestCaptureSubsystem.h must gate MordecaiMarketingCapture out of Shipping",
        )

        # No non-test source file outside the shared helper header should parse
        # TEXT("MordecaiMarketingCapture") directly.
        direct_readers = []
        for path in iter_non_test_source_files():
            if os.path.abspath(path) == os.path.abspath(CAPTURE_SUBSYSTEM_H):
                continue
            with open(path, "r", encoding="utf-8", errors="replace") as stream:
                cleaned = _strip_comments_preserve_lines(stream.read())
            for line_no, line in enumerate(cleaned.splitlines(), 1):
                if 'TEXT("MordecaiMarketingCapture")' in line:
                    rel = os.path.relpath(path, ROOT).replace("\\", "/")
                    direct_readers.append(f"{rel}:{line_no}")
        self.assertEqual(
            direct_readers,
            [],
            "All MordecaiMarketingCapture readers must go through FMordecaiPlaytestCaptureConfig::IsMarketingCaptureRequested: "
            + ", ".join(direct_readers),
        )

        for caller in EXPECTED_HELPER_CALLERS:
            with open(caller, "r", encoding="utf-8") as stream:
                text = stream.read()
            rel = os.path.relpath(caller, ROOT).replace("\\", "/")
            self.assertIn(
                "IsMarketingCaptureRequested(",
                text,
                f"{rel} should call the shared IsMarketingCaptureRequested helper",
            )

    def test_no_tautological_marketing_shipping_static_asserts(self):
        for path in (DIORAMA_CPP, ENEMY_CPP):
            with open(path, "r", encoding="utf-8") as stream:
                text = stream.read()
            rel = os.path.relpath(path, ROOT).replace("\\", "/")
            self.assertNotIn(
                "MarketingCaptureSupported",
                text,
                f"{rel} still contains the tautological PR #207 marketing capture static_assert",
            )
            self.assertNotIn(
                "static_assert(!UE_BUILD_SHIPPING",
                text,
                f"{rel} still contains the tautological PR #207 static_assert",
            )


if __name__ == "__main__":
    unittest.main()
