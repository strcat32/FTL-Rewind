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

## Bundled code with its own license

- **ZHL** (`base/zhl/`, parts of `base/libzhlgen/`): MIT, (c) 2016 _Kilburn; the Hyperspace team's changes under
  `GPL-3.0-or-later`.
- **Mologie Detours** (`base/third_party/detours/`): MIT, (c) 2011 Oliver Kuckertz.
- **HDE32 & HDE64** (`base/third_party/detours/hde32`, `hde64`): BSD 2-Clause, (c) 2008-2009 Vyacheslav Patkov.
- **RapidXML** (`base/third_party/rapidxml/`): MIT, (c) 2006, 2009 Marcin Kalicinski.
- **musl** (`src/musl/`): math routines from [musl](https://musl.libc.org/) 1.2.6, under musl's MIT license (see
  `src/musl/COPYRIGHT`). Much of that code carries Sun Microsystems' FreeBSD msun notice or ARM's MIT notice, kept in
  each file. The changes are listed in `src/musl/README.md`.
- **zlib** (linked into `FTLRewind.dll`, from vcpkg): the zlib license, (c) 1995-2024 Jean-loup Gailly and Mark Adler.

The full license texts of ZHL, Detours, HDE and RapidXML are in
[base/COPYRIGHT-Hyperspace.md](base/COPYRIGHT-Hyperspace.md).

## Not covered by this license

- **FTL: Faster Than Light** and all of its files are (c) Subset Games. None of them are part of FTL: Rewind; players
  use their own copy of the game.
- **The FTL 1.6.9 downgrade patches** the installer downloads from the Hyperspace team's FTL-Version-Rollback
  (github.com/FTL-Hyperspace/FTL-Version-Rollback) keep their own terms.
