#!/usr/bin/env python3
"""Writes rewind_memory.txt, the memory map FTLRewind.dll reads as it starts: what a memory snapshot holds besides the
arena, and which code allocates outside it.

    python3 tools/memory-map.py tools/memory-maps/<FTL version>.txt <FTLRewind.dll> <out file>
    python3 tools/memory-map.py tools/memory-maps/linux-<FTL version>.txt <FTLRewind.so> <out file> <FTLRewind.map>

FTLGame.exe's part depends on that build of FTL only, and is kept in tools/memory-maps/ for each (FTL.amd64's too:
linux-<version>.txt). FTLRewind.so's part comes from its linker's map (so_part). FTLRewind.dll's part
comes from the DLL's COFF symbol table: its linker lays out global variables object by object in link order, the
program's own objects first and the libraries after them.
- dll_globals: FTL: Rewind's global variables. lld puts the zero-initialized ones in the virtual tail of .data: there,
  ZHL's generated function and variable definitions (constant after start-up) come first, Rewind's own variables next,
  the libraries' last.
- dll_library_code: FTLRewind.dll's libraries, which the linker puts after Rewind's own objects (zlib, libstdc++, the
  C runtime, winpthreads, libgcc): from the first of them to the end of the code. Their variables aren't in
  snapshots, so what they allocate stays out of the arena too,
- dll_arena_code: but for the game's own allocator among them, operator new (everyone's C++ objects).
Addresses are written relative to each module's base (RVAs), so a relocated module works the same.
"""
import re
import struct
import subprocess
import sys

SYMBOL = re.compile(r"\[\s*\d+\]\(sec\s+(-?\d+)\)\(fl 0x\w+\)\(ty\s+(\w+)\)\(scl\s+(\d+)\) \(nx \d+\) 0x([0-9a-f]+) (.*)")
DLL_LIBRARY = re.compile(r"^(__ZNSt|__ZGVNSt|__ZNKSt|___native_|__CRT_MT$|__ZN9__gnu_cxx|__ZN10__cxxabiv1)")
ZHL_DEFINITION = re.compile(r"^__ZN\d+_(func|var)\d+L")
# Functions of FTLRewind.dll's libraries, the first of which starts their code (zlib's, then the runtimes').
DLL_LIBRARY_CODE = re.compile(r"^(_adler32|_crc32|_deflate|_inflate|_compress|_uncompress|_zlibVersion|_zError|_zcalloc"
                              r"|___do_global_dtors$|___main$)")
DLL_ARENA_CODE = ("__Znwj",)


def pe_sections(path):
    """name -> (virtual address, virtual size, raw size), from the PE section table."""
    raw = open(path, "rb").read()
    pe = struct.unpack_from("<I", raw, 0x3C)[0]
    count, optional = struct.unpack_from("<H", raw, pe + 6)[0], struct.unpack_from("<H", raw, pe + 20)[0]
    found = {}
    for i in range(count):
        at = pe + 24 + optional + 40 * i
        name = raw[at:at + 8].rstrip(b"\0").decode()
        vsize, vaddr, rawsize = struct.unpack_from("<III", raw, at + 8)
        found[name] = (vaddr, vsize, rawsize)
    return found


def sections(path):
    out = subprocess.run(["objdump", "-h", path], capture_output=True, text=True, check=True).stdout
    found = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) >= 4 and parts[0].isdigit() and parts[1].startswith("."):
            found[int(parts[0]) + 1] = (parts[1], int(parts[3], 16), int(parts[2], 16))  # COFF numbers are 1-based
    return found


def image_base(path):
    out = subprocess.run(["objdump", "-p", path], capture_output=True, text=True, check=True).stdout
    return int(re.search(r"^ImageBase\s+([0-9a-f]+)", out, re.M).group(1), 16)


def symbols(path, wanted):
    """(address, name, section) of the symbols in the wanted sections, sorted by address."""
    secs = sections(path)
    numbers = {n for n, (name, _, _) in secs.items() if name in wanted}
    out = subprocess.run(["objdump", "-t", path], capture_output=True, text=True, check=True).stdout
    found = []
    for line in out.splitlines():
        m = SYMBOL.match(line)
        if not m or int(m.group(1)) not in numbers:
            continue
        name = m.group(5)
        if name.startswith("."):
            # A COMDAT section's symbol (".data$_ZZN...") is the only one some variables have.
            if "$" not in name:
                continue
            name = "_" + name.split("$", 1)[1]
        number = int(m.group(1))
        _, vma, _ = secs[number]
        value = int(m.group(4), 16)
        found.append((value if value >= vma else vma + value, name, number))
    return sorted(found), secs


def dll_part(dll):
    """FTLRewind.dll's lines, as text."""
    lines = []
    # In the initialized part of .data, from its start to the first library variable; in the zero-initialized part,
    # from the end of ZHL's definitions to the first library variable.
    base = image_base(dll)
    data, secs = symbols(dll, {".data", ".bss"})
    rva, vsize, rawsize = pe_sections(dll)[".data"]
    start, zero, end = base + rva, base + rva + rawsize, base + rva + vsize
    stop = next(a for a, n, _ in data if start + 0x100 < a < zero and DLL_LIBRARY.match(n))
    lines.append("dll_globals %x %x" % (start - base, stop - base))
    last_definition = max(a for a, n, _ in data if zero <= a < end and ZHL_DEFINITION.match(n))
    own = min(a for a, n, _ in data if last_definition < a < end and not ZHL_DEFINITION.match(n))
    libraries = next(a for a, n, _ in data if own < a < end and DLL_LIBRARY.match(n))
    lines.append("dll_globals %x %x" % (own - base, libraries - base))

    # FTLRewind.dll's libraries' code, and the game's allocator in it.
    funcs, secs = symbols(dll, {".text"})
    _, vma, size = next(s for s in secs.values() if s[0] == ".text")
    begin = min(a for a, n, _ in funcs if DLL_LIBRARY_CODE.match(n))
    lines.append("dll_library_code %x %x" % (begin - base, vma + size - base))
    for name in DLL_ARENA_CODE:
        at = next(a for a, n, _ in funcs if n == name)
        if at < begin:
            continue   # (in Rewind's own code: in the arena anyway)
        nxt = min(a for a, _, _ in funcs if a > at)
        lines.append("dll_arena_code %x %x" % (at - base, nxt - base))
    return lines


MAP_LINE = re.compile(r"\s*([0-9a-f]+)\s+[0-9a-f]+\s+([0-9a-f]+)\s+\d+ (.*)$")


def link_map(path):
    """lld's map (-Wl,-Map): {output section: (address, size, [(address, size, input file)])}."""
    found, current = {}, None
    for line in open(path, encoding="utf-8", errors="replace"):
        m = MAP_LINE.match(line.rstrip("\n"))
        if not m:
            continue
        at, size, rest = int(m.group(1), 16), int(m.group(2), 16), m.group(3)
        depth = len(rest) - len(rest.lstrip(" "))
        if depth == 0:
            current = found.setdefault(rest.strip(), (at, size, []))
        elif depth == 8 and current is not None:
            current[2].append((at, size, rest.strip().rsplit(":(", 1)[0]))
    return found


def so_part(so_map):
    """FTLRewind.so's lines, as text, from its linker's map. lld lays out input sections in link order: the C runtime's
    start files, ZHL's generated definitions of FTL (generated/FTLGameELF64.cpp: constant after start-up), Rewind's own
    objects (and base/'s: ZHL, the detours code), then the libraries' archives (zlib, libstdc++) and the end files.
    Addresses are relative to the module's start (it is linked at 0).
    - dll_globals: the runs of Rewind's own objects' variables (and base/'s) in .data and .bss;
    - dll_library_code: the archives' code, from the first of them to the end of .text. (Rewind's own operator new is
      in Rewind's code: no dll_arena_code.)"""
    sections = link_map(so_map)

    def own(name):
        return name.startswith("CMakeFiles/") and ".a(" not in name and "/generated/" not in name

    lines = []
    for out in (".data", ".bss"):
        run = None
        for at, size, name in sections[out][2]:
            if own(name) and size:
                run = [at, at + size] if run is None else [run[0], at + size]
            elif size and run:
                lines.append("dll_globals %x %x" % tuple(run))
                run = None
        if run:
            lines.append("dll_globals %x %x" % tuple(run))
    at, size, inputs = sections[".text"]
    begin = min(a for a, s, name in inputs if ".a(" in name and s)
    late = [name for a, s, name in inputs if a >= begin and s and own(name)]
    if late:
        raise SystemExit("Rewind's own code after the libraries' in .text: %s" % late[0])
    lines.append("dll_library_code %x %x" % (begin, at + size))
    return lines


def main():
    if len(sys.argv) not in (4, 5):
        raise SystemExit(__doc__)
    kept, dll, target = sys.argv[1:4]
    lines = ["# FTL: Rewind memory map, written by tools/memory-map.py. RVAs: begin end."]
    lines += ["%s %x %x" % (kind, int(a, 16), int(b, 16)) for kind, a, b in
              (line.split()[:3] for line in open(kept, encoding="utf-8") if line.startswith("exe_"))]
    if open(dll, "rb").read(4) == b"\x7fELF":
        if len(sys.argv) != 5:
            raise SystemExit("FTLRewind.so's part needs its linker's map: " + __doc__)
        lines += so_part(sys.argv[4])
    else:
        lines += dll_part(dll)
    with open(target, "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
