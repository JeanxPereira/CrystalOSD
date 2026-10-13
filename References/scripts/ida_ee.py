import ida_allins
import ida_hexrays
import ida_idp
import ida_ua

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
        if size <= 0 or plain.itype not in NARROW:
            return 0
        value, base = plain.Op1, plain.Op2
        if value.type != ida_ua.o_reg or base.type not in (ida_ua.o_displ, ida_ua.o_phrase):
            return 0
        if register_name(base.phrase) != "sp" or register_name(value.reg) not in SAVED:
            return 0
        insn.size = plain.size
        insn.itype = NARROW[plain.itype]
        insn.flags = plain.flags
        for n in range(2):
            insn.ops[n].assign(plain.ops[n])
        insn.Op1.dtype = ida_ua.dt_dword
        insn.Op2.dtype = ida_ua.dt_dword
        return insn.size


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


def in_delay_slot(ea):
    import ida_xref
    import idaapi
    branch = ida_ua.insn_t()
    if ida_ua.decode_insn(branch, ea - 4) <= 0:
        return False
    return ida_idp.is_call_insn(branch) or ida_xref.get_first_fcref_from(branch.ea) != idaapi.BADADDR


def between(start, end):
    insn = ida_ua.insn_t()
    ea = start
    while ea < end and ida_ua.decode_insn(insn, ea) > 0:
        yield insn
        ea += insn.size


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
            if not in_delay_slot(ea):
                return ea, False
            target_base = insn.Op2.phrase
            for mid in between(lq_ea + 4, ea):
                if mid.itype in STORES or writes_reg(mid, target_base):
                    return None
            return ea, True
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
            pair = paired_store(insn.ea, *operands, self.store_itype)
            if pair is None:
                return False
            store, early = pair
            self.pending[(cdg.mba.entry_ea, insn.ea)] = (store, early)
            if not early:
                self.pending[(cdg.mba.entry_ea, store)] = (insn.ea, False)
            return True
        if insn.itype == self.store_itype:
            return (cdg.mba.entry_ea, insn.ea) in self.pending
        return False

    def apply(self, cdg):
        insn = cdg.insn
        key = (cdg.mba.entry_ea, insn.ea)
        if insn.itype == self.load_itype:
            store_ea, early = self.pending.pop(key)
            if not early:
                cdg.emit(ida_hexrays.m_nop, 0, 0, 0, 0, 0)
                return ida_hexrays.MERR_OK
            load = ida_ua.insn_t()
            load.assign(insn)
            store = ida_ua.insn_t()
            ida_ua.decode_insn(store, store_ea)
            return self.copy(cdg, load, store)
        load_ea, _ = self.pending.pop(key)
        store = ida_ua.insn_t()
        store.assign(insn)
        load = ida_ua.insn_t()
        ida_ua.decode_insn(load, load_ea)
        return self.copy(cdg, load, store)

    def copy(self, cdg, load, store):
        original = ida_ua.insn_t()
        original.assign(cdg.insn)
        load.Op2.dtype = ida_ua.dt_dword
        cdg.insn.assign(load)
        first = cdg.load_operand(1)
        segment = ida_hexrays.mop_t(cdg.mb.tail.l) if cdg.mb.tail and cdg.mb.tail.opcode == ida_hexrays.m_ldx else None
        source = cdg.load_effective_address(1)
        cdg.insn.assign(store)
        target = cdg.load_effective_address(1)
        cdg.insn.assign(original)
        if segment is None:
            raise RuntimeError(f"no ldx segment at {load.ea:#x}")
        mba = cdg.mba
        for word in range(self.words):
            value = first
            if word:
                address = mba.alloc_kreg(4)
                emit(cdg, ida_hexrays.m_add, reg(source), number(4 * word), reg(address))
                value = mba.alloc_kreg(4)
                emit(cdg, ida_hexrays.m_ldx, segment, reg(address), reg(value))
                mba.free_kreg(address, 4)
            address = mba.alloc_kreg(4)
            emit(cdg, ida_hexrays.m_add, reg(target), number(4 * word), reg(address))
            emit(cdg, ida_hexrays.m_stx, reg(value), segment, reg(address))
            mba.free_kreg(address, 4)
            if word:
                mba.free_kreg(value, 4)
        return ida_hexrays.MERR_OK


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


HOOKS = []
FILTERS = []


def install():
    if HOOKS:
        return HOOKS
    hook = NarrowSpills()
    hook.hook()
    HOOKS.append(hook)
    for f in (WideCopy(ida_allins.MIPS_lq, ida_allins.MIPS_sq, 4), WideCopy(ida_allins.MIPS_ld, ida_allins.MIPS_sd, 2), SignExtend()):
        ida_hexrays.install_microcode_filter(f, True)
        FILTERS.append(f)
    return HOOKS
