#!/usr/bin/env python3
"""Makes leechcraft.app self-contained: bundle.sh runs this once everything loaded at runtime is in place.

  machofix.py <app> <homebrew-prefix>

Adds the QML modules LeechCraft's QML files import and every library the binaries in the bundle link to,
makes the binaries look for them in Contents/Frameworks, collects the debug info of LeechCraft's own ones,
and sets the macOS version they all need.
"""

import json
import os
import re
import shutil
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

LC_RPATH = 0x8000001C
LC_BUILD_VERSION = 0x32
# LC_LOAD_DYLIB, LC_LOAD_WEAK_DYLIB, LC_REEXPORT_DYLIB, LC_LOAD_UPWARD_DYLIB
LC_DEPS = 0xC, 0x80000018, 0x8000001F, 0x80000023


def macho_files(root):
    def is_macho(path):
        with open(path, "rb") as f:
            return f.read(4) == b"\xcf\xfa\xed\xfe"

    paths = [os.path.join(where, name) for where, _, names in os.walk(root) for name in names]
    return sorted(path for path in paths if not os.path.islink(path) and is_macho(path))


def read_info(path):
    """Returns the non-system libraries a binary links to, its rpaths and the macOS version it needs."""
    with open(path, "rb") as f:
        count, size = struct.unpack("<16x2I8x", f.read(32))
        commands = f.read(size)

    deps, rpaths, macos = [], [], 0
    for _ in range(count):
        # what follows the command and its size is the offset of a string for the commands having one
        command, size, offset = struct.unpack_from("<3I", commands)
        string = commands[offset:size].split(b"\0")[0]
        if command in LC_DEPS and not string.startswith((b"/usr/lib/", b"/System/")):
            deps.append(string.decode())
        elif command == LC_RPATH:
            rpaths.append(string.decode())
        elif command == LC_BUILD_VERSION:
            macos, = struct.unpack_from("<12xI", commands)
        commands = commands[size:]
    return deps, rpaths, macos


def run(*command):
    proc = subprocess.run(command, stderr=subprocess.PIPE, text=True)
    if proc.returncode:
        sys.exit(f"{' '.join(command)}: {proc.stderr}")


def add_qml(contents, qt):
    """Adds the imported QML modules, but not the ones nested in them that nothing imports.

    Their plugins go to PlugIns and get symlinked back, as code signing doesn't expect code in Resources.
    """
    scanner = [f"{qt}/libexec/qmlimportscanner", "-rootPath", f"{contents}/Resources/share/qml6", "-importPath", f"{qt}/qml"]
    imports = json.loads(subprocess.run(scanner, stdout=subprocess.PIPE, check=True).stdout)
    os.makedirs(f"{contents}/PlugIns/quick")

    def copy(src, dest):
        os.makedirs(dest, exist_ok=True)
        for entry in os.scandir(src):
            target = f"{dest}/{entry.name}"
            if entry.is_dir():
                if not os.path.exists(f"{entry.path}/qmldir"):
                    copy(entry.path, target)
            elif entry.name.endswith(".dylib"):
                plugin = f"{contents}/PlugIns/quick/{entry.name}"
                shutil.copy(entry.path, plugin)
                os.symlink(os.path.relpath(plugin, dest), target)
            else:
                shutil.copy(entry.path, target)

    # LeechCraft's own C++ modules have no path
    for path in {module["path"] for module in imports if module["type"] == "module" and "path" in module}:
        copy(path, f"{contents}/Resources/qml/{os.path.relpath(path, f'{qt}/qml')}")


def fix(contents, prefix):
    frameworks = f"{contents}/Frameworks"
    origins = {}
    changes = {}

    def add(src, dest):
        if os.path.isdir(src):
            shutil.copytree(src, dest, symlinks=True, ignore=shutil.ignore_patterns("Headers", "*.prl"))
        else:
            shutil.copy(src, dest)
        origins[dest] = src
        for path in macho_files(dest) or [dest]:
            origins[path] = src + path[len(dest):]
            binaries.append(path)

    binaries = macho_files(contents)
    for path in binaries:  # grows with every added library
        deps, rpaths, _ = read_info(path)
        changes[path] = args = []
        for dep in deps:
            # Some.framework/Versions/A/Some or libsome.dylib
            name = re.search(r"[^/]+\.framework/.+|[^/]+$", dep)[0]
            library = name.split("/")[0]
            # relative references are to libraries of the same package or to Qt frameworks
            candidates = [dep[:-len(name)]] if dep.startswith("/") else [os.path.dirname(origins.get(path, path)), f"{prefix}/Frameworks"]
            src = next((os.path.realpath(f"{where}/{library}") for where in candidates if os.path.exists(f"{where}/{library}")), None)
            dest = f"{frameworks}/{library}"
            if not os.path.exists(dest):
                if not src:
                    sys.exit(f"{path}: cannot find {dep}")
                add(src, dest)
            elif src and origins.get(dest, src) != src:
                sys.exit(f"{path}: needs {src}, but {library} is already taken from {origins[dest]}")

            if dep != f"@rpath/{name}":
                args += ["-change", dep, f"@rpath/{name}"]

        rpath = f"@loader_path/{os.path.relpath(frameworks, os.path.dirname(path))}"
        for other in set(rpaths) - {rpath}:
            args += ["-delete_rpath", other]
        if rpath not in rpaths:
            args += ["-add_rpath", rpath]

    def apply(path):
        os.chmod(path, os.stat(path).st_mode | 0o200)  # Homebrew's files are read-only
        if re.match(r"(lib)?leechcraft|lc_", os.path.basename(path)):
            # macOS's crash reports have files and lines for binaries with a .dSYM next to them, but not if LLVM's dsymutil made it
            run("/usr/bin/dsymutil", path)
        else:
            # Homebrew's libraries take up almost twice the space with their local symbols
            run("strip", "-x", path)
        if changes[path]:
            run("install_name_tool", *changes[path], path)

    with ThreadPoolExecutor() as pool:
        list(pool.map(apply, binaries))
    return binaries


def check(contents, binaries):
    """Checks that the binaries find all their libraries in the bundle, returning the macOS version they need."""
    needed = 0
    for path in binaries:
        deps, rpaths, macos = read_info(path)
        where = [os.path.normpath(rpath.replace("@loader_path", os.path.dirname(path))) for rpath in rpaths]
        missing = [dep for dep in deps if not os.path.exists(dep.replace("@rpath", f"{contents}/Frameworks"))]
        if where != [os.path.normpath(f"{contents}/Frameworks")] or missing:
            sys.exit(f"{path}: bad rpaths {rpaths} or missing libraries {missing}")
        needed = max(needed, macos)
    return f"{needed >> 16}.{needed >> 8 & 0xFF}"


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    contents, prefix = f"{sys.argv[1]}/Contents", sys.argv[2]

    add_qml(contents, f"{prefix}/share/qt")
    binaries = fix(contents, prefix)

    macos = check(contents, binaries)
    run("plutil", "-replace", "LSMinimumSystemVersion", "-string", macos, f"{contents}/Info.plist")
    print(f"{len(binaries)} binaries need nothing but the bundle and macOS {macos}")


if __name__ == "__main__":
    main()
