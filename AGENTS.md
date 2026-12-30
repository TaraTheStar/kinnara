# AGENTS.md — operating instructions for this repo

How to work in kinnara, a collection of packs for the OP-1 Field's open-field
platform. Each pack is a folder. What iris is and how it is played is in
`iris/README.md` and `iris/manual.md`; why it is shaped this way is in `docs/design.md`.

## Verify

```sh
make test
make test-pack OPEN_FIELD=.deps/open-field
make syntax OPEN_FIELD=.deps/open-field
python3 -I build.py --open-field .deps/open-field --card-only --out <a new folder>
```

All four must pass before a commit. None needs the Blackfin toolchain or the
instrument. `.deps/open-field` is a checkout of open-field; CI pins the commit
in `.github/workflows/test.yml`, so move the two together.

`make preview OPEN_FIELD=.deps/open-field` paints the page into
`build/page-*.png`. Look at them after any change to the page, and run
`make pictures OPEN_FIELD=.deps/open-field` so the three in `iris/img/` follow.

## Rules

- **On-device code is freestanding C++**: no library, no division, no
  remainder, no floating point. `tools/lint.py` refuses them.
  `iris/iris_core.h` keeps to that so the one file runs in the pack and in
  the tests.
- **The engine's state is touched only inside `op1f_mask` sections**, and no
  call of the base's is made inside one.
- **No firmware and nothing of Teenage Engineering's goes into the
  repository**, in any form. Neither does the unit's serial number, which is
  part of its MTP address.
- **A choice of feel goes to the owner before it is built**: key layout, what
  a knob does, timing, what the page shows. Bring options.
- **`iris/iris.pack` is committed by the `pack` workflow, never by hand.** It
  builds on every change to a pack's sources on `main` and commits the file
  when it differs. Nothing reaches an owner by that.
- **A version goes out by a tag, and only when the owner says so.** The tag
  `iris-v<version>` goes on a commit of `main` that holds the pack built from
  its own sources: the one the `pack` workflow made, or a later one. The
  `release` workflow checks the tag against the recipe, the notes and a fresh
  build, makes the GitHub release, and writes that version's files to the
  branch `stable`, which open-field's install page reads. `stable` is never
  written by hand.
- **Copy a pack to the unit only when asked to for that build.** A new pack
  takes effect after a restart.
- **A change in what the player meets** goes into the pack's `manual.md`, and into its
  `changes.json` under a new version, with `version` in its `recipe.json`.
  Both are read by open-field's install page: write them for someone holding
  the unit.
