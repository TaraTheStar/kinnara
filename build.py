#!/usr/bin/env python3
"""Build the pack, iris.pack, with open-field's tools and headers.

  python3 -I build.py --open-field <a checkout of open-field> [--out out]

It needs a checkout of https://github.com/LaP0573/open-field with the Blackfin toolchain in its folder open-xy/
(open-field's docs/build.md says how to get it). It reads no firmware file.

What it does:
  1. makes a work folder, <out>/work: copies of open-field's tools/, linker/, profiles/ and module/, a link to its
     open-xy/, and each of this repository's packs beside them, its sources only;
  2. writes the pack's card from its recipe (tools/pack_build.py card);
  3. builds the pack (tools/pack_build.py build3) and reads it back (tools/pack_build.py check);
  4. copies the result to <out>/iris.pack and says its size and SHA-256.

`--card-only` stops after step 2, which needs no toolchain: it holds the recipe to what the base accepts.

It writes only under the folder --out names, which must be new or empty. Standard library only.
"""

import argparse
import hashlib
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
PROFILE = "profiles/op1f-1.7.3.json"
# Each pack: its folder here, its folder in the work folder (and the stem of its card), and the file it makes.
PACKS = (("iris", "iris", "iris.pack"),)


def run(work, words):
    print("  " + " ".join(words), flush=True)
    done = subprocess.run([sys.executable, "-I", "-B"] + words, cwd=work)
    if done.returncode != 0:
        raise SystemExit("build.py: %s answered %d" % (words[0], done.returncode))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--open-field", required=True, help="a checkout of open-field")
    parser.add_argument("--out", default=os.path.join(ROOT, "out"), help="where to build (new or empty)")
    parser.add_argument("--card-only", action="store_true", help="write the card from the recipe and stop")
    args = parser.parse_args(argv)

    checkout = os.path.abspath(args.open_field)
    for needed in ("tools/pack_build.py", "module/build_r6e_card.h", PROFILE, "linker"):
        if not os.path.exists(os.path.join(checkout, needed)):
            raise SystemExit("build.py: %s has no %s: is it a checkout of open-field?" % (checkout, needed))
    toolchain = os.path.join(checkout, "open-xy", "local", "toolchain", "bin")
    if not args.card_only and not os.path.isdir(toolchain):
        raise SystemExit("build.py: no toolchain at %s. open-field's docs/build.md says how to get it; "
                         "--card-only checks the recipe without it." % toolchain)

    out = os.path.abspath(args.out)
    if os.path.isdir(out) and os.listdir(out):
        raise SystemExit("build.py: %s is not empty" % out)
    work = os.path.join(out, "work")
    os.makedirs(work)
    for folder in ("tools", "linker", "profiles", "module"):
        shutil.copytree(os.path.join(checkout, folder), os.path.join(work, folder), ignore=shutil.ignore_patterns("__pycache__"))
    if os.path.isdir(os.path.join(checkout, "open-xy")):
        try:
            os.symlink(os.path.join(checkout, "open-xy"), os.path.join(work, "open-xy"))
        except OSError:                                 # a host that keeps links from its users: a copy does as well
            shutil.copytree(os.path.join(checkout, "open-xy"), os.path.join(work, "open-xy"), ignore=shutil.ignore_patterns(".git"))
    for source, folder, _ in PACKS:
        shutil.copytree(os.path.join(ROOT, source), os.path.join(work, folder), ignore=shutil.ignore_patterns("*.py", "__pycache__", "tests", "*.pack", "*.md", "changes.json", "img"))
        run(work, ["tools/pack_build.py", "card", "--recipe", folder + "/recipe.json", "--out", "%s/%s_card.s" % (folder, folder)])
    if args.card_only:
        print("build.py: the card is written; the pack was not built")
        return 0
    for _, folder, name in PACKS:
        run(work, ["tools/pack_build.py", "build3", "--recipe", folder + "/recipe.json", "--profile", PROFILE, "--out", name])
        run(work, ["tools/pack_build.py", "check", "--pack", name])
        made = os.path.join(out, name)
        shutil.copyfile(os.path.join(work, name), made)
        with open(made, "rb") as handle:
            data = handle.read()
        print("build.py: %s, %d bytes, SHA-256 %s" % (made, len(data), hashlib.sha256(data).hexdigest()))
    return 0


if __name__ == "__main__":
    sys.exit(main())
