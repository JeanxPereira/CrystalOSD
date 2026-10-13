import argparse
import os
import re
import shutil
import sys
import time

IDADIR = r"C:\Program Files\IDA Professional 9.4"
DATA_HOME = os.environ.get("CRYSTALOSD_DATA", "D:/CodingProjects/CrystalOSD-Data").replace("\\", "/").rstrip("/")
ASM_HOME = os.environ.get("CRYSTALOSD_ASM", "D:/CodingProjects/CrystalOSD-Decomp-Legacy/asm").replace("\\", "/").rstrip("/")
BUILDS = {
    "hdd": ("dumps/hddosd-host/hddosd.elf", "hddosd-110U"),
    "rom": ("dumps/rom-0230A-clock-ee-00100000.bin", "rom-0230A"),
}
BINARY_BASE = {"rom": 0x100000}
SPLITS = {"rom": (0x200000,)}
GP = {"hdd": {0x200000: 0x377970}, "rom": {0x100000: 0x160570, 0x200000: 0x2CFEF0}}
SYMBOLS = {"hdd": os.path.join(os.path.dirname(ASM_HOME), "symbol_addrs.txt")}
GP_SREG = "gp"
PROCESSOR = "r5900l"


def source(build):
    return os.path.join(DATA_HOME, BUILDS[build][0])


def base_db(build):
    return os.path.join(DATA_HOME, "ida", BUILDS[build][1] + ".i64")


def idapro():
    os.environ.setdefault("IDADIR", IDADIR)
    import idapro as module
    return module


def build(name):
    out = base_db(name)
    if os.path.exists(out):
        print(f"base exists: {out}")
        return out
    os.makedirs(os.path.dirname(out), exist_ok=True)
    ida = idapro()
    started = time.time()
    args = f'-p{PROCESSOR} -o"{out[:-4]}"'
    if name in BINARY_BASE:
        args = f'-p{PROCESSOR} -T"Binary file" -b{BINARY_BASE[name] >> 4:X} -o"{out[:-4]}"'
    rc = ida.open_database(source(name), True, args=args)
    if rc != 0:
        raise SystemExit(f"open_database rc={rc}")
    import ida_ida
    print(f"processor {ida_ida.inf_get_procname()}")
    if name in BINARY_BASE:
        import ida_segment
        ida_ida.inf_set_64bit(False)
        ida_ida.inf_set_32bit(True)
        seg = ida_segment.get_first_seg()
        while seg:
            ida_segment.set_segm_addressing(seg, 1)
            seg.perm = ida_segment.SEGPERM_READ | ida_segment.SEGPERM_WRITE | ida_segment.SEGPERM_EXEC
            seg.update()
            seg = ida_segment.get_next_seg(seg.start_ea)
        print(f"functions seeded: {seed_functions()}")
    ida.close_database(True)
    print(f"built {out} in {time.time() - started:.0f}s")
    return out


def seed_functions():
    import ida_auto
    import ida_bytes
    import ida_funcs
    import ida_segment
    starts = set()
    seg = ida_segment.get_first_seg()
    while seg:
        for ea in range(seg.start_ea, seg.end_ea - 3, 4):
            word = ida_bytes.get_dword(ea)
            if word >> 26 == 3:
                target = ((word & 0x3FFFFFF) << 2) | (ea & 0xF0000000)
                if ida_segment.getseg(target):
                    starts.add(target)
            elif word >> 16 == 0x27BD and word & 0x8000:
                starts.add(ea)
        seg = ida_segment.get_next_seg(seg.start_ea)
    for ea in sorted(starts):
        ida_funcs.add_func(ea)
    ida_auto.auto_wait()
    return len(starts)


def split_segments(name):
    import ida_segment
    for at in SPLITS.get(name, ()):
        seg = ida_segment.getseg(at)
        if seg and seg.start_ea != at:
            upper = ida_segment.segment_t()
            upper.start_ea, upper.end_ea, upper.bitness = at, seg.end_ea, 1
            upper.perm = seg.perm
            ida_segment.add_segm_ex(upper, f"seg{at:X}", "CODE", 0)


def symbols(name):
    pattern = re.compile(r"^\s*([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(0x[0-9A-Fa-f]+)\s*;")
    with open(SYMBOLS[name], encoding="utf-8") as fh:
        for line in fh:
            m = pattern.match(line)
            if m:
                yield m.group(1), int(m.group(2), 16)


def annotate(name):
    ida = idapro()
    rc = ida.open_database(base_db(name), False)
    if rc != 0:
        raise SystemExit(f"open_database rc={rc}")
    import ida_auto
    import ida_idp
    import ida_name
    import ida_segregs
    first, last = ida_idp.ph_get_reg_first_sreg(), ida_idp.ph_get_reg_last_sreg()
    gp = next(r for r in range(first, last + 1) if ida_idp.get_reg_name(r, 4) == GP_SREG)
    split_segments(name)
    import ida_segment
    for start, value in GP[name].items():
        ida_segregs.set_default_sreg_value(ida_segment.getseg(start), gp, value)
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import ida_ee
    ida_ee.add_vu0_state()
    named = failed = 0
    for symbol, ea in (symbols(name) if name in SYMBOLS else ()):
        if ida_name.set_name(ea, symbol, ida_name.SN_NOWARN | ida_name.SN_FORCE):
            named += 1
        else:
            failed += 1
    ida_auto.auto_wait()
    ida.close_database(True)
    print(f"gp {', '.join(f'{k:#x}:{v:#x}' for k, v in GP[name].items())}; names {named} set, {failed} refused")


def open_copy(name):
    work = os.path.join(DATA_HOME, "ida", "work", f"{BUILDS[name][1]}-{os.getpid()}")
    os.makedirs(work, exist_ok=True)
    copy = os.path.join(work, os.path.basename(base_db(name)))
    shutil.copyfile(base_db(name), copy)
    ida = idapro()
    rc = ida.open_database(copy, False)
    if rc != 0:
        raise SystemExit(f"open_database rc={rc}")
    return ida, work


def resolve(text):
    import ida_name
    import idaapi
    try:
        return int(text, 16)
    except ValueError:
        pass
    ea = ida_name.get_name_ea(idaapi.BADADDR, text)
    if ea == idaapi.BADADDR and text.startswith("func_"):
        return int(text[5:], 16)
    if ea == idaapi.BADADDR:
        raise SystemExit(f"no function named {text}")
    return ea


def decompile(ea):
    import ida_funcs
    import ida_hexrays
    import idc
    f = ida_funcs.get_func(ea)
    if not f and ida_funcs.add_func(ea):
        import ida_auto
        ida_auto.auto_wait()
        f = ida_funcs.get_func(ea)
    if not f:
        return f"// {ea:#x}: no function\n"
    failure = ida_hexrays.hexrays_failure_t()
    try:
        cfunc = ida_hexrays.decompile(f.start_ea, failure)
        body = str(cfunc) if cfunc else f"DECOMPILE FAILED at {failure.errea:#x}: {failure.desc()}"
    except Exception as e:
        body = f"DECOMPILE FAILED: {e!r}"
    return f"// func {f.start_ea:#x}..{f.end_ea:#x}  {idc.get_func_name(f.start_ea)}\n{body}\n"


def sweep(out):
    import collections
    import ida_funcs
    import ida_hexrays
    import idautils
    total = failed = opaque = 0
    mnemonics = collections.Counter()
    failures = collections.Counter()
    with open(out, "w", encoding="utf-8") as fh:
        for ea in idautils.Functions():
            total += 1
            failure = ida_hexrays.hexrays_failure_t()
            try:
                cfunc = ida_hexrays.decompile(ea, failure)
                reason = failure.desc()
            except Exception as e:
                cfunc = None
                reason = repr(e)
            if not cfunc:
                failed += 1
                failures[reason.split(":")[0]] += 1
                fh.write(f"{ea:#x} FAILED {reason}\n")
                continue
            text = str(cfunc)
            if "__asm" in text:
                opaque += 1
                block = False
                for line in text.splitlines():
                    stripped = line.strip()
                    if stripped.startswith("__asm {"):
                        mnemonics[stripped[7:].split()[0]] += 1
                    elif stripped == "__asm":
                        block = True
                    elif block and stripped == "}":
                        block = False
                    elif block and stripped not in ("{",):
                        mnemonics[stripped.split()[0]] += 1
                fh.write(f"{ea:#x} ASM {ida_funcs.get_func_name(ea)}\n")
    print(f"functions {total}: failed {failed}, with __asm {opaque}, clean {total - failed - opaque}")
    print("failures:", dict(failures.most_common(8)))
    print("opaque:", dict(mnemonics.most_common(20)))


def main(argv):
    ap = argparse.ArgumentParser(prog="ida_osd.py")
    ap.add_argument("command", choices=["build", "annotate", "decompile", "sweep"])
    ap.add_argument("--out", default="lab/ida-sweep.txt")
    ap.add_argument("functions", nargs="*")
    ap.add_argument("--build", default="hdd", choices=sorted(BUILDS))
    ap.add_argument("--raw", action="store_true")
    a = ap.parse_args(argv)
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    if a.command == "build":
        build(a.build)
        return 0
    if a.command == "annotate":
        annotate(a.build)
        return 0
    ida, work = open_copy(a.build)
    try:
        import ida_hexrays
        if not ida_hexrays.init_hexrays_plugin():
            raise SystemExit("no decompiler for this processor")
        if not a.raw:
            import ida_ee
            ida_ee.install()
        if a.command == "sweep":
            sweep(a.out)
        for text in a.functions:
            ea = resolve(text)
            body = decompile(ea)
            sys.stdout.write(body)
            if "__asm" in body or "DECOMPILE FAILED" in body:
                import ghidra_osd
                second = ghidra_osd.exported(a.build, ea)
                if second:
                    sys.stdout.write("// Ghidra (ghidra-emotionengine-reloaded): the IDA output above has inline asm\n")
                    sys.stdout.write(second + "\n")
    finally:
        ida.close_database(False)
        shutil.rmtree(work, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
