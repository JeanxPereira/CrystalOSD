import struct

import ida_allins
import ida_hexrays
import ida_idp
import ida_typeinf
import ida_ua
import idaapi

import ee_vu0

VU0_EA = 0xF0000000
VU0_TYPES = (
    "struct vu0_vec { float x; float y; float z; float w; };"
    "struct vu0_state { vu0_vec vf[32]; vu0_vec acc; float q; float i; float r; float p; int vi[16]; };"
)
ACC = 0x200
Q = 0x210
I = 0x214


def add_vu0_state():
    import ida_name
    import ida_segment
    import idc
    if ida_segment.getseg(VU0_EA) is None:
        seg = ida_segment.segment_t()
        seg.start_ea = VU0_EA
        seg.end_ea = VU0_EA + 0x400
        seg.bitness = 1
        ida_segment.add_segm_ex(seg, "VU0", "BSS", ida_segment.ADDSEG_NOSREG)
    ida_typeinf.idc_parse_types(VU0_TYPES, 0)
    ida_name.set_name(VU0_EA, "vu0", ida_name.SN_FORCE)
    idc.SetType(VU0_EA, "vu0_state;")


def float_type():
    return ida_typeinf.tinfo_t(ida_typeinf.BTF_FLOAT)


def lane(vf, n):
    m = ida_hexrays.mop_t()
    if vf == 0:
        m.make_fpnum(struct.pack("<f", 1.0 if n == 3 else 0.0))
        m.size = 4
        return m
    m.make_gvar(VU0_EA + vf * 16 + n * 4)
    m.size = 4
    return m


def state(offset):
    m = ida_hexrays.mop_t()
    m.make_gvar(VU0_EA + offset)
    m.size = 4
    return m


def int_type():
    return ida_typeinf.tinfo_t(ida_typeinf.BT_INT32)


def helper(ea, name, args, types=None, returns=None):
    info = ida_hexrays.mcallinfo_t()
    info.cc = ida_typeinf.CM_CC_FASTCALL
    info.callee = idaapi.BADADDR
    info.solid_args = len(args)
    info.role = ida_hexrays.ROLE_UNK
    info.flags = ida_hexrays.FCI_SPLOK | ida_hexrays.FCI_FINAL | ida_hexrays.FCI_PROP | ida_hexrays.FCI_PURE
    info.return_type = returns or float_type()
    for n, m in enumerate(args):
        arg = ida_hexrays.mcallarg_t()
        arg.copy_mop(m)
        arg.type = types[n] if types else float_type()
        arg.size = 4
        info.args.push_back(arg)
    call = ida_hexrays.minsn_t(ea)
    call.opcode = ida_hexrays.m_call
    call.l.make_helper(name)
    call.d.t = ida_hexrays.mop_f
    call.d.f = info
    call.d.size = 4
    result = ida_hexrays.mop_t()
    result.create_from_insn(call)
    result.size = 4
    return result


def move(cdg, source, target):
    ins = ida_hexrays.minsn_t(cdg.insn.ea)
    ins.opcode = ida_hexrays.m_mov
    ins.l = source
    ins.r = ida_hexrays.mop_t()
    ins.d = target
    cdg.mb.insert_into_block(ins, cdg.mb.tail)

NARROW = {ida_allins.MIPS_sd: ida_allins.MIPS_sw, ida_allins.MIPS_ld: ida_allins.MIPS_lw}
SAVED = {f"s{n}" for n in range(8)} | {"ra", "fp", "gp"}


def register_name(reg):
    return ida_idp.get_reg_name(reg, 4).lstrip("$")


class NarrowSpills(ida_idp.IDP_Hooks):
    def __init__(self):
        super().__init__()
        self.busy = False

    def ev_ana_insn(self, insn):
        if self.busy:
            return 0
        self.busy = True
        try:
            plain = ida_ua.insn_t()
            size = ida_ua.decode_insn(plain, insn.ea)
        finally:
            self.busy = False
        if size <= 0:
            return 0
        if plain.itype in LOW_HALF and low_half_exact(plain):
            return self.become(insn, plain, LOW_HALF[plain.itype])
        if plain.itype not in NARROW:
            return 0
        value, base = plain.Op1, plain.Op2
        if value.type != ida_ua.o_reg or base.type not in (ida_ua.o_displ, ida_ua.o_phrase):
            return 0
        if register_name(base.phrase) != "sp" or register_name(value.reg) not in SAVED:
            return 0
        size = self.become(insn, plain, NARROW[plain.itype])
        insn.Op1.dtype = ida_ua.dt_dword
        insn.Op2.dtype = ida_ua.dt_dword
        return size

    def become(self, insn, plain, itype):
        insn.size = plain.size
        insn.itype = itype
        insn.flags = plain.flags
        for n in range(3):
            insn.ops[n].assign(plain.ops[n])
            if insn.ops[n].type == ida_ua.o_reg:
                insn.ops[n].dtype = ida_ua.dt_dword
        return insn.size


LOW_HALF = {ida_allins.MIPS_daddu: ida_allins.MIPS_addu, ida_allins.MIPS_dsubu: ida_allins.MIPS_subu,
            ida_allins.MIPS_daddiu: ida_allins.MIPS_addiu, ida_allins.MIPS_dsll: ida_allins.MIPS_sll}


def low_half_exact(insn):
    if insn.itype != ida_allins.MIPS_dsll:
        return True
    shift = insn.Op3 if insn.Op3.type == ida_ua.o_imm else insn.Op2
    return shift.type == ida_ua.o_imm and shift.value < 32


def touches(insn, reg):
    for op in insn.ops:
        if op.type == ida_ua.o_void:
            break
        if op.type == ida_ua.o_reg and op.reg == reg:
            return True
        if op.type in (ida_ua.o_displ, ida_ua.o_phrase) and op.phrase == reg:
            return True
    return False


def block_of(ea):
    import ida_funcs
    import ida_gdl
    f = ida_funcs.get_func(ea)
    if not f:
        return None
    for b in ida_gdl.FlowChart(f):
        if b.start_ea <= ea < b.end_ea:
            return b.start_ea, b.end_ea
    return None


def writes_reg(insn, reg):
    return insn.Op1.type == ida_ua.o_reg and insn.Op1.reg == reg and insn.itype not in STORES


STORES = {ida_allins.MIPS_sb, ida_allins.MIPS_sh, ida_allins.MIPS_sw, ida_allins.MIPS_sd, ida_allins.MIPS_sq,
          ida_allins.MIPS_swc1, ida_allins.MIPS_sqc2}


def paired_store(lq_ea, reg, base, store_itype, window=8):
    block = block_of(lq_ea)
    if not block:
        return None
    insn = ida_ua.insn_t()
    ea = lq_ea + 4
    for _ in range(window):
        if ea >= block[1] or ida_ua.decode_insn(insn, ea) <= 0:
            return None
        if insn.itype == store_itype and insn.Op1.type == ida_ua.o_reg and insn.Op1.reg == reg:
            return ea
        if touches(insn, reg) or writes_reg(insn, base):
            return None
        ea += insn.size
    return None


def load_operands(insn, load_itype):
    if insn.itype != load_itype or insn.Op1.type != ida_ua.o_reg:
        return None
    if insn.Op2.type not in (ida_ua.o_displ, ida_ua.o_phrase):
        return None
    return insn.Op1.reg, insn.Op2.phrase


class WideCopy(ida_hexrays.microcode_filter_t):
    def __init__(self, load_itype, store_itype, words):
        super().__init__()
        self.load_itype = load_itype
        self.store_itype = store_itype
        self.words = words
        self.pending = {}

    def match(self, cdg):
        insn = cdg.insn
        operands = load_operands(insn, self.load_itype)
        if operands:
            store = paired_store(insn.ea, *operands, self.store_itype)
            if store is None:
                return False
            self.pending[(cdg.mba.entry_ea, store)] = insn.ea
            return True
        if insn.itype == self.store_itype:
            return (cdg.mba.entry_ea, insn.ea) in self.pending
        return False

    def apply(self, cdg):
        insn = cdg.insn
        if insn.itype == self.load_itype:
            cdg.emit(ida_hexrays.m_nop, 0, 0, 0, 0, 0)
            return ida_hexrays.MERR_OK
        load_ea = self.pending.pop((cdg.mba.entry_ea, insn.ea))
        store = ida_ua.insn_t()
        store.assign(insn)
        load = ida_ua.insn_t()
        ida_ua.decode_insn(load, load_ea)
        return self.copy(cdg, load, store)

    def copy(self, cdg, load, store):
        original = ida_ua.insn_t()
        original.assign(cdg.insn)
        segment = code_segment()
        cdg.insn.assign(load)
        source = cdg.load_effective_address(1)
        cdg.insn.assign(store)
        target = cdg.load_effective_address(1)
        cdg.insn.assign(original)
        mba = cdg.mba
        for word in range(self.words):
            value = mba.alloc_kreg(4)
            address = mba.alloc_kreg(4)
            emit(cdg, ida_hexrays.m_add, reg(source), number(4 * word), reg(address))
            emit(cdg, ida_hexrays.m_ldx, segment, reg(address), reg(value))
            emit(cdg, ida_hexrays.m_add, reg(target), number(4 * word), reg(address))
            emit(cdg, ida_hexrays.m_stx, reg(value), segment, reg(address))
            mba.free_kreg(address, 4)
            mba.free_kreg(value, 4)
        return ida_hexrays.MERR_OK


def code_segment():
    m = ida_hexrays.mop_t()
    m.make_reg(ida_hexrays.reg2mreg(ida_idp.str2reg("cs")), 2)
    return m


def reg(r):
    m = ida_hexrays.mop_t()
    m.make_reg(r, 4)
    return m


def number(n):
    m = ida_hexrays.mop_t()
    m.make_number(n, 4)
    return m


def emit(cdg, opcode, l, r, d):
    ins = ida_hexrays.minsn_t(cdg.insn.ea)
    ins.opcode = opcode
    ins.l = l
    ins.r = r
    ins.d = d
    cdg.mb.insert_into_block(ins, cdg.mb.tail)


def shift_pair(insn):
    if insn.itype != ida_allins.MIPS_dsll32 or insn.Op1.type != ida_ua.o_reg:
        return None
    imm = insn.Op3 if insn.Op3.type == ida_ua.o_imm else insn.Op2
    if imm.type != ida_ua.o_imm or imm.value != 0 or insn.Op2.type != ida_ua.o_reg:
        return None
    following = ida_ua.insn_t()
    if ida_ua.decode_insn(following, insn.ea + insn.size) <= 0 or following.itype != ida_allins.MIPS_dsra32:
        return None
    if following.Op1.type != ida_ua.o_reg or following.Op1.reg != insn.Op1.reg:
        return None
    last = following.Op3 if following.Op3.type != ida_ua.o_void else following.Op2
    if last.type != ida_ua.o_imm or last.value != 0:
        return None
    if following.Op3.type != ida_ua.o_void and (following.Op2.type != ida_ua.o_reg or following.Op2.reg != insn.Op1.reg):
        return None
    return insn.Op1.reg, insn.Op2.reg


class SignExtend(ida_hexrays.microcode_filter_t):
    def match(self, cdg):
        insn = cdg.insn
        if shift_pair(insn):
            return True
        if insn.itype == ida_allins.MIPS_dsra32:
            before = ida_ua.insn_t()
            return ida_ua.decode_insn(before, insn.ea - 4) > 0 and shift_pair(before) is not None
        return False

    def apply(self, cdg):
        pair = shift_pair(cdg.insn)
        if pair:
            target, source = pair
            emit(cdg, ida_hexrays.m_mov, reg(ida_hexrays.reg2mreg(source)), ida_hexrays.mop_t(), reg(ida_hexrays.reg2mreg(target)))
        else:
            cdg.emit(ida_hexrays.m_nop, 0, 0, 0, 0, 0)
        return ida_hexrays.MERR_OK


ARITHMETIC = {"vadd": "add", "vsub": "sub", "vmul": "mul", "vmax": "vu0Max", "vmini": "vu0Min"}
FUSED = {"vmadd": "add", "vmsub": "sub"}
ACC_ARITHMETIC = {"vadda": "add", "vsuba": "sub", "vmula": "mul"}
ACC_FUSED = {"vmadda": "add", "vmsuba": "sub"}
CONVERT = {f"vftoi{n}": f"ftoi{n}" for n in (0, 4, 12, 15)} | {f"vitof{n}": f"itof{n}" for n in (0, 4, 12, 15)}
QUIET = {"vnop", "vwaitq"}
CROSS = ((1, 2), (2, 0), (0, 1))


def kreg(cdg):
    k = cdg.mba.alloc_kreg(4)
    m = ida_hexrays.mop_t()
    m.make_reg(k, 4)
    return k, m


def second(op, n):
    if op.form in ("bc", "accbc"):
        return lane(op.ft, op.bc)
    if op.form in ("q", "accq"):
        return state(Q)
    if op.form in ("i", "acci"):
        return state(I)
    return lane(op.ft, n)


def supported(op):
    return (op.name in ARITHMETIC or op.name in FUSED or op.name in ACC_ARITHMETIC or op.name in ACC_FUSED
            or op.name in CONVERT or op.name in QUIET
            or op.name in ("vmove", "vmr32", "vabs", "vdiv", "vsqrt", "vopmula", "vopmsub"))


class Vu0Macro(ida_hexrays.microcode_filter_t):
    def __init__(self):
        super().__init__()
        self.planned = {}

    def match(self, cdg):
        import ida_bytes
        import traceback
        op = ee_vu0.decode(ida_bytes.get_dword(cdg.insn.ea))
        if op is None or not supported(op):
            return False
        try:
            self.planned[cdg.insn.ea] = plan(op, cdg.insn.ea)
        except Exception:
            traceback.print_exc()
            return False
        return True

    def apply(self, cdg):
        results = self.planned.pop(cdg.insn.ea)
        if results is None:
            cdg.emit(ida_hexrays.m_nop, 0, 0, 0, 0, 0)
            return ida_hexrays.MERR_OK
        held = []
        for target, value in results:
            k, temporary = kreg(cdg)
            move(cdg, value, temporary)
            held.append((k, temporary, target))
        for k, temporary, target in held:
            if not (target.t == ida_hexrays.mop_v and VU0_EA <= target.g < VU0_EA + 16):
                move(cdg, temporary, target)
            cdg.mba.free_kreg(k, 4)
        return ida_hexrays.MERR_OK


def plan(op, ea):
    name = op.name
    results = []
    if name in QUIET:
        return None
    if name == "vdiv":
        results.append((state(Q), helper(ea, "vu0Quotient", [lane(op.fs, op.fsf), lane(op.ft, op.ftf)])))
    elif name == "vsqrt":
        results.append((state(Q), helper(ea, "vu0Root", [lane(op.ft, op.ftf)])))
    elif name in ("vopmula", "vopmsub"):
        for n, (a, b) in enumerate(CROSS):
            product = helper(ea, "mul", [lane(op.fs, a), lane(op.ft, b)])
            if name == "vopmula":
                results.append((state(ACC + 4 * n), product))
            else:
                results.append((lane(op.fd, n), helper(ea, "sub", [state(ACC + 4 * n), product])))
    else:
        for n in op.lanes:
            if name in ARITHMETIC:
                value = helper(ea, ARITHMETIC[name], [lane(op.fs, n), second(op, n)])
                target = lane(op.fd, n)
            elif name in FUSED:
                product = helper(ea, "mul", [lane(op.fs, n), second(op, n)])
                value = helper(ea, FUSED[name], [state(ACC + 4 * n), product])
                target = lane(op.fd, n)
            elif name in ACC_ARITHMETIC:
                value = helper(ea, ACC_ARITHMETIC[name], [lane(op.fs, n), second(op, n)])
                target = state(ACC + 4 * n)
            elif name in ACC_FUSED:
                product = helper(ea, "mul", [lane(op.fs, n), second(op, n)])
                value = helper(ea, ACC_FUSED[name], [state(ACC + 4 * n), product])
                target = state(ACC + 4 * n)
            elif name in CONVERT:
                value = helper(ea, CONVERT[name], [lane(op.fs, n)])
                target = lane(op.ft, n)
            elif name == "vabs":
                value = helper(ea, "abs", [lane(op.fs, n)])
                target = lane(op.ft, n)
            elif name == "vmr32":
                value = lane(op.fs, (n + 1) % 4)
                target = lane(op.ft, n)
            else:
                value = lane(op.fs, n)
                target = lane(op.ft, n)
            results.append((target, value))
    return results

class Vu0Memory(ida_hexrays.microcode_filter_t):
    def match(self, cdg):
        return cdg.insn.itype in (ida_allins.MIPS_lqc2, ida_allins.MIPS_sqc2) and cdg.insn.Op2.type in (ida_ua.o_displ, ida_ua.o_phrase)

    def apply(self, cdg):
        import ida_bytes
        vf = (ida_bytes.get_dword(cdg.insn.ea) >> 16) & 0x1F
        loading = cdg.insn.itype == ida_allins.MIPS_lqc2
        segment = code_segment()
        address = cdg.load_effective_address(1)
        mba = cdg.mba
        for n in range(4):
            slot = mba.alloc_kreg(4)
            emit(cdg, ida_hexrays.m_add, reg(address), number(4 * n), reg(slot))
            if loading:
                if vf:
                    value = mba.alloc_kreg(4)
                    emit(cdg, ida_hexrays.m_ldx, segment, reg(slot), reg(value))
                    move(cdg, reg(value), lane(vf, n))
                    mba.free_kreg(value, 4)
            else:
                value = mba.alloc_kreg(4)
                move(cdg, lane(vf, n), reg(value))
                emit(cdg, ida_hexrays.m_stx, reg(value), segment, reg(slot))
                mba.free_kreg(value, 4)
            mba.free_kreg(slot, 4)
        return ida_hexrays.MERR_OK

def delayed_branch(insn):
    import idc
    name = idc.print_insn_mnem(insn.ea)
    if not name:
        return False
    if name in ("j", "jal", "jr", "jalr"):
        return True
    likely = name.endswith("l") and name not in ("bal",)
    return name.startswith("b") and not likely and name not in ("break",)


class DelaySlot(ida_hexrays.microcode_filter_t):
    def __init__(self, handlers):
        super().__init__()
        self.handlers = handlers

    def slot(self, cdg):
        insn = ida_ua.insn_t()
        if ida_ua.decode_insn(insn, cdg.insn.ea + cdg.insn.size) <= 0:
            return None
        return insn

    def handler(self, cdg, slot):
        branch = ida_ua.insn_t()
        branch.assign(cdg.insn)
        cdg.insn.assign(slot)
        try:
            return next((h for h in self.handlers if h.match(cdg)), None)
        finally:
            cdg.insn.assign(branch)

    def match(self, cdg):
        if not delayed_branch(cdg.insn):
            return False
        slot = self.slot(cdg)
        return slot is not None and self.handler(cdg, slot) is not None

    def apply(self, cdg):
        slot = self.slot(cdg)
        handler = self.handler(cdg, slot)
        branch = ida_ua.insn_t()
        branch.assign(cdg.insn)
        cdg.insn.assign(slot)
        try:
            handler.match(cdg)
            result = handler.apply(cdg)
        finally:
            cdg.insn.assign(branch)
        if result != ida_hexrays.MERR_OK:
            return result
        mine = set()
        ins = cdg.mb.head
        while ins:
            mine.add(id_of(ins))
            ins = ins.next
        result = cdg.gen_micro()
        ins = cdg.mb.head
        while ins:
            following = ins.next
            if ins.ea == slot.ea and id_of(ins) not in mine:
                cdg.mb.make_nop(ins)
            ins = following
        return result


def id_of(ins):
    return int(ins.this) if hasattr(ins, "this") else id(ins)

GPR_NAMES = ("zero", "at", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7",
             "s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7", "t8", "t9", "k0", "k1", "gp", "sp", "fp", "ra")


def gpr(n):
    m = ida_hexrays.mop_t()
    m.make_reg(ida_hexrays.reg2mreg(ida_idp.str2reg(GPR_NAMES[n])), 4)
    return m


class Vu0Transfer(ida_hexrays.microcode_filter_t):
    def match(self, cdg):
        return cdg.insn.itype in (ida_allins.MIPS_qmtc2, ida_allins.MIPS_qmfc2)

    def apply(self, cdg):
        import ida_bytes
        word = ida_bytes.get_dword(cdg.insn.ea)
        rt, vf = (word >> 16) & 0x1F, (word >> 11) & 0x1F
        if cdg.insn.itype == ida_allins.MIPS_qmfc2:
            if rt:
                move(cdg, lane(vf, 0), gpr(rt))
            else:
                cdg.emit(ida_hexrays.m_nop, 0, 0, 0, 0, 0)
            return ida_hexrays.MERR_OK
        if not vf:
            cdg.emit(ida_hexrays.m_nop, 0, 0, 0, 0, 0)
            return ida_hexrays.MERR_OK
        source = gpr(rt)
        move(cdg, source, lane(vf, 0))
        for n in (1, 2, 3):
            index = ida_hexrays.mop_t()
            index.make_number(n, 4)
            move(cdg, helper(cdg.insn.ea, "qmtc2High", [gpr(rt), index], [int_type(), int_type()]), lane(vf, n))
        return ida_hexrays.MERR_OK

FPU = {ida_allins.MIPS_fadd: "add", ida_allins.MIPS_fsub: "sub", ida_allins.MIPS_fmul: "mul", ida_allins.MIPS_fdiv: "div"}


def freg(n):
    m = ida_hexrays.mop_t()
    m.make_reg(ida_hexrays.reg2mreg(ida_idp.str2reg(f"$f{n}")), 4)
    return m


def fpu_fields(ea):
    import ida_bytes
    word = ida_bytes.get_dword(ea)
    if word >> 26 != 0x11 or (word >> 21) & 0x1F != 0x10:
        return None
    return (word >> 6) & 0x1F, (word >> 11) & 0x1F, (word >> 16) & 0x1F


class FpuArithmetic(ida_hexrays.microcode_filter_t):
    def match(self, cdg):
        return cdg.insn.itype in FPU and fpu_fields(cdg.insn.ea) is not None

    def apply(self, cdg):
        insn = cdg.insn
        fd, fs, ft = fpu_fields(insn.ea)
        value = helper(insn.ea, FPU[insn.itype], [freg(fs), freg(ft)])
        k, temporary = kreg(cdg)
        move(cdg, value, temporary)
        move(cdg, temporary, freg(fd))
        cdg.mba.free_kreg(k, 4)
        return ida_hexrays.MERR_OK

class ZeroStore(ida_hexrays.microcode_filter_t):
    def match(self, cdg):
        import ida_bytes
        insn = cdg.insn
        if insn.itype not in (ida_allins.MIPS_sd, ida_allins.MIPS_usd):
            return False
        if insn.Op2.type not in (ida_ua.o_displ, ida_ua.o_phrase):
            return False
        return insn.itype == ida_allins.MIPS_usd and insn.Op1.type == ida_ua.o_reg and register_name(insn.Op1.reg) == "zero"             or insn.itype == ida_allins.MIPS_sd and (ida_bytes.get_dword(insn.ea) >> 16) & 0x1F == 0

    def apply(self, cdg):
        segment = code_segment()
        base = cdg.load_effective_address(1)
        for word in range(2):
            address = cdg.mba.alloc_kreg(4)
            emit(cdg, ida_hexrays.m_add, reg(base), number(4 * word), reg(address))
            emit(cdg, ida_hexrays.m_stx, number(0), segment, reg(address))
            cdg.mba.free_kreg(address, 4)
        return ida_hexrays.MERR_OK

HOOKS = []
FILTERS = []


def install():
    if HOOKS:
        return HOOKS
    hook = NarrowSpills()
    hook.hook()
    HOOKS.append(hook)
    macro, memory, fpu, transfer = Vu0Macro(), Vu0Memory(), FpuArithmetic(), Vu0Transfer()
    quad, double = WideCopy(ida_allins.MIPS_lq, ida_allins.MIPS_sq, 4), WideCopy(ida_allins.MIPS_ld, ida_allins.MIPS_sd, 2)
    unaligned, zero = WideCopy(ida_allins.MIPS_uld, ida_allins.MIPS_usd, 2), ZeroStore()
    for f in (zero, quad, double, unaligned, SignExtend(), macro, memory, fpu, transfer,
              DelaySlot([memory, macro, fpu, zero, quad, double, unaligned])):
        ida_hexrays.install_microcode_filter(f, True)
        FILTERS.append(f)
    return HOOKS
