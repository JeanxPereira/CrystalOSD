LANES = "xyzw"

SPECIAL1 = {}
for base, name in ((0x00, "vadd"), (0x04, "vsub"), (0x08, "vmadd"), (0x0C, "vmsub"), (0x10, "vmax"),
                   (0x14, "vmini"), (0x18, "vmul")):
    for bc in range(4):
        SPECIAL1[base + bc] = (name, "bc")
SPECIAL1.update({
    0x1C: ("vmul", "q"), 0x1D: ("vmax", "i"), 0x1E: ("vmul", "i"), 0x1F: ("vmini", "i"),
    0x20: ("vadd", "q"), 0x21: ("vmadd", "q"), 0x22: ("vadd", "i"), 0x23: ("vmadd", "i"),
    0x24: ("vsub", "q"), 0x25: ("vmsub", "q"), 0x26: ("vsub", "i"), 0x27: ("vmsub", "i"),
    0x28: ("vadd", "vec"), 0x29: ("vmadd", "vec"), 0x2A: ("vmul", "vec"), 0x2B: ("vmax", "vec"),
    0x2C: ("vsub", "vec"), 0x2D: ("vmsub", "vec"), 0x2E: ("vopmsub", "vec"), 0x2F: ("vmini", "vec"),
    0x30: ("viadd", "int3"), 0x31: ("visub", "int3"), 0x32: ("viaddi", "intimm"),
    0x34: ("viand", "int3"), 0x35: ("vior", "int3"),
    0x38: ("vcallms", "callms"), 0x39: ("vcallmsr", "callmsr"),
})

SPECIAL2 = {}
for base, name in ((0x00, "vadda"), (0x04, "vsuba"), (0x08, "vmadda"), (0x0C, "vmsuba"), (0x18, "vmula")):
    for bc in range(4):
        SPECIAL2[base + bc] = (name, "accbc")
for n, shift in enumerate((0, 4, 12, 15)):
    SPECIAL2[0x10 + n] = (f"vitof{shift}", "move")
    SPECIAL2[0x14 + n] = (f"vftoi{shift}", "move")
SPECIAL2.update({
    0x1C: ("vmula", "accq"), 0x1D: ("vabs", "move"), 0x1E: ("vmula", "acci"), 0x1F: ("vclipw", "clip"),
    0x20: ("vadda", "accq"), 0x21: ("vmadda", "accq"), 0x22: ("vadda", "acci"), 0x23: ("vmadda", "acci"),
    0x24: ("vsuba", "accq"), 0x25: ("vmsuba", "accq"), 0x26: ("vsuba", "acci"), 0x27: ("vmsuba", "acci"),
    0x28: ("vadda", "accvec"), 0x29: ("vmadda", "accvec"), 0x2A: ("vmula", "accvec"),
    0x2C: ("vsuba", "accvec"), 0x2D: ("vmsuba", "accvec"), 0x2E: ("vopmula", "accvec"), 0x2F: ("vnop", "none"),
    0x30: ("vmove", "move"), 0x31: ("vmr32", "move"),
    0x34: ("vlqi", "lqi"), 0x35: ("vsqi", "sqi"), 0x36: ("vlqd", "lqd"), 0x37: ("vsqd", "sqd"),
    0x38: ("vdiv", "div"), 0x39: ("vsqrt", "sqrt"), 0x3A: ("vrsqrt", "div"), 0x3B: ("vwaitq", "none"),
    0x3C: ("vmtir", "mtir"), 0x3D: ("vmfir", "mfir"), 0x3E: ("vilwr", "iload"), 0x3F: ("viswr", "iload"),
    0x40: ("vrnext", "rnext"), 0x41: ("vrget", "rnext"), 0x42: ("vrinit", "rinit"), 0x43: ("vrxor", "rinit"),
})


class Op:
    def __init__(self, word, name, form, dest, ft, fs, fd, bc, fsf, ftf, imm):
        self.word, self.name, self.form = word, name, form
        self.dest, self.ft, self.fs, self.fd, self.bc = dest, ft, fs, fd, bc
        self.fsf, self.ftf, self.imm = fsf, ftf, imm

    @property
    def lanes(self):
        return [n for n in range(4) if self.dest & (8 >> n)]

    def mnemonic(self):
        name = self.name
        if self.form in ("bc", "accbc"):
            name += LANES[self.bc]
        elif self.form in ("q", "accq"):
            name += "q"
        elif self.form in ("i", "acci"):
            name += "i"
        if self.form in ("bc", "q", "i", "vec", "accbc", "accq", "acci", "accvec", "move", "lqi", "sqi",
                         "lqd", "sqd", "mfir", "rnext"):
            name += "." + "".join(LANES[n] for n in self.lanes)
        return name

    def text(self):
        vf = lambda n: f"$vf{n}"
        vi = lambda n: f"$vi{n}"
        f = self.form
        if f in ("bc", "q", "i", "vec"):
            tail = {"bc": vf(self.ft) + LANES[self.bc], "q": "$Q", "i": "$I", "vec": vf(self.ft)}[f]
            ops = [vf(self.fd), vf(self.fs), tail]
        elif f in ("accbc", "accq", "acci", "accvec"):
            tail = {"accbc": vf(self.ft) + LANES[self.bc], "accq": "$Q", "acci": "$I", "accvec": vf(self.ft)}[f]
            ops = ["$ACC", vf(self.fs), tail]
        elif f == "move":
            ops = [vf(self.ft), vf(self.fs)]
        elif f == "int3":
            ops = [vi(self.fd), vi(self.fs), vi(self.ft)]
        elif f == "intimm":
            ops = [vi(self.ft), vi(self.fs), str(self.imm)]
        elif f == "div":
            ops = ["$Q", vf(self.fs) + LANES[self.fsf], vf(self.ft) + LANES[self.ftf]]
        elif f == "sqrt":
            ops = ["$Q", vf(self.ft) + LANES[self.ftf]]
        elif f == "clip":
            ops = [vf(self.fs) + "xyz", vf(self.ft) + "w"]
        elif f == "mtir":
            ops = [vi(self.ft), vf(self.fs) + LANES[self.fsf]]
        elif f == "mfir":
            ops = [vf(self.ft), vi(self.fs)]
        elif f in ("lqi", "lqd"):
            ops = [vf(self.ft), f"({vi(self.fs)}{'++' if f == 'lqi' else ''})" if f == "lqi" else f"(--{vi(self.fs)})"]
        elif f in ("sqi", "sqd"):
            ops = [vf(self.fs), f"({vi(self.ft)}++)" if f == "sqi" else f"(--{vi(self.ft)})"]
        elif f == "iload":
            ops = [vi(self.ft), f"({vi(self.fs)})"]
        elif f == "rnext":
            ops = [vf(self.ft), "$R"]
        elif f == "rinit":
            ops = ["$R", vf(self.fs) + LANES[self.fsf]]
        elif f in ("callms", "callmsr"):
            ops = [f"{self.imm:#x}"] if f == "callms" else ["$vi27"]
        else:
            ops = []
        return (self.mnemonic() + " " + ", ".join(ops)).strip()


def decode(word):
    if word >> 26 != 0x12 or not (word >> 25) & 1:
        return None
    dest = (word >> 21) & 0xF
    ft = (word >> 16) & 0x1F
    fs = (word >> 11) & 0x1F
    fd = (word >> 6) & 0x1F
    funct = word & 0x3F
    fsf = (word >> 21) & 3
    ftf = (word >> 23) & 3
    if funct >= 0x3C:
        entry = SPECIAL2.get((fd << 2) | (word & 3))
        bc = word & 3
    else:
        entry = SPECIAL1.get(funct)
        bc = word & 3
    if entry is None:
        return None
    name, form = entry
    imm = 0
    if form == "intimm":
        imm = fd - 32 if fd & 0x10 else fd
    elif form == "callms":
        imm = ((word >> 6) & 0x7FFF) * 8
    return Op(word, name, form, dest, ft, fs, fd, bc, fsf, ftf, imm)
