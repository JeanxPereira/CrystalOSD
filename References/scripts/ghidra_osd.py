import argparse
import os
import subprocess
import sys

GHIDRA = os.environ.get("CRYSTALOSD_GHIDRA", r"D:\ProgramLibrary\ghidra_12.1.2_PUBLIC")
DATA_HOME = os.environ.get("CRYSTALOSD_DATA", "D:/CodingProjects/CrystalOSD-Data").replace("\\", "/").rstrip("/")
ASM_HOME = os.environ.get("CRYSTALOSD_ASM", "D:/CodingProjects/CrystalOSD-Decomp-Legacy/asm").replace("\\", "/").rstrip("/")
SCRIPTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "ghidra")
LANGUAGE = "r5900:LE:32:default"
BUILDS = {
    "hdd": {"source": "dumps/hddosd-host/hddosd.elf", "stem": "hddosd-110U", "gp": "0x200000:0x377970",
            "symbols": os.path.join(os.path.dirname(ASM_HOME), "symbol_addrs.txt")},
    "rom": {"source": "dumps/rom-0230A-clock-ee-00100000.bin", "stem": "rom-0230A", "base": 0x100000,
            "gp": "0x100000:0x160570+0x200000:0x2CFEF0"},
}


def project():
    return os.path.join(DATA_HOME, "ghidra")


def export_dir(build):
    return os.path.join(DATA_HOME, "ghidra", "export", BUILDS[build]["stem"])


def headless(build, *args):
    launcher = os.path.join(GHIDRA, "support", "analyzeHeadless.bat")
    command = [launcher, project(), BUILDS[build]["stem"], *args, "-scriptPath", SCRIPTS]
    result = subprocess.run(command, capture_output=True, text=True, errors="replace")
    for line in (result.stdout + result.stderr).splitlines():
        if "SCRIPT" in line and ">" in line or "REPORT: Import" in line or "ERROR" in line:
            print(line.strip())
    if result.returncode:
        raise SystemExit(f"analyzeHeadless exit {result.returncode}")


def build(name):
    config = BUILDS[name]
    if os.path.exists(os.path.join(project(), config["stem"] + ".gpr")):
        print(f"project exists: {config['stem']}")
        return
    os.makedirs(project(), exist_ok=True)
    args = ["-import", os.path.join(DATA_HOME, config["source"]), "-processor", LANGUAGE]
    if "base" in config:
        args += ["-loader", "BinaryLoader", "-loader-baseAddr", hex(config["base"])]
    setup = ["-preScript", "SetupOsd.java", config["gp"]] + ([config["symbols"]] if "symbols" in config else [])
    post = ["-postScript", "SeedFunctions.java"] if "base" in config else []
    headless(name, *args, *setup, *post)


def export(name):
    headless(name, "-process", os.path.basename(BUILDS[name]["source"]), "-noanalysis", "-readOnly",
             "-postScript", "ExportAll.java", export_dir(name))


def exported(name, ea):
    path = os.path.join(export_dir(name), f"{ea:08X}.c")
    if not os.path.exists(path):
        return None
    with open(path, encoding="utf-8") as fh:
        return fh.read()


def main(argv):
    ap = argparse.ArgumentParser(prog="ghidra_osd.py")
    ap.add_argument("command", choices=["build", "export", "show"])
    ap.add_argument("functions", nargs="*")
    ap.add_argument("--build", default="hdd", choices=sorted(BUILDS))
    a = ap.parse_args(argv)
    if a.command == "build":
        build(a.build)
    elif a.command == "export":
        export(a.build)
    else:
        for text in a.functions:
            sys.stdout.write(exported(a.build, int(text, 16)) or f"// {text}: not exported\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
