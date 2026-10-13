import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ee_vu0

DATA_HOME = os.environ.get("CRYSTALOSD_DATA", "D:/CodingProjects/CrystalOSD-Data").rstrip("/\\")
ASM_HOME = os.environ.get("CRYSTALOSD_ASM", "D:/CodingProjects/CrystalOSD-Decomp-Legacy/asm").rstrip("/\\")
ELF = os.path.join(DATA_HOME, "dumps", "hddosd-host", "hddosd.elf")
LINE = re.compile(r"^\s*/\*\s*[0-9A-Fa-f]+\s+([0-9A-Fa-f]{8})\s+([0-9A-Fa-f]{8})\s*\*/\s*(.*)$")


def segments(blob):
    phoff, = struct.unpack_from("<I", blob, 0x1C)
    phentsize, phnum = struct.unpack_from("<HH", blob, 0x2A)
    for n in range(phnum):
        kind, offset, vaddr, _, filesz = struct.unpack_from("<IIIII", blob, phoff + n * phentsize)
        if kind == 1:
            yield vaddr, offset, filesz


def word_at(blob, segs, ea):
    for vaddr, offset, size in segs:
        if vaddr <= ea < vaddr + size:
            return struct.unpack_from("<I", blob, offset + ea - vaddr)[0]
    return None


def oracle():
    pattern = re.compile(r"^\s*/\*\s*[0-9A-Fa-f]+\s+([0-9A-Fa-f]{8})\s+[0-9A-Fa-f]{8}\s*\*/\s*(.+?)\s*$")
    for root, _, files in os.walk(ASM_HOME):
        for name in files:
            if not name.endswith(".s"):
                continue
            with open(os.path.join(root, name), encoding="utf-8", errors="replace") as fh:
                for line in fh:
                    m = pattern.match(line)
                    if m:
                        yield int(m.group(1), 16), m.group(2), name


def normal(text):
    if text.startswith(".word") and "#" in text:
        text = text.split("#")[1]
    text = re.sub(r"\s+", " ", text.replace(", ", ",")).strip().lower()
    return re.sub(r"\s*#.*$", "", text)


def main():
    blob = open(ELF, "rb").read()
    segs = list(segments(blob))
    total = equal = 0
    unknown = 0
    differ = []
    for ea, text, name in oracle():
        word = word_at(blob, segs, ea)
        if word is None or word >> 26 != 0x12 or not (word >> 25) & 1:
            continue
        total += 1
        op = ee_vu0.decode(word)
        if op is None:
            unknown += 1
            differ.append((ea, word, text, "<none>"))
            continue
        if normal(op.text()) == normal(text):
            equal += 1
        else:
            differ.append((ea, word, text, op.text()))
    print(f"cop2 macro words {total}: equal {equal}, undecoded {unknown}, differ {len(differ) - unknown}")
    seen = set()
    for ea, word, text, mine in differ:
        key = (normal(text).split(" ")[0], mine.split(" ")[0])
        if key in seen:
            continue
        seen.add(key)
        print(f"  {ea:#x} {word:08x}  legacy: {text}   mine: {mine}")
    return 0 if total and equal == total else 1


if __name__ == "__main__":
    sys.exit(main())
