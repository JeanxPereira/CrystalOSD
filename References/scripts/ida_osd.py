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
}
GP = {"hdd": 0x377970}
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
    rc = ida.open_database(source(name), True, args=f'-p{PROCESSOR} -o"{out[:-4]}"')
    if rc != 0:
        raise SystemExit(f"open_database rc={rc}")
    import ida_ida
    print(f"processor {ida_ida.inf_get_procname()}")
    ida.close_database(True)
    print(f"built {out} in {time.time() - started:.0f}s")
    return out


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
    ida_segregs.set_default_sreg_value(None, gp, GP[name])
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import ida_ee
    ida_ee.add_vu0_state()
    named = failed = 0
    for symbol, ea in symbols(name):
        if ida_name.set_name(ea, symbol, ida_name.SN_NOWARN | ida_name.SN_FORCE):
            named += 1
        else:
            failed += 1
    ida_auto.auto_wait()
    ida.close_database(True)
    print(f"gp {GP[name]:#x}; names {named} set, {failed} refused")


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
            sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
            import ida_ee
            ida_ee.install()
        if a.command == "sweep":
            sweep(a.out)
        for text in a.functions:
            sys.stdout.write(decompile(resolve(text)))
    finally:
        ida.close_database(False)
        shutil.rmtree(work, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
