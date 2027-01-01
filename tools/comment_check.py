"""Checks that our C code is commented and named the way code.md says ("The rules the code keeps to").

What good names and comments are can't be checked by a program, but what bad ones have in common
can. This reads every file in src/ and fails if:

  1. a function has no comment directly above it (where its body is, in the .c file);
  2. that comment isn't in the fixed form: a first line "name: what it is for in a few
     words", then the labelled parts "What it does:", "Parameters:", "Returns:" and
     "Runs from:", in that order (other parts, such as "Before calling:", may follow);
  3. a parameter isn't listed under "Parameters:" (a function with none says "Parameters: none.");
     or "Runs from:" doesn't name the marker the function really has (__not_in_flash_func
     or SCENE_CODE);
  4. a variable or #define outside any function has no comment (directly above it, above the
     group of lines it is in, or at the end of its own line);
  5. a declaration in a header has no comment above it (or above its group);
  6. a function that other files can call doesn't start with its own file's name (screen_...
     in screen.c);
  7. a name outside any function is on the list of vague names below, or is under 3 letters;
  8. a parameter is a single letter other than x or y.

When Russell misreads a name, it goes on the list: a complaint becomes a rule.

    python tools/comment_check.py            every file in src/
    python tools/comment_check.py src/a.c    just these files
"""

import re
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent / "src"

# Names that say nothing by themselves about what they hold. Not allowed for anything that
# lives outside a function (inside one, with its comment beside it, a short name can be clear).
VAGUE = {"down", "across", "row", "rows", "count", "data", "buf", "buffer", "tmp", "temp", "val",
         "value", "num", "number", "numbers", "flag", "state", "size", "len", "length", "time",
         "was", "now", "key", "ground", "thing", "stuff", "info", "what", "which", "all", "first",
         "last", "from", "to", "whole"}

WORD = r"[A-Za-z_][A-Za-z0-9_]*"
MARKERS = ("__not_in_flash_func", "SCENE_CODE", "SCENE_DATA", "SCENE_ROOM")


def strip_strings(line):
    """The line with the insides of its "strings" and 'c' blanked, so a // in one isn't a comment."""
    return re.sub(r'"(\\.|[^"\\])*"|\'(\\.|[^\'\\])*\'', lambda m: '"' + " " * (len(m.group(0)) - 2) + '"', line)


def split_comment(line):
    """(code, comment) for one line."""
    at = strip_strings(line).find("//")
    return (line, "") if at < 0 else (line[:at], line[at:])


def comment_above(lines, index):
    """The text of the // lines directly above line number index (no blank line between)."""
    words = []
    at = index - 1
    while at >= 0 and lines[at].lstrip().startswith("//"):
        words.append(lines[at])
        at -= 1
    return "\n".join(reversed(words))


def group_comment(lines, index, is_member):
    """The comment above the unbroken group of like lines that line index is part of."""
    at = index
    while at > 0 and is_member(lines[at - 1]):
        at -= 1
    return comment_above(lines, at)


LABELS = ("What it does:", "Parameters:", "Returns:", "Runs from:")


def form_problems(name, above, names, marker):
    """What is wrong with the form of the comment above a function (a list of words; empty if nothing)."""
    wrong = []
    lines = [line.lstrip()[2:].strip() for line in above.split("\n")]
    if not lines[0].startswith(name + ":") or len(lines[0]) <= len(name) + 2:
        wrong.append(f'the first line should be "// {name}: what it is for"')
    places = []
    for label in LABELS:
        found = [number for number, line in enumerate(lines) if line.startswith(label)]
        if len(found) != 1:
            wrong.append(f'it should have one line starting "{label}"')
        else:
            places.append(found[0])
    if len(places) == len(LABELS):
        if places != sorted(places):
            wrong.append("its parts should be in the order " + ", ".join(LABELS))
        listed = " ".join(lines[places[1]:places[2]])
        for parameter in names:
            if not re.search(r"(?<![A-Za-z0-9_])%s(?![A-Za-z0-9_])" % re.escape(parameter), listed):
                wrong.append(f'its "Parameters:" part doesn\'t list "{parameter}"')
        if not names and "none" not in listed:
            wrong.append('its "Parameters:" part should say "none."')
        ends = [place for place in places if place > places[3]] + [len(lines)]
        runs = " ".join(lines[places[3]:places[3] + 3])
        if marker and marker not in runs:
            wrong.append(f'its "Runs from:" part should name {marker}')
    return wrong


def unwrap(text):
    """Takes our markers off a name: __not_in_flash_func(name) and SCENE_CODE(scene, name) become name."""
    return re.sub(r"(?:%s)\s*\(\s*(?:%s\s*,\s*)?(%s)\s*\)" % ("|".join(MARKERS), WORD, WORD), r"\1", text)


def parameters(text):
    """The names of the parameters in the text between a function's brackets."""
    text = text.strip()
    if text in ("", "void"):
        return []
    names = []
    for piece in text.split(","):
        found = re.findall(WORD, re.sub(r"\[[^\]]*\]", "", piece))
        if found:
            names.append(found[-1])
    return names


def check_file(path):
    problems = []
    lines = path.read_text(encoding="utf-8").split("\n")
    stem = path.stem
    is_header = path.suffix == ".h"
    depth = 0           # how many { } deep
    in_block = False    # inside a /* */ comment
    index = 0
    while index < len(lines):
        raw = lines[index]
        code = split_comment(raw)[0]
        if in_block:
            in_block = "*/" not in code
            index += 1
            continue
        if "/*" in code and "*/" not in code:
            in_block = True
            index += 1
            continue
        here = index
        if depth == 0 and code.strip() and not code.startswith((" ", "\t", "}", "#")) and not code.lstrip().startswith("//"):
            # A whole statement at the top level: join lines up to its ; or {.
            joined = code
            end = index
            while not re.search(r"[;{]\s*$", strip_strings(joined).rstrip()) and end + 1 < len(lines):
                end += 1
                joined += " " + split_comment(lines[end])[0].strip()
            plain = unwrap(joined)
            is_typedef = plain.startswith(("typedef", "struct", "enum", "union"))
            function = re.match(r"^(?!typedef)(.*?)(%s)\s*\(([^()]*)\)\s*([;{])\s*$" % WORD, plain)
            if function and "=" not in function.group(1):
                kind, name, inside, ending = function.group(1), function.group(2), function.group(3), function.group(4)
                above = comment_above(lines, here)
                where = f"{path.name}:{here + 1}"
                if ending == "{":
                    if not above:
                        problems.append(f"{where}: function {name} has no comment above it")
                    else:
                        marker = next((word for word in MARKERS[:2] if word in joined), "")
                        for wrong in form_problems(name, above, parameters(inside), marker):
                            problems.append(f"{where}: the comment on {name}: {wrong}")
                    for parameter in parameters(inside):
                        if len(parameter) == 1 and parameter not in "xy":
                            problems.append(f"{where}: {name}'s parameter \"{parameter}\" is a single letter")
                    if "static" not in kind and name != "main" and not name.startswith(stem + "_") and name != stem:
                        problems.append(f"{where}: {name} can be called from other files, so its name should start {stem}_")
                elif is_header:
                    if not group_comment(lines, here, lambda line: bool(re.match(r"^[A-Za-z_].*\)\s*;\s*$", split_comment(line)[0]))):
                        problems.append(f"{where}: the declaration of {name} has no comment above it (or above its group)")
            elif not is_typedef:
                # A variable. Its name is the last word before = or [ or ;.
                variable = re.match(r"^(.*?)(%s)\s*(\[[^;=]*)?(=.*)?;\s*$|^(.*?)(%s)\s*(\[[^=]*)?=\s*\{?\s*$" % (WORD, WORD), plain)
                if variable:
                    name = variable.group(2) or variable.group(6)
                    where = f"{path.name}:{here + 1}"
                    own = split_comment(raw)[1]
                    above = group_comment(lines, here, lambda line: bool(re.match(r"^(static|extern|const|[a-z_0-9]+_t|u?int|bool|char)\b.*;\s*(//.*)?$", line)))
                    if not own and not above:
                        problems.append(f"{where}: variable {name} has no comment (above it, above its group, or on its line)")
                    if name in VAGUE or len(name) < 3:
                        problems.append(f"{where}: \"{name}\" says too little for a name used all through the file")
            index = end
            # Count the brackets of everything just read.
            for line_number in range(here, end + 1):
                counted = strip_strings(split_comment(lines[line_number])[0])
                depth += counted.count("{") - counted.count("}")
            index += 1
            continue
        if depth == 0 and code.startswith("#define"):
            name = re.match(r"#define\s+(%s)" % WORD, code)
            guard = name and name.group(1).endswith("_H")
            redefinition = name and name.group(1) in MARKERS
            if name and not guard and not redefinition:
                own = split_comment(raw)[1]
                above = group_comment(lines, here, lambda line: line.startswith("#define"))
                if not own and not above:
                    problems.append(f"{path.name}:{here + 1}: #define {name.group(1)} has no comment (above it, above its group, or on its line)")
        counted = strip_strings(code)
        depth += counted.count("{") - counted.count("}")
        index += 1
    return problems


def main():
    files = [Path(name) for name in sys.argv[1:]] or sorted(list(SRC.glob("*.c")) + list(SRC.glob("*.h")))
    problems = []
    for path in files:
        problems += check_file(path)
    for problem in problems:
        print(problem)
    print(f"comment check: {len(files)} files, {len(problems)} things to put right" if problems
          else f"comment check: {len(files)} files, every function and variable commented and named to the rules")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
