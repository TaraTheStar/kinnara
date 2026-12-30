# kinnara

Packs for the OP-1 Field's [open-field](https://github.com/LaP0573/open-field) platform.

The kinnara are the celestial musicians of Hindu and Buddhist legend, half bird, who play for the gods. They come as a company; so do these.

| Pack | What it is | |
| --- | --- | --- |
| [iris](iris/) | A chord instrument after the Telepathic Instruments Orchid: chord buttons under the left hand, one root key under the right, a voicing dial, a bass, and performance modes. It plays whatever synth sound the unit is on | [manual](iris/manual.md) |

![iris: C7 held, the chord's name, the buttons held, and an iris in bloom for each note](iris/img/chord.png)

> **Unofficial, and at your own risk.** open-field changes an OP-1 Field's firmware, which can leave a unit unable to start and voids its warranty. It needs OS 1.7.3 or 1.7.3+1; a unit that has ever run OS 1.7.6 cannot take it. Nothing here is made or endorsed by Teenage Engineering or Telepathic Instruments.

## Building

Each pack's file on `main` (`iris/iris.pack`) is built and committed by a public run of the [`pack` workflow](.github/workflows/pack.yml), which says the file's SHA-256 in its summary. A version is released by a tag: the [`release` workflow](.github/workflows/release.yml) checks that the tagged file is what its sources build, and puts it on the branch [`stable`](https://github.com/TaraTheStar/kinnara/tree/stable), where open-field's install page reads it. To build one yourself:

Host checks need only `g++` and `python3`:

```bash
make test
make syntax OPEN_FIELD=<a checkout of open-field>
```

The pack needs a checkout of open-field with the Blackfin toolchain in its `open-xy/` folder (open-field's `docs/build.md`). The toolchain is a ready-made download for Windows and macOS; on Linux x86-64 it has to be compiled.

```bash
python3 -I build.py --open-field <a checkout of open-field>
```

It writes `out/iris.pack`. `--card-only` stops after checking the recipe, with no toolchain.

## Installing

With open-field and `base.pack` on the unit: put the unit in disk mode, copy `iris.pack` into `packs`, leave disk mode and restart. Delete the file to remove it. If a pack keeps the unit from starting, hold the help key while switching on: it starts without packs that once.

## What is where

| Path | What |
| --- | --- |
| `iris/` | The pack iris: its sources, recipe, manual, notes of each version, host tests, pictures of its page, and the built `iris.pack` |
| `tools/lint.py` | Refuses division and floating point in a pack's sources |
| `tools/thumb.py`, `tools/ppm_to_png.py` | The pictures in `iris/img/`, out of the page as the pack paints it (`make pictures`) |
| `build.py` | The build |
| `docs/design.md` | Why iris is shaped the way it is |

On-device code is freestanding C++: no library, no division, no floating point.

## Licence

[AGPL-3.0](LICENSE). open-field, whose headers the pack is compiled against, is MIT and is not in this repository.
