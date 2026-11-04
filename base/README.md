# base: the hook runtime and FTL's definitions

This folder comes from [FTL: Hyperspace](https://github.com/FTL-Hyperspace/FTL-Hyperspace) (`GPL-3.0-or-later`), at
its commit `1b05a07a750f5f0ba9ace37ae1c58bd6bc5a04ea`: the hook runtime that lets a DLL change FTL's functions, and the
function lists and structures that describe FTL's executable. Their license and the licenses of the parts below are in
[COPYRIGHT-Hyperspace.md](COPYRIGHT-Hyperspace.md) (Hyperspace's own `COPYRIGHT.md`).

| Here | In Hyperspace | What it is |
|------|---------------|------------|
| `zhl/` | `src/zhl/` | ZHL, the hook runtime (by _Kilburn, MIT; extended by the Hyperspace team): signature scanning, hooks, the calls of the original functions |
| `libzhlgen/functions/win32/` | `libzhlgen/test/functions/win32/` | the function lists (`<FTL version>/*.zhl`) and FTL's structures (`FTLGameStripped.h`) |
| `libzhlgen/lua/` | `libzhlgen/lua/` | the Lua generator that turns them into C++ (`parsefuncs.lua`, `cparser.lua`) |
| `FTLGame.h` | `src/FTLGame.h` | what the generated definitions include first |
| `helpers/` | `src/helpers/` | memory protection for the hooks |
| `third_party/detours/` | `third_party/detours/` | Mologie Detours (Oliver Kuckertz, MIT) and HDE32/HDE64 (Vyacheslav Patkov, BSD 2-Clause): the instruction lengths the hooks need |
| `third_party/rapidxml/` | `third_party/rapidxml/` | RapidXML (Marcin Kalicinski, MIT), which the generated definitions include |
| `toolchain/` | `.devcontainer/toolchains/`, `.devcontainer/triplets/` | the CMake toolchain and the vcpkg triplet for FTL's 32-bit Windows target |

The build (`tools/build.sh`, in Hyperspace's build container `hs-devcontainer`) generates FTL's definitions from the
function lists, as Hyperspace's build does.

## Changes

Changed for FTL: Rewind on 2026-11-04:

- `zhl/zhl.cpp`: a signature that isn't found stops the game with a Windows message box instead of SDL's.
- `zhl/SigScan.cpp`, `zhl/SigScan.h`, `zhl/zhl_definitions.cpp`: a signature `@<rva>` gives a function's or a
  variable's address itself, without a scan.
- `libzhlgen/lua/parsefuncs.lua`: the FTL build to generate for (a sixth argument); the structures' parts for other
  builds are left out.
- `libzhlgen/functions/win32/FTLGameStripped.h`: the fields of FTL 1.6.14 and 1.6.22.
- `libzhlgen/functions/win32/1.6.14/` and `1.6.22/`: new, the function lists of those builds, made from 1.6.9's.
