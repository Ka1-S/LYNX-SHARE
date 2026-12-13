#!/usr/bin/env python3
"""Round 190wx (W6-I-2): rewrite juce::String::fromUTF8 (X.c_str()) -> lynx::utf8text::toJuce (X) in src/.

The single-argument fromUTF8 overflows the heap on bytes that are not valid UTF-8 (see src/core/Utf8Text.h); X comes
from files, plugins and the network often enough that every such call goes through the checked helper. Re-run it after
a merge brings new calls in (tests/Robust190wxTests.inc fails while one is left):

    python3 tools/safe_fromutf8.py [--check]

Idempotent: a second run rewrites nothing, so a rollup may drop the mechanical commit and run it again after merging.
--check (CI's "Outside UTF-8 lint") rewrites nothing and fails on any call left, and on juce::String (X.c_str()) in
product code.

In product .cpp / .h files (not *Test* / *Check* / *Shot*) every other one-argument call but a plain literal is
rewritten too (plugin, file and network strings reach them). Adds #include "engine/SafeText.h" to each rewritten .cpp / .h (an .inc relies on the file that includes it)."""
import pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent / "src"
CALL = re.compile(r"juce::String::fromUTF8\s*\(")
INCLUDE = '#include "engine/SafeText.h"'


SKIP_FILES = {"Utf8Text.h", "SafeText.h"}
LITERAL_TABLES = {"I18n.cpp"}  # LYNX's own compiled-in tables on the tr() hot path: only its .c_str() calls are rewritten
TEST_NAME = re.compile(r"(Test|Check|Shot|Wf)")


def single_arg_calls(s: str, everything: bool = False):
    """(start, end, inner) of each one-argument fromUTF8 call whose argument ends in .c_str() (everything: or is any
    other expression but a plain string literal; the helper's const char* overload takes it)"""
    for m in CALL.finditer(s):
        i = j = m.end()
        depth = 1
        while j < len(s) and depth:
            depth += {"(": 1, ")": -1}.get(s[j], 0)
            j += 1
        args = s[i:j - 1]
        d = 0
        comma = False
        for c in args:
            if c in "([{":
                d += 1
            elif c in ")]}":
                d -= 1
            elif c == "," and d == 0:
                comma = True
                break
        a = args.strip()
        if comma:
            continue
        if a.endswith(".c_str()"):
            yield m.start(), j, a[: -len(".c_str()")].rstrip()
        elif everything and not re.fullmatch(r'("(?:[^"\\]|\\.)*"\s*)+', a):
            yield m.start(), j, a


STRING_CALL = re.compile(r"juce::String\s*\(")
# juce::String (X.c_str()) reads the bytes as Latin-1 (no overflow, but a name from outside shows wrong): flagged by
# --check in product code, fixed by hand (lynx::utf8text::toJuce). Allowed: these, whose bytes are LYNX's own or wide.
STRING_ALLOWED = ("saferead::damaged (", "name.c_str()")  # (damaged ("literal"); Package.cpp: a std::wstring)


def plain_string_calls(s: str):
    """the arguments of juce::String (X.c_str()) calls not on the allowed list"""
    for m in STRING_CALL.finditer(s):
        i = j = m.end()
        depth = 1
        while j < len(s) and depth:
            depth += {"(": 1, ")": -1}.get(s[j], 0)
            j += 1
        a = s[i:j - 1].strip()
        if a.endswith(".c_str()") and not any(a.startswith(p) or a == p for p in STRING_ALLOWED):
            yield a


def rewrite(path: pathlib.Path, check: bool) -> int:
    if path.name in SKIP_FILES:
        return 0
    s = path.read_text(encoding="utf-8", errors="surrogateescape")
    product = path.suffix in (".cpp", ".h") and not TEST_NAME.search(path.name) and path.name not in LITERAL_TABLES
    calls = list(single_arg_calls(s, product))
    if check and product:
        for a in plain_string_calls(s):
            print(f"{path.relative_to(ROOT.parent)}: juce::String ({a}) reads UTF-8 as Latin-1: use lynx::utf8text::toJuce")
            calls.append(None)
    if not calls or check:
        return len(calls)
    out, last = [], 0
    for start, end, inner in calls:
        if start < last:
            continue  # nested in the call just rewritten: the next pass takes it
        out.append(s[last:start])
        out.append(f"lynx::utf8text::toJuce ({inner})")
        last = end
    out.append(s[last:])
    s = "".join(out)
    if path.suffix in (".cpp", ".h") and INCLUDE not in s and path.name != "SafeText.h":
        first = re.search(r"^#include .*$", s, re.M)
        if first:
            s = s[: first.end()] + "\n" + INCLUDE + s[first.end():]
    path.write_text(s, encoding="utf-8", errors="surrogateescape")
    return len(calls)


def main() -> int:
    check = "--check" in sys.argv
    total = 0
    for _ in range(4 if not check else 1):
        n = pass_once(check)
        total += n
        if check or n == 0:
            break
    print(f"{'left' if check else 'rewritten'}: {total}")
    return 1 if check and total else 0


def pass_once(check: bool) -> int:
    total = 0
    for p in sorted(ROOT.rglob("*")):
        if p.suffix in (".cpp", ".h", ".inc") and p.is_file():
            n = rewrite(p, check)
            if n:
                total += n
                if check:
                    print(f"{p.relative_to(ROOT.parent)}: {n}")
    return total


if __name__ == "__main__":
    sys.exit(main())
