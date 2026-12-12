#!/usr/bin/env python3
"""Writes a build's own symbols file, next to its exe: one `address name` line for each function and datum the
link placed, read from that link's own output, so that every build (and every later version of one) says where
its own code and data are, for a modding framework, a debugger or a disassembler (#4750).

usage: linksymbols.py <exe> [--map <map>] [--no-demangle] [-o <file>]

The output is <exe without .exe>.symbols.txt (build/gta_sa.symbols.txt, build/linux/gta_sa.symbols.txt...), in
tools/export-symbols.py's plain format: one line a symbol, sorted by address, `address name`, then, after a tab, the
readable form where the name is decorated (llvm-undname for cl's and clang's MSVC names, llvm-cxxfilt for Itanium
ones; left out with a note when neither is on the PATH or in the devenv, or with --no-demangle). Its first line is a
comment that says which build it is:

    # gta_sa.exe i386 PE, base 0x400000, fixed, sha256 23343eaa...

`fixed` means the image is always loaded at that base (no relocations: the matching exes, LINK's non-matching link); a
`relocatable` one (the clang exe, /DYNAMICBASE) or a `PIE` one (the Linux port, its base 0) is listed at the base its
link placed it at, so at run time each address moves by (actual base - that base): a mod adds the module's real base
(GetModuleHandle(NULL), dl_iterate_phdr / getauxval(AT_PHDR)) to (address - base).

Where the addresses come from, the exe's kind deciding:

- **a PE exe of the matching link** (build/gta_sa.exe and build/gta_sa_normal.exe, which tools/build.py runs this for,
  and link7.py --matching's two): LINK's map of that link, build/link7/gta_sa.map, which both have every symbol at
  the same address of (the normal exe is LINK's own link, the compact exe that link after postlink.py's passes):
  export-symbols.py's names first (src/'s functions and data sections as the link placed them, tools/placed.py, then
  tools/libraries/'s and tools/report/functions.csv's), checked against the map as export-symbols.py checks them, then the
  map's other public names but LINK's own (#4869, #4873, #4886);
- **a PE exe with an MSVC-style map**, LINK 7.0's (link7.py --nonmatching, build/link7/gta_sa_nonmatching.map) or
  lld-link's (modern.py --link, build/modern*/gta_sa.map): its public and static symbols, Rva+Base;
- **an ELF executable** (the Linux port's, i386 or x86-64): its own symbol table, every FUNC and OBJECT symbol
  defined in a section. No map needed.

The map given is the exe's own: --map defaults to <exe without .exe>.map, and build/link7/gta_sa.map for build/'s two.

Names are the linker's, as export-symbols.py writes them: cl's and clang's decorated C++ names as they are, a C name
without the underscore its COFF symbol has (`_RwEngineInit` is `RwEngineInit`, `_Foo@8` is `Foo@8`), the asm's
Itanium names with their leading underscore (`_ZN6CGangs14SetGangWeaponsEsiii`), and the Linux port's Itanium and C
names as its ELF has them. Left out, as export-symbols.py leaves them out: IDA's placeholders (`sub_`, `unk_`...),
names with a `$`, cl's string and float constants (`??_C@`, `__real@`), and the linker's own: the import tables
(`__imp_`, `_IMPORT_DESCRIPTOR_`, `_NULL_THUNK_DATA`) and absolute or linker-defined symbols.

Anything wrong (no map, an exe or map it can't read, nothing found) ends it with an error, and the build that ran
it says the symbols file wasn't written.
"""
import hashlib
import importlib.util
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# LINK's map of the matching link, which the compact and normal exes have as theirs (linkmap.py)
MATCHING_MAP = os.path.join(ROOT, "build", "link7", "gta_sa.map")

_spec = importlib.util.spec_from_file_location("export_symbols", os.path.join(ROOT, "tools", "export-symbols.py"))
export_symbols = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(export_symbols)

# the linker's own names, not the game's
LINKER = re.compile(r"^(_?_imp_|_?__IMPORT_DESCRIPTOR_|_?__NULL_IMPORT_DESCRIPTOR|\x7f)|_NULL_THUNK_DATA$")
# what LINK writes for /DELAYLOAD besides the import tables LINKER has: its helper's tail merges, the DLLs' names, the
# descriptors' end and the delay-load tables' ends (\177 as LINK's map spells the byte)
LINK_OWN = re.compile(r"^(__tailMerge_|__sz_|__NULL_DELAY_IMPORT_DESCRIPTOR$|\\177)|_NULL_THUNK_DATA_DL[ABN]$")
# LINK's and lld-link's: section:offset, name, Rva+Base, flags, object
MSVC_LINE = re.compile(r"^ ([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8,16})(?: f)?(?: i)?\s+(\S.*)$")


class Failure(Exception):
    pass


def wanted(name):
    return name and not LINKER.search(name) and export_symbols.wanted(name, False)


def coff_name(symbol):
    """A COFF symbol as export-symbols.py names it, or None when it's left out."""
    if not wanted(symbol):
        return None
    name = export_symbols.linker_name(symbol)
    # the asm's Itanium names, C names to the assembler, get back the underscore their own name has
    if not wanted(name):
        return None
    return "_" + name if export_symbols.ITANIUM.match(name) else name


def add(found, address, name):
    """One more name at an address (an alias: a constructor's C1 and C2, a folded function), each once."""
    names = found.setdefault(address, [])
    if name not in names:
        names.append(name)


def pe_identity(data):
    """(machine, preferred base, whether it can be moved) from a PE image's headers."""
    if data[:2] != b"MZ":
        raise Failure("not a PE image")
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise Failure("not a PE image")
    machine, characteristics = struct.unpack_from("<H", data, pe + 4)[0], struct.unpack_from("<H", data, pe + 22)[0]
    magic = struct.unpack_from("<H", data, pe + 24)[0]
    if magic == 0x20b:
        base = struct.unpack_from("<Q", data, pe + 24 + 24)[0]
        dll = struct.unpack_from("<H", data, pe + 24 + 70)[0]
    else:
        base = struct.unpack_from("<I", data, pe + 24 + 28)[0]
        dll = struct.unpack_from("<H", data, pe + 24 + 70)[0]
    arch = {0x14c: "i386", 0x8664: "x86-64", 0xaa64: "arm64"}.get(machine, f"machine {machine:#x}")
    # relocations stripped, or no DYNAMIC_BASE: Windows loads it at its base or not at all
    moves = not characteristics & 1 and bool(dll & 0x40)
    return arch, base, moves


def matching_map_symbols(path):
    """{address: [name]} for the matching link (build/link7/gta_sa.map, LINK's map, which the compact and normal exes
    share): export-symbols.py's names first (tools/placed.py's, tools/libraries/'s and tools/report/functions.csv's), which have to be where LINK's map
    says they are, then every other public name the map has, one an address, at an address none of those names,
    leaving out LINK's own (the delay-load helper's and tables'). Until #4873 it also left out the names build.py's
    linker script used to set (config/aliases/'s and config/labels/'s, the libraries' labels), which the ld-format layout
    map listed only as the script's assignments: about 2,400 data names the sources define."""
    import linkmap

    placed = export_symbols.collect(False)
    found = {address: [name] for address, (name, _, _) in placed.items()}
    wrong = export_symbols.check_map(placed, path)
    if wrong:
        raise Failure("\n".join(wrong[:20]) + f"\n{len(wrong)} names aren't where the build puts them")
    for symbol in linkmap.read(path):
        if not linkmap.is_file(symbol) or LINK_OWN.search(symbol.name):
            continue
        name = coff_name(symbol.name)
        if name:
            found.setdefault(symbol.address, [name])
    return found


def msvc_map_symbols(path):
    """{address: [names]} from LINK's or lld-link's map: its publics and statics, at Rva+Base."""
    found = {}
    with open(path, errors="replace") as f:
        for line in f:
            m = MSVC_LINE.match(line.rstrip())
            if not m or m[1] == "0000" or m[5].startswith("<"):
                continue
            name = coff_name(m[3])
            if name:
                add(found, int(m[4], 16), name)
    return found


def elf_symbols(data):
    """(arch, base, is PIE, {address: [names]}) from an ELF executable's own symbol table."""
    bits = {1: 32, 2: 64}.get(data[4])
    if data[:4] != b"\x7fELF" or not bits or data[5] != 1:
        raise Failure("not a little-endian ELF file")
    wide = bits == 64
    header = "<HHIQQQIHHHHHH" if wide else "<HHIIIIIHHHHHH"
    (kind, machine, _, _, phoff, shoff, _, _, phentsize, phnum, shentsize, shnum, _) = \
        struct.unpack_from(header, data, 16)
    arch = {3: "i386", 62: "x86-64", 183: "arm64"}.get(machine, f"machine {machine}")
    loads = []
    for i in range(phnum):
        at = phoff + i * phentsize
        if wide:
            p_type, _, _, vaddr = struct.unpack_from("<IIQQ", data, at)
        else:
            p_type, _, vaddr = struct.unpack_from("<III", data, at)
        if p_type == 1:
            loads.append(vaddr)
    base = min(loads) if loads else 0
    sections = []
    for i in range(shnum):
        at = shoff + i * shentsize
        if wide:
            _, sh_type, _, _, offset, size, link, _, _, entsize = struct.unpack_from("<IIQQQQIIQQ", data, at)
        else:
            _, sh_type, _, _, offset, size, link, _, _, entsize = struct.unpack_from("<IIIIIIIIII", data, at)
        sections.append((sh_type, offset, size, link, entsize))
    found = {}
    tables = [s for s in sections if s[0] == 2]
    if not tables:
        raise Failure("the ELF has no symbol table (stripped?)")
    for _, offset, size, link, entsize in tables:
        strings = sections[link][1]
        for at in range(offset + entsize, offset + size, entsize):
            if wide:
                name, info, _, shndx, value, _ = struct.unpack_from("<IBBHQQ", data, at)
            else:
                name, value, _, info, _, shndx = struct.unpack_from("<IIIBBH", data, at)
            # a FUNC, OBJECT or IFUNC defined in a section of its own (not undefined, absolute or common)
            if info & 0xf not in (1, 2, 10) or shndx == 0 or shndx >= 0xff00:
                continue
            end = data.index(b"\0", strings + name)
            symbol = data[strings + name:end].decode("latin-1")
            if wanted(symbol):
                add(found, value, symbol)
    return arch, base, kind == 3, found


def write(exe, map_path=None, output=None, demangle=True, quiet=False):
    """Writes exe's symbols file; returns its path. Raises Failure with the reason when it can't."""
    if not os.path.exists(exe):
        raise Failure(f"no {exe}")
    with open(exe, "rb") as f:
        data = f.read()
    digest = hashlib.sha256(data).hexdigest()
    stem = exe[:-4] if exe.lower().endswith(".exe") else exe
    output = output or stem + ".symbols.txt"
    if data[:4] == b"\x7fELF":
        arch, base, pie, found = elf_symbols(data)
        kind, placement = "ELF", "PIE" if pie else "fixed"
    else:
        arch, base, moves = pe_identity(data)
        kind, placement = "PE", "relocatable" if moves else "fixed"
        if not map_path:
            own = stem + ".map"
            map_path = own if os.path.exists(own) else MATCHING_MAP
        if not os.path.exists(map_path):
            raise Failure(f"no {map_path}, the link's map, to read the symbols from")
        with open(map_path, errors="replace") as f:
            head = f.read(4096)
        if "Preferred load address" not in head:
            raise Failure(f"{map_path} isn't a map of LINK's or lld-link's")
        if os.path.abspath(map_path) == MATCHING_MAP:
            found = matching_map_symbols(map_path)
        else:
            found = msvc_map_symbols(map_path)
    if not found:
        raise Failure(f"no symbols found for {exe}")
    readable = {}
    if demangle:
        try:
            readable = export_symbols.demangled({name for names in found.values() for name in names})
        except SystemExit as e:
            print(f"{os.path.basename(output)}: no readable third column ({e})")
    width = 16 if base + max(found) > 0xffffffff else 8
    with open(output, "w", newline="\n") as f:
        f.write(f"# {os.path.basename(exe)} {arch} {kind}, base {base:#x}, {placement}, sha256 {digest}\n")
        for address, names in sorted(found.items()):
            for name in names:
                f.write(f"{address:0{width}x} {name}" + (f"\t{readable[name]}" if name in readable else "") + "\n")
    if not quiet:
        shown = os.path.relpath(output, ROOT) if os.path.abspath(output).startswith(ROOT + os.sep) else output
        print(f"{shown}: {sum(map(len, found.values()))} symbols of {os.path.basename(exe)} ({arch} {kind}, "
              f"base {base:#x}, {placement})")
    return output


def run(exe, map_path=None):
    """write, for a build: whether it worked, having said why not."""
    try:
        write(exe, map_path)
        return True
    except (Failure, OSError, struct.error, ValueError) as e:
        print(f"the symbols file of {exe} wasn't written: {e}")
        return False


def main():
    args = sys.argv[1:]
    options = {}
    for flag in ("--map", "-o"):
        if flag in args:
            at = args.index(flag)
            options[flag] = args[at + 1]
            del args[at:at + 2]
    demangle = "--no-demangle" not in args
    args = [a for a in args if a != "--no-demangle"]
    if len(args) != 1 or args[0].startswith("-"):
        sys.exit(__doc__)
    try:
        write(args[0], options.get("--map"), options.get("-o"), demangle)
    except (Failure, OSError, struct.error, ValueError) as e:
        sys.exit(f"the symbols file of {args[0]} wasn't written: {e}")


if __name__ == "__main__":
    main()
