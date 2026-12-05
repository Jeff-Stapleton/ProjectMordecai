"""Static source-contract tests for Issue #208 Shipping marketing-capture gates."""

import os
import re
import sys
import tempfile
import unittest
from unittest import mock

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCE_ROOT = os.path.join(ROOT, "Source")
PLUGINS_ROOT = os.path.join(ROOT, "Plugins")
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

MARKETING_FLAG_RE = re.compile(r'"(MordecaiMarketing[^"]*)"')
MARKETING_CAPTURE_LITERAL_RE = re.compile(r'"MordecaiMarketingCapture"')
DIRECTIVE_RE = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)$")


def _strip_comments_preserve_lines(text):
    """Replace C/C++ comments with spaces while preserving line numbers."""
    result = []
    i = 0
    n = len(text)
    in_string = False
    in_char = False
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
        elif in_char:
            result.append(ch)
            if ch == "\\" and i + 1 < n:
                result.append(nxt)
                i += 2
                continue
            if ch == "'":
                in_char = False
            i += 1
        elif ch == '"':
            in_string = True
            result.append(ch)
            i += 1
        elif ch == "'":
            in_char = True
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


def _strip_matching_outer_parens(expr):
    """Strip outer parentheses only when the opening '(' closes at the final ')'."""
    s = expr.strip()
    while len(s) >= 2 and s[0] == "(" and s[-1] == ")":
        depth = 0
        closes_at_end = True
        for idx, ch in enumerate(s):
            if ch == "(":
                depth += 1
            elif ch == ")":
                depth -= 1
                if depth == 0 and idx != len(s) - 1:
                    closes_at_end = False
                    break
        if depth == 0 and closes_at_end:
            s = s[1:-1].strip()
        else:
            break
    return s


def _split_top_level(expr, op):
    """Split expr on two-character operator op ('||' or '&&') at paren depth 0."""
    parts = []
    depth = 0
    start = 0
    i = 0
    n = len(expr)
    while i < n:
        ch = expr[i]
        if ch == "(":
            depth += 1
            i += 1
        elif ch == ")":
            depth -= 1
            i += 1
        elif depth == 0 and expr[i : i + len(op)] == op:
            parts.append(expr[start:i].strip())
            i += len(op)
            start = i
        else:
            i += 1
    parts.append(expr[start:].strip())
    return parts


def _eval_shipping_expr(expr):
    """Evaluate a C preprocessor boolean expression when UE_BUILD_SHIPPING == 1.

    Returns True (active in Shipping), False (stripped in Shipping), or None
    (unknown; caller conservatively treats None as active in Shipping).
    """
    cleaned = _strip_matching_outer_parens(re.sub(r"\s+", " ", expr.strip()))
    if not cleaned:
        return None

    # Lowest precedence: logical OR (||). Active if any branch is True;
    # stripped only if every branch is definitely False.
    or_parts = _split_top_level(cleaned, "||")
    if len(or_parts) > 1:
        vals = [_eval_shipping_expr(p) for p in or_parts]
        if any(v is True for v in vals):
            return True
        if all(v is False for v in vals):
            return False
        return None

    # Next precedence: logical AND (&&). Stripped if any branch is False;
    # active if every branch is True.
    and_parts = _split_top_level(cleaned, "&&")
    if len(and_parts) > 1:
        vals = [_eval_shipping_expr(p) for p in and_parts]
        if any(v is False for v in vals):
            return False
        if all(v is True for v in vals):
            return True
        return None

    # Unary logical NOT (only when applied to the entire atom/parenthesized group).
    if cleaned.startswith("!"):
        inner = _eval_shipping_expr(cleaned[1:])
        return None if inner is None else (not inner)

    if cleaned in (
        "UE_BUILD_SHIPPING",
        "UE_BUILD_SHIPPING == 1",
        "1 == UE_BUILD_SHIPPING",
        "UE_BUILD_SHIPPING != 0",
        "0 != UE_BUILD_SHIPPING",
    ):
        return True
    if cleaned in (
        "UE_BUILD_SHIPPING == 0",
        "0 == UE_BUILD_SHIPPING",
        "UE_BUILD_SHIPPING != 1",
        "1 != UE_BUILD_SHIPPING",
    ):
        return False
    return None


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
    return _eval_shipping_expr(cleaned)


def _iter_logical_lines(cleaned_text):
    """Yield (start_line_no, logical_line) joining C/C++ backslash-continued lines."""
    lines = cleaned_text.splitlines()
    i = 0
    n = len(lines)
    while i < n:
        start_no = i + 1
        buf = lines[i]
        while buf.rstrip().endswith("\\") and i + 1 < n:
            stripped = buf.rstrip()
            buf = stripped[:-1] + " " + lines[i + 1]
            i += 1
        yield start_no, buf
        i += 1


def find_ungated_marketing_flags_in_text(text):
    """Return list of (line_no, flag_name, line_text) reachable when UE_BUILD_SHIPPING == 1."""
    cleaned = _strip_comments_preserve_lines(text)
    raw_lines = text.splitlines()
    # Stack entries: [parent_active, current_active, definitely_taken_earlier]
    stack = []
    findings = []

    def is_active():
        return all(frame[1] for frame in stack)

    for line_no, line in _iter_logical_lines(cleaned):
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
    roots = [SOURCE_ROOT]
    if os.path.isdir(PLUGINS_ROOT):
        for dirpath, dirnames, _ in os.walk(PLUGINS_ROOT):
            if os.path.basename(dirpath) == "Source":
                roots.append(dirpath)
                dirnames[:] = []

    abs_tests_root = os.path.abspath(TESTS_ROOT)
    for root in roots:
        for dirpath, dirnames, filenames in os.walk(root):
            abs_dir = os.path.abspath(dirpath)
            if (
                abs_dir == abs_tests_root
                or abs_dir.startswith(abs_tests_root + os.sep)
                or os.path.basename(abs_dir) == "Tests"
            ):
                dirnames[:] = []
                continue
            for name in sorted(filenames):
                if name.endswith((".h", ".cpp")):
                    yield os.path.join(dirpath, name)


class Issue208MarketingShippingGateTests(unittest.TestCase):
    def test_analyzer_flags_ungated_and_allows_shipping_gated_snippets(self):
        ungated = 'bool b = FParse::Param(FCommandLine::Get(), TEXT("MordecaiMarketingCapture"));\n'
        self.assertEqual(len(find_ungated_marketing_flags_in_text(ungated)), 1)

        multiline_text = (
            "bool b = FParse::Param(\n"
            "    FCommandLine::Get(),\n"
            '    TEXT(\n        "MordecaiMarketingCapture"\n    ));\n'
        )
        self.assertEqual(len(find_ungated_marketing_flags_in_text(multiline_text)), 1)

        bare_literal = 'const char* s = "MordecaiMarketingCapture";\n'
        self.assertEqual(len(find_ungated_marketing_flags_in_text(bare_literal)), 1)

        char_literal_then_comment = (
            "char q = '\"';\n"
            '// TEXT("MordecaiMarketingCapture") in comment must be ignored\n'
        )
        self.assertEqual(find_ungated_marketing_flags_in_text(char_literal_then_comment), [])

        gated_not_shipping = (
            "#if !UE_BUILD_SHIPPING\n"
            'bool b = FParse::Param(FCommandLine::Get(), TEXT("MordecaiMarketingCapture"));\n'
            "#endif\n"
        )
        self.assertEqual(find_ungated_marketing_flags_in_text(gated_not_shipping), [])

        gated_conjunction = (
            "#if !UE_BUILD_SHIPPING && WITH_EDITOR\n"
            'bool b = FParse::Param(FCommandLine::Get(), TEXT("MordecaiMarketingCapture"));\n'
            "#endif\n"
        )
        self.assertEqual(find_ungated_marketing_flags_in_text(gated_conjunction), [])

        gated_else = (
            "#if UE_BUILD_SHIPPING\n"
            "return false;\n"
            "#else\n"
            'return FParse::Param(FCommandLine::Get(), TEXT("MordecaiMarketingCapture"));\n'
            "#endif\n"
        )
        self.assertEqual(find_ungated_marketing_flags_in_text(gated_else), [])

        # Regression: disjunction (||) makes block reachable in Shipping even if first clause has !UE_BUILD_SHIPPING.
        ungated_disjunction = (
            "#if !UE_BUILD_SHIPPING && FOO || BAR\n"
            'bool b = FParse::Param(FCommandLine::Get(), TEXT("MordecaiMarketingCapture"));\n'
            "#endif\n"
        )
        self.assertEqual(len(find_ungated_marketing_flags_in_text(ungated_disjunction)), 1)

        # Regression: unbalanced outer paren stripping must not corrupt (!UE_BUILD_SHIPPING && FOO) || (BAR).
        ungated_grouped_disjunction = (
            "#if (!UE_BUILD_SHIPPING && FOO) || (BAR)\n"
            'bool b = FParse::Param(FCommandLine::Get(), TEXT("MordecaiMarketingCapture"));\n'
            "#endif\n"
        )
        self.assertEqual(len(find_ungated_marketing_flags_in_text(ungated_grouped_disjunction)), 1)

        # Regression: backslash-continued #if lines must be joined before evaluation.
        ungated_continued_if = (
            "#if !UE_BUILD_SHIPPING && \\\n"
            "    FOO || BAR\n"
            'bool b = FParse::Param(FCommandLine::Get(), TEXT("MordecaiMarketingCapture"));\n'
            "#endif\n"
        )
        self.assertEqual(len(find_ungated_marketing_flags_in_text(ungated_continued_if)), 1)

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
        # "MordecaiMarketingCapture" directly.
        direct_readers = []
        for path in iter_non_test_source_files():
            if os.path.abspath(path) == os.path.abspath(CAPTURE_SUBSYSTEM_H):
                continue
            with open(path, "r", encoding="utf-8", errors="replace") as stream:
                cleaned = _strip_comments_preserve_lines(stream.read())
            for line_no, line in enumerate(cleaned.splitlines(), 1):
                if MARKETING_CAPTURE_LITERAL_RE.search(line):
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

    def _scan_temp_source_tree(self, files_by_rel_path):
        """Write files into a temp Source/ tree and scan with the module's real iterator + analyzer."""
        with tempfile.TemporaryDirectory() as tmp:
            src_root = os.path.join(tmp, "Source")
            plugins_root = os.path.join(tmp, "Plugins")
            tests_root = os.path.join(src_root, "LyraGame", "Tests")
            os.makedirs(src_root, exist_ok=True)
            for rel, content in files_by_rel_path.items():
                full = os.path.join(tmp, rel)
                os.makedirs(os.path.dirname(full), exist_ok=True)
                with open(full, "w", encoding="utf-8") as stream:
                    stream.write(content)
            mod = sys.modules[__name__]
            iterator = getattr(mod, "iter_source_files", iter_non_test_source_files)
            findings = []
            with mock.patch.object(mod, "SOURCE_ROOT", src_root), \
                 mock.patch.object(mod, "PLUGINS_ROOT", plugins_root), \
                 mock.patch.object(mod, "TESTS_ROOT", tests_root, create=True):
                for path in iterator():
                    with open(path, "r", encoding="utf-8", errors="replace") as stream:
                        text = stream.read()
                    for line_no, flag, snippet in find_ungated_marketing_flags_in_text(text):
                        rel = os.path.relpath(path, tmp).replace("\\", "/")
                        findings.append((rel, line_no, flag, snippet))
            return findings

    def test_mutation_lowercase_marketing_flag_is_caught(self):
        findings = self._scan_temp_source_tree(
            {
                "Source/Game/Lower.cpp": (
                    'bool b1 = FParse::Param(FCommandLine::Get(), TEXT("mordecaimarketingcapture"));\n'
                    'bool b2 = FParse::Param(FCommandLine::Get(), TEXT("marketingframecapture"));\n'
                )
            }
        )
        self.assertEqual(len(findings), 2, f"Expected lowercase readers to be caught, got: {findings}")

    def test_mutation_leading_dash_or_slash_value_or_contains_is_caught(self):
        findings = self._scan_temp_source_tree(
            {
                "Source/Game/Prefix.cpp": (
                    'FString Val;\n'
                    'FParse::Value(FCommandLine::Get(), TEXT("-MordecaiMarketingCapture"), Val);\n'
                    'bool b1 = FString(FCommandLine::Get()).Contains(TEXT("/MordecaiMarketingCapture"));\n'
                    'int32 Lim = 0;\n'
                    'FParse::Value(FCommandLine::Get(), TEXT("-MarketingFrameLimit="), Lim);\n'
                )
            }
        )
        self.assertEqual(len(findings), 3, f"Expected -/ prefixed readers to be caught, got: {findings}")

    def test_mutation_adjacent_literal_concat_and_raw_strings_are_caught(self):
        findings = self._scan_temp_source_tree(
            {
                "Source/Game/Tricky.cpp": (
                    'bool b1 = FParse::Param(Cmd, TEXT("Mordecai" "MarketingCapture"));\n'
                    'bool b2 = FParse::Param(Cmd, TEXT("Marketing") TEXT("FrameCapture"));\n'
                    'bool b3 = FParse::Param(Cmd, R"(MordecaiMarketingCapture)");\n'
                    'FParse::Value(Cmd, R"delim(-MarketingFrameDir=)delim", OutDir);\n'
                )
            }
        )
        self.assertEqual(len(findings), 4, f"Expected concat/raw-string readers to be caught, got: {findings}")

    def test_mutation_inl_and_hpp_files_are_scanned(self):
        findings = self._scan_temp_source_tree(
            {
                "Source/Game/InlineReader.inl": (
                    'inline bool ReadInl() { return FParse::Param(Cmd, TEXT("MordecaiMarketingCapture")); }\n'
                ),
                "Source/Game/HeaderReader.hpp": (
                    'inline bool ReadHpp() { return FParse::Param(Cmd, TEXT("MarketingFrameCapture")); }\n'
                ),
            }
        )
        files = {f[0] for f in findings}
        self.assertEqual(
            files,
            {"Source/Game/InlineReader.inl", "Source/Game/HeaderReader.hpp"},
            f"Expected .inl and .hpp readers to be caught, got: {findings}",
        )

    def test_mutation_unguarded_tests_folder_file_is_caught_while_guarded_test_passes(self):
        findings = self._scan_temp_source_tree(
            {
                "Source/LyraGame/Tests/RuntimeRpc.cpp": (
                    'bool Leak() { return FParse::Param(Cmd, TEXT("MordecaiMarketingCapture")); }\n'
                ),
                "Source/LyraGame/Tests/UnguardedTest.cpp": (
                    'bool TestLeak() { return FParse::Param(Cmd, TEXT("MarketingFrameCapture")); }\n'
                ),
                "Source/LyraGame/Tests/GuardedTest.cpp": (
                    '#include "Misc/AutomationTest.h"\n'
                    "#if WITH_DEV_AUTOMATION_TESTS\n"
                    'bool TestOk() { return FParse::Param(Cmd, TEXT("-MordecaiMarketingCapture")); }\n'
                    "#endif\n"
                ),
            }
        )
        files = {f[0] for f in findings}
        self.assertEqual(
            files,
            {
                "Source/LyraGame/Tests/RuntimeRpc.cpp",
                "Source/LyraGame/Tests/UnguardedTest.cpp",
            },
            f"Expected unguarded Tests/ files caught and guarded test allowed, got: {findings}",
        )

    def test_marketing_frame_reads_in_capture_subsystem_are_shipping_gated(self):
        capture_cpp = os.path.join(
            SOURCE_ROOT, "LyraGame", "Mordecai", "Playtest", "MordecaiPlaytestCaptureSubsystem.cpp"
        )
        with open(capture_cpp, "r", encoding="utf-8") as stream:
            text = stream.read()
        findings = find_ungated_marketing_flags_in_text(text)
        self.assertEqual(
            findings,
            [],
            f"MordecaiPlaytestCaptureSubsystem.cpp has ungated Marketing* flags in Shipping: {findings}",
        )
        # Also verify the analyzer catches ungated MarketingFrame* reads in isolation and ignores log messages.
        ungated_frame = (
            'FParse::Param(Cmd, TEXT("MarketingFrameCapture"));\n'
            'FParse::Value(Cmd, TEXT("MarketingFrameLimit="), Limit);\n'
            'FParse::Value(Cmd, TEXT("MarketingFrameDir="), Dir);\n'
        )
        self.assertEqual(len(find_ungated_marketing_flags_in_text(ungated_frame)), 3)
        log_and_path = (
            'UE_LOG(LogMordecaiPlaytest, Display, TEXT("MarketingCapture: debug draws suppressed"));\n'
            'UE_LOG(LogMordecaiPlaytest, Display, TEXT("MarketingFrameCapture: up to %d frames"));\n'
            'FString Dir = FPaths::ProjectSavedDir() / TEXT("Playtests/MarketingFrames");\n'
        )
        self.assertEqual(find_ungated_marketing_flags_in_text(log_and_path), [])

    def test_no_brittle_hardcoded_expected_helper_callers_list(self):
        mod = sys.modules[__name__]
        self.assertFalse(
            hasattr(mod, "EXPECTED_HELPER_CALLERS"),
            "Replace brittle hard-coded EXPECTED_HELPER_CALLERS with dynamic caller/invariant checks",
        )


if __name__ == "__main__":
    unittest.main()
