#!/usr/bin/env python3
"""Hold the pack's sources to what on-device code may not do: divide, take a remainder, or use floating point.

  python3 -I tools/lint.py <source> ...

A pack is linked with no runtime, so a division or a remainder by anything but a constant power of two has nothing
to call, and the unit has no floating point. This reads the sources with comments and strings taken out and refuses
any `/`, any `%`, and the words float and double. Shifts and masks do the work instead.
"""

import re
import sys


def stripped(text):
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    text = re.sub(r'"(\\.|[^"\\])*"', '""', text)
    text = re.sub(r"'(\\.|[^'\\])'", "' '", text)
    return text


def main(paths):
    bad = 0
    for path in paths:
        try:
            with open(path, encoding="utf-8") as handle:
                text = stripped(handle.read())
        except FileNotFoundError:
            continue
        for number, line in enumerate(text.split("\n"), 1):
            if line.lstrip().startswith("#include"):
                continue
            for what, pattern in (("a division", r"/"), ("a remainder", r"%"), ("floating point", r"\b(float|double)\b")):
                if re.search(pattern, line):
                    print("%s:%d: %s: %s" % (path, number, what, line.strip()))
                    bad += 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
