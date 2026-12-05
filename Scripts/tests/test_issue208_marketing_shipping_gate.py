"""Static source-contract tests for Issue #208 & #213 Shipping marketing-capture gates."""

import os
import re
import sys
import tempfile
import unittest
from unittest import mock

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCE_ROOT = os.path.join(ROOT, "Source")
PLUGINS_ROOT = os.path.join(ROOT, "Plugins")
SOURCE_EXTENSIONS = (".h", ".hpp", ".cpp", ".inl")

CAPTURE_SUBSYSTEM_H = os.path.join(
    SOURCE_ROOT, "LyraGame", "Mordecai", "Playtest", "MordecaiPlaytestCaptureSubsystem.h"
)
DIORAMA_CPP = os.path.join(
    SOURCE_ROOT, "LyraGame", "Mordecai", "Camera", "MordecaiCameraMode_Diorama.cpp"
)
ENEMY_CPP = os.path.join(
    SOURCE_ROOT, "LyraGame", "Mordecai", "Enemy", "MordecaiEnemyCharacter.cpp"
)

# Match full flag-shaped literals (with optional leading - or /, optional trailing =)
# or embedded -flag / /flag tokens inside multi-flag strings (e.g. "-PlaytestCapture -MarketingFrameCapture").
# Case-insensitive because FParse::Param and FParse::Value are case-insensitive.
MARKETING_FLAG_FULL_RE = re.compile(
    r"^\s*[-/]?(?:mordecai)?marketing[a-z0-9_]*=?\s*$", re.IGNORECASE
)
MARKETING_FLAG_EMBEDDED_RE = re.compile(
    r"(?<![a-z0-9_])[-/]((?:mordecai)?marketing[a-z0-9_]*=?)", re.IGNORECASE
)

MARKETING_CAPTURE_FULL_RE = re.compile(
    r"^\s*[-/]?mordecaimarketingcapture\s*$", re.IGNORECASE
)
MARKETING_CAPTURE_EMBEDDED_RE = re.compile(
    r"(?<![a-z0-9_])[-/](mordecaimarketingcapture)(?![a-z0-9_])", re.IGNORECASE
)

DIRECTIVE_RE = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)$")
RAW_STRING_START_RE = re.compile(r'(?:u8|[LuU])?R"([^\s()\\]{0,16})\(')
STRING_PREFIX_CHARS = ("u8", "L", "u", "U")


def _try_match_raw_string(text, i):
    """If text[i:] starts a C++ raw string literal, return (end_idx, decoded_content).

    Requires text[i] not to be preceded by an identifier character so FooR"(...)" is not misparsed.
    """
    if i > 0 and (text[i - 1].isalnum() or text[i - 1] == "_"):
        return None
    m = RAW_STRING_START_RE.match(text, i)
    if not m:
        return None
    delim = m.group(1)
    closing = ")" + delim + '"'
    content_start = m.end()
    close_idx = text.find(closing, content_start)
    if close_idx == -1:
        return len(text), text[content_start:]
    return close_idx + len(closing), text[content_start:close_idx]


def _strip_comments_preserve_lines(text):
    """Replace C/C++ comments with spaces while preserving line numbers and raw/normal strings."""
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
        elif ch in ("R", "L", "u", "U"):
            raw_match = _try_match_raw_string(text, i)
            if raw_match is not None:
                end_idx, _ = raw_match
                result.append(text[i:end_idx])
                i = end_idx
                continue
            result.append(ch)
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


def _eval_env_expr(expr, macro_values):
    """Evaluate a C preprocessor boolean expression given macro_values (name -> bool).

    Returns True (active), False (stripped), or None (unknown; caller treats conservatively as active).
    """
    cleaned = _strip_matching_outer_parens(re.sub(r"\s+", " ", expr.strip()))
    if not cleaned:
        return None

    or_parts = _split_top_level(cleaned, "||")
    if len(or_parts) > 1:
        vals = [_eval_env_expr(p, macro_values) for p in or_parts]
        if any(v is True for v in vals):
            return True
        if all(v is False for v in vals):
            return False
        return None

    and_parts = _split_top_level(cleaned, "&&")
    if len(and_parts) > 1:
        vals = [_eval_env_expr(p, macro_values) for p in and_parts]
        if any(v is False for v in vals):
            return False
        if all(v is True for v in vals):
            return True
        return None

    if cleaned.startswith("!"):
        inner = _eval_env_expr(cleaned[1:], macro_values)
        return None if inner is None else (not inner)

    for name, val in macro_values.items():
        if cleaned in (
            name,
            f"{name} == 1",
            f"1 == {name}",
            f"{name} != 0",
            f"0 != {name}",
        ):
            return val
        if cleaned in (
            f"{name} == 0",
            f"0 == {name}",
            f"{name} != 1",
            f"1 != {name}",
        ):
            return not val
    return None


def _eval_env_condition(directive, expr, macro_values):
    cleaned = re.sub(r"\s+", " ", expr.strip())
    if directive == "ifdef":
        if cleaned == "UE_BUILD_SHIPPING" and "UE_BUILD_SHIPPING" in macro_values:
            return macro_values["UE_BUILD_SHIPPING"]
        return None
    if directive == "ifndef":
        if cleaned == "UE_BUILD_SHIPPING" and "UE_BUILD_SHIPPING" in macro_values:
            return not macro_values["UE_BUILD_SHIPPING"]
        return None
    return _eval_env_expr(cleaned, macro_values)


def _eval_shipping_expr(expr):
    """Evaluate a C preprocessor boolean expression when UE_BUILD_SHIPPING == 1.

    In UE Shipping builds, UE_BUILD_SHIPPING == 1 and WITH_DEV_AUTOMATION_TESTS == 0.
    """
    return _eval_env_expr(
        expr, {"UE_BUILD_SHIPPING": True, "WITH_DEV_AUTOMATION_TESTS": False}
    )


def _iter_logical_lines(cleaned_text):
    """Yield (start_line_no, logical_line) joining C/C++ backslash-continued lines.

    Only joins lines that are preprocessor directives or non-raw-string lines cleanly;
    preserves exact 1-based starting line numbers.
    """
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


def _active_text_under_env(text, macro_values):
    """Return comment-stripped text with preprocessor-inactive lines blanked out (line numbers preserved)."""
    cleaned = _strip_comments_preserve_lines(text)
    raw_lines = cleaned.splitlines()
    out_lines = [""] * len(raw_lines)
    stack = []

    def is_active():
        return all(frame[1] for frame in stack)

    # Track line spans for each logical line so multi-line directives stay mapped cleanly.
    i = 0
    n = len(raw_lines)
    while i < n:
        start_idx = i
        buf = raw_lines[i]
        while buf.rstrip().endswith("\\") and i + 1 < n:
            buf = buf.rstrip()[:-1] + " " + raw_lines[i + 1]
            i += 1
        end_idx = i

        match = DIRECTIVE_RE.match(buf)
        if match:
            directive, rest = match.group(1), match.group(2)
            if directive in ("if", "ifdef", "ifndef"):
                parent = is_active()
                val = _eval_env_condition(directive, rest, macro_values)
                active = parent and (val is not False)
                taken = val is True
                stack.append([parent, active, taken])
            elif directive == "elif" and stack:
                parent, _, taken = stack[-1]
                if taken:
                    stack[-1][1] = False
                else:
                    val = _eval_env_condition("if", rest, macro_values)
                    stack[-1][1] = parent and (val is not False)
                    if val is True:
                        stack[-1][2] = True
            elif directive == "else" and stack:
                parent, _, taken = stack[-1]
                stack[-1][1] = parent and (not taken)
                stack[-1][2] = True
            elif directive == "endif" and stack:
                stack.pop()
        elif is_active():
            for idx in range(start_idx, end_idx + 1):
                out_lines[idx] = raw_lines[idx]
        i += 1

    return "\n".join(out_lines)


def _unescape_cpp_string(raw_body):
    out = []
    i = 0
    n = len(raw_body)
    while i < n:
        if raw_body[i] == "\\" and i + 1 < n:
            nxt = raw_body[i + 1]
            if nxt == "n":
                out.append("\n")
            elif nxt == "t":
                out.append("\t")
            elif nxt == "r":
                out.append("\r")
            elif nxt in ('"', "\\", "'"):
                out.append(nxt)
            else:
                out.append(nxt)
            i += 2
        else:
            out.append(raw_body[i])
            i += 1
    return "".join(out)


def _extract_concatenated_string_literals(code_text):
    """Extract logical C++ string literals (with raw strings & adjacent-literal concatenation).

    Handles:
    - Standard literals: "foo", L"foo", u"foo", U"foo", u8"foo"
    - Raw strings: R"(foo)", R"delim(foo)delim", LR"(foo)"
    - Adjacent literal concatenation: "Mordecai" "MarketingCapture", multiline adjacent literals,
      and adjacent TEXT("Mordecai") TEXT("MarketingCapture") wrappers (TEXT expands to L"..."
      which C++ concatenates across whitespace).

    Yields (start_line_no, decoded_string_value).
    """
    # Normalize TEXT("...") -> "..." (single-literal TEXT wrappers) so adjacent
    # TEXT("Marketing") TEXT("FrameCapture") concatenates like C++'s preprocessor output.
    # Replace in-place preserving newlines and character positions? Even cleaner: scan
    # tokens directly while skipping optional TEXT( ... ) around string literals.
    tokens = []  # list of (kind, line_no, text_or_value)
    i = 0
    n = len(code_text)
    line_no = 1
    while i < n:
        ch = code_text[i]
        if ch == "\n":
            line_no += 1
            i += 1
            continue
        if ch.isspace():
            i += 1
            continue
        if ch == "'":
            i += 1
            while i < n:
                if code_text[i] == "\\" and i + 1 < n:
                    if code_text[i + 1] == "\n":
                        line_no += 1
                    i += 2
                    continue
                if code_text[i] == "\n":
                    line_no += 1
                if code_text[i] == "'":
                    i += 1
                    break
                i += 1
            tokens.append(("OTHER", line_no, "'"))
            continue

        # Raw string literal?
        if ch in ("R", "L", "u", "U"):
            raw_match = _try_match_raw_string(code_text, i)
            if raw_match is not None:
                end_idx, content = raw_match
                start_line = line_no
                line_no += code_text[i:end_idx].count("\n")
                tokens.append(("STR", start_line, content))
                i = end_idx
                continue

        # Normal string literal with optional encoding prefix (L, u, U, u8)?
        prefix_len = 0
        if i == 0 or not (code_text[i - 1].isalnum() or code_text[i - 1] == "_"):
            for pref in STRING_PREFIX_CHARS:
                if code_text.startswith(pref + '"', i):
                    prefix_len = len(pref)
                    break

        if ch == '"' or prefix_len > 0:
            start_line = line_no
            i += prefix_len + 1  # skip opening quote
            body_start = i
            while i < n:
                if code_text[i] == "\\" and i + 1 < n:
                    if code_text[i + 1] == "\n":
                        line_no += 1
                    i += 2
                    continue
                if code_text[i] == "\n":
                    line_no += 1
                if code_text[i] == '"':
                    body = code_text[body_start:i]
                    i += 1
                    tokens.append(("STR", start_line, _unescape_cpp_string(body)))
                    break
                i += 1
            continue

        # Identifier (capture TEXT specifically so TEXT("a") TEXT("b") joins cleanly)
        if ch.isalpha() or ch == "_":
            start = i
            while i < n and (code_text[i].isalnum() or code_text[i] == "_"):
                i += 1
            ident = code_text[start:i]
            tokens.append(("IDENT", line_no, ident))
            continue

        tokens.append(("PUNCT", line_no, ch))
        i += 1

    # Collapse TEXT( STR+ ) into STR so adjacent TEXT("a") TEXT("b") become adjacent STR tokens.
    collapsed = []
    idx = 0
    total = len(tokens)
    while idx < total:
        tok = tokens[idx]
        if (
            tok[0] == "IDENT"
            and tok[2] in ("TEXT", "UTF8TEXT", "WIDETEXT")
            and idx + 1 < total
            and tokens[idx + 1][0] == "PUNCT"
            and tokens[idx + 1][2] == "("
        ):
            j = idx + 2
            parts = []
            first_line = None
            while j < total and tokens[j][0] == "STR":
                if first_line is None:
                    first_line = tokens[j][1]
                parts.append(tokens[j][2])
                j += 1
            if parts and j < total and tokens[j][0] == "PUNCT" and tokens[j][2] == ")":
                collapsed.append(("STR", first_line, "".join(parts)))
                idx = j + 1
                continue
        collapsed.append(tok)
        idx += 1

    # Concatenate runs of adjacent STR tokens.
    idx = 0
    total = len(collapsed)
    while idx < total:
        if collapsed[idx][0] == "STR":
            start_line = collapsed[idx][1]
            parts = [collapsed[idx][2]]
            idx += 1
            while idx < total and collapsed[idx][0] == "STR":
                parts.append(collapsed[idx][2])
                idx += 1
            yield start_line, "".join(parts)
        else:
            idx += 1


def _match_marketing_flags_in_literal(literal_val):
    """Return list of matched marketing flag tokens inside a decoded C++ string literal."""
    if MARKETING_FLAG_FULL_RE.match(literal_val):
        return [literal_val.strip()]
    return [m.group(1) for m in MARKETING_FLAG_EMBEDDED_RE.finditer(literal_val)]


def _match_marketing_capture_in_literal(literal_val):
    if MARKETING_CAPTURE_FULL_RE.match(literal_val):
        return True
    return bool(MARKETING_CAPTURE_EMBEDDED_RE.search(literal_val))


def find_ungated_marketing_flags_in_text(text):
    """Return list of (line_no, flag_name, line_text) reachable when UE_BUILD_SHIPPING == 1."""
    active_code = _active_text_under_env(
        text, {"UE_BUILD_SHIPPING": True, "WITH_DEV_AUTOMATION_TESTS": False}
    )
    raw_lines = text.splitlines()
    findings = []
    for line_no, literal_val in _extract_concatenated_string_literals(active_code):
        for flag in _match_marketing_flags_in_literal(literal_val):
            snippet = raw_lines[line_no - 1].strip() if 1 <= line_no <= len(raw_lines) else ""
            findings.append((line_no, flag, snippet))
    return findings


def find_direct_marketing_capture_literals_in_text(text):
    """Return list of (line_no, line_text) with MordecaiMarketingCapture outside WITH_DEV_AUTOMATION_TESTS."""
    active_code = _active_text_under_env(text, {"WITH_DEV_AUTOMATION_TESTS": False})
    raw_lines = text.splitlines()
    findings = []
    for line_no, literal_val in _extract_concatenated_string_literals(active_code):
        if _match_marketing_capture_in_literal(literal_val):
            snippet = raw_lines[line_no - 1].strip() if 1 <= line_no <= len(raw_lines) else ""
            findings.append((line_no, snippet))
    return findings


def iter_source_files():
    """Yield every .h/.hpp/.cpp/.inl under Source/ and Plugins/**/Source/, including Tests/."""
    roots = [SOURCE_ROOT]
    if os.path.isdir(PLUGINS_ROOT):
        for dirpath, dirnames, _ in os.walk(PLUGINS_ROOT):
            if os.path.basename(dirpath) == "Source":
                roots.append(dirpath)
                dirnames[:] = []

    for root in roots:
        if not os.path.isdir(root):
            continue
        for dirpath, _, filenames in os.walk(root):
            for name in sorted(filenames):
                if name.endswith(SOURCE_EXTENSIONS):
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
        for path in iter_source_files():
            with open(path, "r", encoding="utf-8", errors="replace") as stream:
                text = stream.read()
            for line_no, flag, snippet in find_ungated_marketing_flags_in_text(text):
                rel = os.path.relpath(path, ROOT).replace("\\", "/")
                violations.append(f"{rel}:{line_no} ({flag}): {snippet}")
        self.assertEqual(
            violations,
            [],
            "Found Marketing* flag reader(s) reachable in UE_BUILD_SHIPPING:\n"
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

        # No production source file outside the shared helper header should parse
        # "MordecaiMarketingCapture" directly (including under Tests/ unless inside
        # #if WITH_DEV_AUTOMATION_TESTS).
        direct_readers = []
        helper_callers = []
        for path in iter_source_files():
            if os.path.abspath(path) == os.path.abspath(CAPTURE_SUBSYSTEM_H):
                continue
            with open(path, "r", encoding="utf-8", errors="replace") as stream:
                text = stream.read()
            rel = os.path.relpath(path, ROOT).replace("\\", "/")
            for line_no, _ in find_direct_marketing_capture_literals_in_text(text):
                direct_readers.append(f"{rel}:{line_no}")
            if path.endswith((".cpp", ".inl")):
                active_non_test = _active_text_under_env(
                    text, {"WITH_DEV_AUTOMATION_TESTS": False}
                )
                if "IsMarketingCaptureRequested(" in active_non_test:
                    helper_callers.append(rel)

        self.assertEqual(
            direct_readers,
            [],
            "All MordecaiMarketingCapture readers must go through FMordecaiPlaytestCaptureConfig::IsMarketingCaptureRequested: "
            + ", ".join(direct_readers),
        )
        self.assertGreaterEqual(
            len(helper_callers),
            1,
            "Shared IsMarketingCaptureRequested helper has no production callers",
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
            os.makedirs(src_root, exist_ok=True)
            for rel, content in files_by_rel_path.items():
                full = os.path.join(tmp, rel)
                os.makedirs(os.path.dirname(full), exist_ok=True)
                with open(full, "w", encoding="utf-8") as stream:
                    stream.write(content)
            mod = sys.modules[__name__]
            findings = []
            with mock.patch.object(mod, "SOURCE_ROOT", src_root), \
                 mock.patch.object(mod, "PLUGINS_ROOT", plugins_root):
                for path in iter_source_files():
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
        # Verify the analyzer catches ungated MarketingFrame* reads in isolation and ignores log/path strings.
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

    def test_direct_helper_bypass_catches_gated_lowercase_prefix_concat_and_raw(self):
        bypass = (
            "#if !UE_BUILD_SHIPPING\n"
            'bool a = FParse::Param(Cmd, TEXT("mordecaimarketingcapture"));\n'
            'bool b = FString(Cmd).Contains(TEXT("-MordecaiMarketingCapture"));\n'
            'bool c = FParse::Param(Cmd, TEXT("Mordecai" "MarketingCapture"));\n'
            'bool d = FParse::Param(Cmd, R"(MordecaiMarketingCapture)");\n'
            "#endif\n"
            "#if WITH_DEV_AUTOMATION_TESTS\n"
            'const TCHAR* TestInput = TEXT("-MordecaiMarketingCapture");\n'
            "#endif\n"
        )
        direct = find_direct_marketing_capture_literals_in_text(bypass)
        self.assertEqual(len(direct), 4, f"Expected 4 bypasses outside test guard, got: {direct}")


if __name__ == "__main__":
    unittest.main()
