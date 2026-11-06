"""Packs a folder as a .tar.gz for Linux, with the file modes Linux needs: package-release.ps1 runs it for the Linux
bundle (Windows' file system keeps no modes, and Windows' tar marks nothing executable).

    python -I tools/pack-tar.py <folder> <archive.tar.gz> <root name> <executable>...

The archive holds <root name>/ with the folder's files, owned by root; the executables (paths inside the folder, such
as install.sh and rewind/FTLRewind) get 755, everything else 644, folders 755. An executable that is a script must
start with #! and have Linux line endings: a carriage return would stop it from running.
"""
import os
import sys
import tarfile
import time

folder, archive, root = sys.argv[1:4]
executables = set(sys.argv[4:])
now = int(time.time())

names = []
for here, dirs, files in os.walk(folder):
    dirs.sort()
    rel = os.path.relpath(here, folder).replace(os.sep, "/")
    rel = "" if rel == "." else rel + "/"
    names += [(rel + d, True) for d in dirs]
    names += [(rel + f, False) for f in sorted(files)]
missing = executables - {n for n, is_dir in names if not is_dir}
if missing:
    sys.exit(f"pack-tar: not in {folder}: {', '.join(sorted(missing))}")


def entry(name, mode, kind, size=0):
    info = tarfile.TarInfo(f"{root}/{name}" if name else root)
    info.type, info.mode, info.size, info.mtime = kind, mode, size, now
    info.uid = info.gid = 0
    info.uname = info.gname = "root"
    return info


with tarfile.open(archive, "w:gz", format=tarfile.GNU_FORMAT) as tar:
    tar.addfile(entry("", 0o755, tarfile.DIRTYPE))
    for name, is_dir in sorted(names):
        if is_dir:
            tar.addfile(entry(name, 0o755, tarfile.DIRTYPE))
            continue
        path = os.path.join(folder, name)
        with open(path, "rb") as f:
            data = f.read()
        if name in executables and not data.startswith(b"\x7fELF"):
            if not data.startswith(b"#!") or b"\r" in data:
                sys.exit(f"pack-tar: {name} is not a script with Linux line endings")
        with open(path, "rb") as f:
            tar.addfile(entry(name, 0o755 if name in executables else 0o644, tarfile.REGTYPE, len(data)), f)
print(f"pack-tar: {archive}: {len(names)} entries")
