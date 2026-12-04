# Copyright

FTL: Rewind is licensed under `GPL-3.0-or-later`, see [LICENSE](LICENSE).

## Code from FTL: Hyperspace

From [FTL: Hyperspace](https://github.com/FTL-Hyperspace/FTL-Hyperspace) (`GPL-3.0-or-later`, by the Hyperspace
contributors):

- **`base/`**: the ZHL hook runtime, the function lists and structures of FTL's executable, the generator that makes
  C++ of them, and the toolchain files. [base/README.md](base/README.md) lists what comes from where and what was
  changed. [base/COPYRIGHT-Hyperspace.md](base/COPYRIGHT-Hyperspace.md) is Hyperspace's own copyright file.
- **Pieces in `src/`**, each marked in its file: the seeded runs (`RewindSeeds.cpp`, `RewindSeeds.h`), the `Global`
  class (`Global.h`), fixes of vanilla bugs (`RewindBase.cpp`), the user folder override (`RewindProfiles.cpp`) and the
  top of a system's power bars (`RewindUiLogic.cpp`). Changed for FTL: Rewind on 2026-11-04.

## Code adapted from FTL Hindsight

Two files are adapted from [FTL Hindsight](https://codeberg.org/jicka/FTL-Hindsight) version 4.0.5, (c) jicka,
licensed under the GNU Affero General Public License, version 3 (`AGPL-3.0`; its text:
[LICENSE-AGPL-3.0](LICENSE-AGPL-3.0)). They are what lets FTL: Rewind put a demo's run into FTL Hindsight's database
(HINDSIGHT in the demo browser, `-verify ... -hindsight`):

- **`src/RewindHindsightParse.cpp`**: adapted from Hindsight's save reader (`source/parser.py`), translated from
  Python to C++. It reads a save the game has just written, and takes the ships' layouts from the game's own data
  first.
- **`src/RewindHindsightTrack.cpp`**: adapted from Hindsight's run tracker and database layout (`source/run.py`,
  `source/database_init.py`), translated from Python to C++. It writes into a database of the export's own, in
  FTL: Rewind's transactions, and takes the sectors' types and names from the game. The top of the file lists each
  way it differs from `run.py`, and why.

Adapted for FTL: Rewind in December 2026. Both files stay under the AGPL-3.0, as FTL Hindsight is, and say so at their
top. Section 13 of the GPL-3.0 allows them in FTL: Rewind's builds; the AGPL's section 13 (users interacting with the
program over a network) then applies to those builds as a whole. The web player's build (`REWIND_WEB`) leaves them
out.

`src/RewindHindsight.cpp`, FTL: Rewind's own code (`GPL-3.0-or-later`), finds Hindsight's database and reads its
`config.ini` the way Hindsight does (`source/read_config.py`), so as to work with it.

## Bundled code with its own license

- **ZHL** (`base/zhl/`, parts of `base/libzhlgen/`): MIT, (c) 2016 _Kilburn; the Hyperspace team's changes under
  `GPL-3.0-or-later`.
- **Mologie Detours** (`base/third_party/detours/`): MIT, (c) 2011 Oliver Kuckertz.
- **HDE32 & HDE64** (`base/third_party/detours/hde32`, `hde64`): BSD 2-Clause, (c) 2008-2009 Vyacheslav Patkov.
- **RapidXML** (`base/third_party/rapidxml/`): MIT, (c) 2006, 2009 Marcin Kalicinski.
- **musl** (`src/musl/`): math routines from [musl](https://musl.libc.org/) 1.2.6, under musl's MIT license (see
  `src/musl/COPYRIGHT`). Much of that code carries Sun Microsystems' FreeBSD msun notice or ARM's MIT notice, kept in
  each file. The changes are listed in `src/musl/README.md`.
- **zlib** (linked into FTL: Rewind, from vcpkg): the zlib license, (c) 1995-2024 Jean-loup Gailly and Mark Adler.
- **SQLite** (`base/third_party/sqlite/`, version 3.53.2, its amalgamation unchanged): in the public domain. Not in
  the web player's build.

The full license texts of ZHL, Detours, HDE and RapidXML are in
[base/COPYRIGHT-Hyperspace.md](base/COPYRIGHT-Hyperspace.md).

## Not covered by this license

- **FTL: Faster Than Light** and all of its files are (c) Subset Games. None of them are part of FTL: Rewind; players
  use their own copy of the game.
