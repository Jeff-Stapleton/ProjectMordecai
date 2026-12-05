"""Static source-contract tests for Issue #214 Shipping automation-test guards."""

import os
import re
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCE_ROOT = os.path.join(ROOT, "Source")
PLUGINS_ROOT = os.path.join(ROOT, "Plugins")

SOURCE_EXTENSIONS = (".h", ".hpp", ".cpp", ".inl")

# Explicit allow-list of non-test runtime code and UHT-reflected (UCLASS/.generated.h)
# files living under Source/**/Tests/ that cannot be wrapped in #if WITH_DEV_AUTOMATION_TESTS:
# - LyraGameplayRpcRegistrationComponent.*: runtime code called from LyraPlayerController.cpp.
# - LyraTestControllerBootTest.*: UCLASS Gauntlet boot test controller; UHT generates .gen.cpp
#   unconditionally and links IsBootProcessComplete().
# - Mordecai*TestHelpers.h / MordecaiRecoveryTestLayout.h: UCLASS delegate spies/test layout
#   parsed by UHT unconditionally (wrapping UCLASS in WITH_DEV_AUTOMATION_TESTS breaks UHT/link).
TESTS_DIR_UNGUARDED_ALLOWLIST = frozenset(
    {
        "Source/LyraGame/Tests/LyraGameplayRpcRegistrationComponent.cpp",
        "Source/LyraGame/Tests/LyraGameplayRpcRegistrationComponent.h",
        "Source/LyraGame/Tests/LyraTestControllerBootTest.cpp",
        "Source/LyraGame/Tests/LyraTestControllerBootTest.h",
        "Source/LyraGame/Tests/Items/MordecaiInventoryTestHelpers.h",
        "Source/LyraGame/Tests/Items/MordecaiPickupTestHelpers.h",
        "Source/LyraGame/Tests/Recovery/MordecaiRecoveryProjectileTestHelpers.h",
        "Source/LyraGame/Tests/Recovery/MordecaiRecoveryTestLayout.h",
        "Source/LyraGame/Tests/UI/MordecaiInventoryWidgetTestHelpers.h",
    }
)

RUNTIME_MUST_STAY_UNGUARDED = (
    "Source/LyraGame/Tests/LyraGameplayRpcRegistrationComponent.cpp",
)

AUTOMATION_MACRO_RE = re.compile(
    r"\b(?:IMPLEMENT_(?:SIMPLE|COMPLEX|CUSTOM_SIMPLE|CUSTOM_COMPLEX)_AUTOMATION_TEST"
    r"|BEGIN_DEFINE_SPEC)\b"
)
DIRECTIVE_RE = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif|include|pragma|define|undef)\b(.*)$")
GUARD_MACRO_RE = re.compile(r"\bWITH_DEV_AUTOMATION_TESTS\b")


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


def _eval_no_dev_automation_expr(expr):
    """Evaluate a C preprocessor expression when WITH_DEV_AUTOMATION_TESTS == 0 (Shipping).

    Returns True (active in Shipping), False (stripped in Shipping), or None (unknown).
    """
    cleaned = _strip_matching_outer_parens(re.sub(r"\s+", " ", expr.strip()))
    if not cleaned:
        return None

    or_parts = _split_top_level(cleaned, "||")
    if len(or_parts) > 1:
        vals = [_eval_no_dev_automation_expr(p) for p in or_parts]
        if any(v is True for v in vals):
            return True
        if all(v is False for v in vals):
            return False
        return None

    and_parts = _split_top_level(cleaned, "&&")
    if len(and_parts) > 1:
        vals = [_eval_no_dev_automation_expr(p) for p in and_parts]
        if any(v is False for v in vals):
            return False
        if all(v is True for v in vals):
            return True
        return None

    if cleaned.startswith("!"):
        inner = _eval_no_dev_automation_expr(cleaned[1:])
        return None if inner is None else (not inner)

    if cleaned in (
        "WITH_DEV_AUTOMATION_TESTS",
        "WITH_DEV_AUTOMATION_TESTS == 1",
        "1 == WITH_DEV_AUTOMATION_TESTS",
        "WITH_DEV_AUTOMATION_TESTS != 0",
        "0 != WITH_DEV_AUTOMATION_TESTS",
    ):
        return False
    if cleaned in (
        "WITH_DEV_AUTOMATION_TESTS == 0",
        "0 == WITH_DEV_AUTOMATION_TESTS",
        "WITH_DEV_AUTOMATION_TESTS != 1",
        "1 != WITH_DEV_AUTOMATION_TESTS",
    ):
        return True
    return None


def _eval_no_dev_automation_condition(directive, expr):
    cleaned = re.sub(r"\s+", " ", expr.strip())
    if directive == "ifdef":
        return None
    if directive == "ifndef":
        return None
    return _eval_no_dev_automation_expr(cleaned)


def _iter_logical_lines(cleaned_text):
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


def check_file_guarded_for_dev_automation(text):
    """Return list of failure reasons if code in text is not guarded by WITH_DEV_AUTOMATION_TESTS.

    When WITH_DEV_AUTOMATION_TESTS == 0, only #include / #pragma once / preprocessor
    directives / comments / whitespace may remain active, and the file must contain
    at least one WITH_DEV_AUTOMATION_TESTS preprocessor guard with balanced #endifs.
    """
    cleaned = _strip_comments_preserve_lines(text)
    raw_lines = text.splitlines()
    stack = []
    saw_guard = False
    active_code_lines = []
    errors = []

    def is_active():
        return all(frame[1] for frame in stack)

    for line_no, line in _iter_logical_lines(cleaned):
        match = DIRECTIVE_RE.match(line)
        if match:
            directive, rest = match.group(1), match.group(2)
            if directive in ("if", "ifdef", "ifndef"):
                if GUARD_MACRO_RE.search(rest):
                    saw_guard = True
                parent = is_active()
                val = _eval_no_dev_automation_condition(directive, rest)
                active = parent and (val is not False)
                taken = val is True
                stack.append([parent, active, taken])
            elif directive == "elif":
                if not stack:
                    errors.append(f"line {line_no}: unmatched #elif")
                    continue
                if GUARD_MACRO_RE.search(rest):
                    saw_guard = True
                parent, _, taken = stack[-1]
                if taken:
                    stack[-1][1] = False
                else:
                    val = _eval_no_dev_automation_condition("if", rest)
                    stack[-1][1] = parent and (val is not False)
                    if val is True:
                        stack[-1][2] = True
            elif directive == "else":
                if not stack:
                    errors.append(f"line {line_no}: unmatched #else")
                    continue
                parent, _, taken = stack[-1]
                stack[-1][1] = parent and (not taken)
                stack[-1][2] = True
            elif directive == "endif":
                if not stack:
                    errors.append(f"line {line_no}: unmatched #endif")
                else:
                    stack.pop()
            elif directive in ("include", "pragma"):
                # Includes needed to define WITH_DEV_AUTOMATION_TESTS and #pragma once are allowed outside the guard.
                pass
            else:
                if is_active():
                    active_code_lines.append((line_no, raw_lines[line_no - 1].strip()))
            continue

        if is_active() and line.strip():
            active_code_lines.append((line_no, raw_lines[line_no - 1].strip()))

    if stack:
        errors.append(f"unclosed #if block(s): {len(stack)} remaining at EOF")
    if not saw_guard:
        errors.append("missing #if WITH_DEV_AUTOMATION_TESTS guard")
    if active_code_lines:
        first_no, first_text = active_code_lines[0]
        errors.append(
            f"{len(active_code_lines)} line(s) active when WITH_DEV_AUTOMATION_TESTS==0 "
            f"(first at line {first_no}: {first_text})"
        )
    return errors


def find_unguarded_automation_macros_in_text(text):
    """Return (line_no, line_text) for automation test macros active when WITH_DEV_AUTOMATION_TESTS==0."""
    cleaned = _strip_comments_preserve_lines(text)
    raw_lines = text.splitlines()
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
                val = _eval_no_dev_automation_condition(directive, rest)
                active = parent and (val is not False)
                taken = val is True
                stack.append([parent, active, taken])
            elif directive == "elif" and stack:
                parent, _, taken = stack[-1]
                if taken:
                    stack[-1][1] = False
                else:
                    val = _eval_no_dev_automation_condition("if", rest)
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

        if is_active() and AUTOMATION_MACRO_RE.search(line):
            findings.append((line_no, raw_lines[line_no - 1].strip()))
    return findings


def scan_source_roots_for_unguarded_tests(
    roots, repo_root=ROOT, allowlist=TESTS_DIR_UNGUARDED_ALLOWLIST
):
    """Scan Source roots and return violations for unguarded Tests/ files or automation macros."""
    violations = []
    for root in roots:
        if not os.path.isdir(root):
            continue
        for dirpath, _, filenames in os.walk(root):
            rel_dir_parts = os.path.relpath(dirpath, repo_root).replace("\\", "/").split("/")
            in_tests_dir = "Tests" in rel_dir_parts
            for name in sorted(filenames):
                if not name.endswith(SOURCE_EXTENSIONS):
                    continue
                path = os.path.join(dirpath, name)
                rel = os.path.relpath(path, repo_root).replace("\\", "/")
                with open(path, "r", encoding="utf-8", errors="replace") as stream:
                    text = stream.read()
                if in_tests_dir:
                    if rel in allowlist:
                        continue
                    errs = check_file_guarded_for_dev_automation(text)
                    if errs:
                        violations.append(f"{rel}: {'; '.join(errs)}")
                else:
                    for line_no, snippet in find_unguarded_automation_macros_in_text(text):
                        violations.append(
                            f"{rel}:{line_no}: automation test macro not guarded by "
                            f"WITH_DEV_AUTOMATION_TESTS ({snippet})"
                        )
    return violations


def iter_project_source_roots(source_root=SOURCE_ROOT, plugins_root=PLUGINS_ROOT):
    roots = [source_root]
    if os.path.isdir(plugins_root):
        for dirpath, dirnames, _ in os.walk(plugins_root):
            if os.path.basename(dirpath) == "Source":
                roots.append(dirpath)
                dirnames[:] = []
    return roots


class Issue214AutomationTestGuardTests(unittest.TestCase):
    def test_guard_checker_unit_and_mutation_cases(self):
        guarded = (
            '#include "Misc/AutomationTest.h"\n'
            "\n"
            "#if WITH_DEV_AUTOMATION_TESTS\n"
            "IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFoo, \"Mordecai.Foo\", 0)\n"
            "bool FFoo::RunTest(const FString&) { return true; }\n"
            "#endif // WITH_DEV_AUTOMATION_TESTS\n"
        )
        self.assertEqual(check_file_guarded_for_dev_automation(guarded), [])

        unguarded = (
            '#include "Misc/AutomationTest.h"\n'
            "IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFoo, \"Mordecai.Foo\", 0)\n"
            "bool FFoo::RunTest(const FString&) { return true; }\n"
        )
        self.assertTrue(check_file_guarded_for_dev_automation(unguarded))

        leaked_code = (
            '#include "Misc/AutomationTest.h"\n'
            "static int LeakedHelper = 1;\n"
            "#if WITH_DEV_AUTOMATION_TESTS\n"
            "IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFoo, \"Mordecai.Foo\", 0)\n"
            "#endif\n"
        )
        self.assertTrue(check_file_guarded_for_dev_automation(leaked_code))

        # Temp-dir mutation check: unguarded file under Tests/ and outside Tests/
        with tempfile.TemporaryDirectory() as tmp:
            tests_dir = os.path.join(tmp, "Source", "Game", "Tests", "Combat")
            runtime_dir = os.path.join(tmp, "Source", "Game", "Combat")
            os.makedirs(tests_dir)
            os.makedirs(runtime_dir)
            with open(os.path.join(tests_dir, "BadTest.cpp"), "w", encoding="utf-8") as f:
                f.write(unguarded)
            with open(os.path.join(tests_dir, "GoodTest.cpp"), "w", encoding="utf-8") as f:
                f.write(guarded)
            with open(os.path.join(tests_dir, "RuntimeRpc.cpp"), "w", encoding="utf-8") as f:
                f.write("void RuntimeFunc() {}\n")
            with open(os.path.join(runtime_dir, "SneakyTest.cpp"), "w", encoding="utf-8") as f:
                f.write(unguarded)

            violations = scan_source_roots_for_unguarded_tests(
                [os.path.join(tmp, "Source")],
                repo_root=tmp,
                allowlist=frozenset({"Source/Game/Tests/Combat/RuntimeRpc.cpp"}),
            )
            self.assertEqual(len(violations), 2, f"Unexpected violations: {violations}")
            self.assertTrue(any("BadTest.cpp" in v for v in violations))
            self.assertTrue(any("SneakyTest.cpp" in v for v in violations))

    def test_allowlist_entries_exist_and_runtime_rpc_is_not_guarded(self):
        for rel in sorted(TESTS_DIR_UNGUARDED_ALLOWLIST):
            full = os.path.join(ROOT, rel)
            self.assertTrue(os.path.isfile(full), f"Allow-listed file does not exist: {rel}")

        for rel in RUNTIME_MUST_STAY_UNGUARDED:
            full = os.path.join(ROOT, rel)
            with open(full, "r", encoding="utf-8") as stream:
                text = stream.read()
            self.assertNotIn(
                "WITH_DEV_AUTOMATION_TESTS",
                text,
                f"Runtime file {rel} must NOT be guarded out by WITH_DEV_AUTOMATION_TESTS",
            )

    def test_all_automation_test_files_are_guarded(self):
        violations = scan_source_roots_for_unguarded_tests(iter_project_source_roots())
        self.assertEqual(
            violations,
            [],
            "Found automation test file(s) not guarded by #if WITH_DEV_AUTOMATION_TESTS:\n"
            + "\n".join(violations),
        )

    def test_shipping_compile_step_in_gate_ladder(self):
        claude_md = os.path.join(ROOT, "CLAUDE.md")
        with open(claude_md, "r", encoding="utf-8") as stream:
            claude_text = stream.read()
        self.assertIn(
            "LyraGame Win64 Shipping",
            claude_text,
            "CLAUDE.md gate ladder must include the LyraGame Win64 Shipping compile step",
        )

        build_shipping_bat = os.path.join(ROOT, "Scripts", "BuildShipping.bat")
        self.assertTrue(
            os.path.isfile(build_shipping_bat),
            "Scripts/BuildShipping.bat must exist for the Shipping compile gate",
        )
        with open(build_shipping_bat, "r", encoding="utf-8") as stream:
            bat_text = stream.read()
        self.assertIn("LyraGame Win64 Shipping", bat_text)

        verify_bat = os.path.join(ROOT, "Scripts", "Verify.bat")
        with open(verify_bat, "r", encoding="utf-8") as stream:
            verify_text = stream.read()
        self.assertIn(
            "BuildShipping.bat",
            verify_text,
            "Scripts/Verify.bat must invoke BuildShipping.bat",
        )


if __name__ == "__main__":
    unittest.main()
