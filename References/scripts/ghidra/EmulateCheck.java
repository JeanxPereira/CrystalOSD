import java.math.BigInteger;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.Random;

import ghidra.app.emulator.EmulatorHelper;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.symbol.Symbol;

public class EmulateCheck extends GhidraScript {
    private static final long STACK = 0x01F00000L;
    private static final long DATA = 0x01800000L;
    private static final long RETURN = 0x01FFFFF0L;
    private int passed = 0;
    private int failed = 0;

    private Address function(String name) {
        for (Symbol symbol : currentProgram.getSymbolTable().getSymbols(name)) {
            return symbol.getAddress();
        }
        throw new IllegalArgumentException("no symbol " + name);
    }

    private long call(String name, long... args) throws Exception {
        EmulatorHelper emu = new EmulatorHelper(currentProgram);
        try {
            emu.writeRegister("sp", STACK);
            emu.writeRegister("ra", RETURN);
            String[] regs = {"a0", "a1", "a2", "a3"};
            for (int i = 0; i < args.length; i++) {
                emu.writeRegister(regs[i], args[i]);
            }
            for (var entry : pending.entrySet()) {
                emu.writeMemory(toAddr(entry.getKey()), entry.getValue());
            }
            emu.writeRegister(emu.getPCRegister(), function(name).getOffset());
            int steps = 0;
            while (emu.getExecutionAddress().getOffset() != RETURN) {
                if (++steps > 200000 || !emu.step(monitor)) {
                    last = emu;
                    return Long.MIN_VALUE;
                }
            }
            last = emu;
            BigInteger v0 = emu.readRegister("v0");
            return v0.longValue();
        }
        finally {
            pending.clear();
        }
    }

    private final java.util.TreeMap<Long, byte[]> pending = new java.util.TreeMap<>();
    private EmulatorHelper last;

    private void check(String what, boolean ok, String detail) {
        if (ok) {
            passed++;
        } else {
            failed++;
            println("FAIL " + what + " " + detail);
        }
    }

    private static byte[] floats(float... values) {
        ByteBuffer b = ByteBuffer.allocate(values.length * 4).order(ByteOrder.LITTLE_ENDIAN);
        for (float v : values) {
            b.putFloat(v);
        }
        return b.array();
    }

    private float[] readFloats(long address, int count) throws Exception {
        byte[] raw = last.readMemory(toAddr(address), count * 4);
        ByteBuffer b = ByteBuffer.wrap(raw).order(ByteOrder.LITTLE_ENDIAN);
        float[] out = new float[count];
        for (int i = 0; i < count; i++) {
            out[i] = b.getFloat();
        }
        return out;
    }

    @Override
    protected void run() throws Exception {
        Random random = new Random(5900);
        for (int offset = 0; offset < 16; offset++) {
            for (int length : new int[] {0, 1, 7, 15, 16, 17, 31, 32, 33, 47, 64}) {
                byte[] text = new byte[length + 1];
                for (int i = 0; i < length; i++) {
                    text[i] = (byte) ('a' + random.nextInt(26));
                }
                long at = DATA + offset;
                pending.put(at, text);
                long got = call("strlen", at);
                check("strlen", got == length, "offset " + offset + " length " + length + " got " + got);

                byte[] source = new byte[length + 1];
                System.arraycopy(text, 0, source, 0, text.length);
                pending.put(at, source);
                pending.put(DATA + 0x1000, new byte[length + 1]);
                call("strcpy", DATA + 0x1000, at);
                byte[] copied = last.readMemory(toAddr(DATA + 0x1000), length + 1);
                check("strcpy", java.util.Arrays.equals(copied, source), "offset " + offset + " length " + length);

                byte[] other = source.clone();
                int diff = length == 0 ? -1 : random.nextInt(length);
                if (diff >= 0) {
                    other[diff] = (byte) (other[diff] + 1);
                }
                pending.put(at, source);
                pending.put(DATA + 0x2000, other);
                long cmp = call("strcmp", at, DATA + 0x2000);
                int expected = diff < 0 ? 0 : Integer.signum((source[diff] & 0xff) - (other[diff] & 0xff));
                check("strcmp", Long.signum((int) cmp) == expected, "offset " + offset + " length " + length + " got " + cmp);

                int fill = random.nextInt(256);
                pending.put(DATA + 0x3000 + offset, new byte[length + 16]);
                call("memset", DATA + 0x3000 + offset, fill, length);
                byte[] filled = last.readMemory(toAddr(DATA + 0x3000 + offset), length + 4);
                boolean ok = true;
                for (int i = 0; i < length; i++) {
                    ok &= (filled[i] & 0xff) == fill;
                }
                for (int i = length; i < length + 4; i++) {
                    ok &= filled[i] == 0;
                }
                check("memset", ok, "offset " + offset + " length " + length);

                if (length > 0) {
                    int pos = random.nextInt(length);
                    byte target = text[pos];
                    int first = -1;
                    for (int i = 0; i < length; i++) {
                        if (text[i] == target) {
                            first = i;
                            break;
                        }
                    }
                    pending.put(at, text);
                    long found = call("memchr", at, target & 0xff, length);
                    check("memchr", found == at + first, "offset " + offset + " length " + length + " got " + Long.toHexString(found));
                }
            }
        }
        for (int trial = 0; trial < 50; trial++) {
            float[] m = new float[16];
            float[] v = new float[4];
            for (int i = 0; i < 16; i++) {
                m[i] = (random.nextFloat() - 0.5f) * 8;
            }
            for (int i = 0; i < 4; i++) {
                v[i] = (random.nextFloat() - 0.5f) * 8;
            }
            pending.put(DATA + 0x4000, floats(m));
            pending.put(DATA + 0x4100, floats(v));
            pending.put(DATA + 0x4200, new byte[16]);
            call("sceVu0ApplyMatrix", DATA + 0x4200, DATA + 0x4000, DATA + 0x4100);
            float[] got = readFloats(DATA + 0x4200, 4);
            for (int c = 0; c < 4; c++) {
                float e = m[c] * v[0] + m[4 + c] * v[1] + m[8 + c] * v[2];
                e = e + m[12 + c] * v[3];
                check("sceVu0ApplyMatrix", Math.abs(got[c] - e) <= 1e-4f * Math.max(1f, Math.abs(e)),
                        "trial " + trial + " lane " + c + " got " + got[c] + " expected " + e);
            }
            pending.put(DATA + 0x4100, floats(v));
            pending.put(DATA + 0x4300, new byte[16]);
            call("sceVu0Normalize", DATA + 0x4300, DATA + 0x4100);
            float[] n = readFloats(DATA + 0x4300, 4);
            float length = (float) Math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            for (int c = 0; c < 3; c++) {
                float e = v[c] / length;
                check("sceVu0Normalize", Math.abs(n[c] - e) <= 1e-5f, "trial " + trial + " lane " + c + " got " + n[c] + " expected " + e);
            }
            check("sceVu0Normalize", n[3] == 0f, "trial " + trial + " w " + n[3]);
        }
        println("EMULATE passed " + passed + " failed " + failed);
    }
}
