import java.util.TreeSet;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.mem.MemoryBlock;

public class SeedFunctions extends GhidraScript {
    @Override
    protected void run() throws Exception {
        TreeSet<Long> starts = new TreeSet<>();
        for (MemoryBlock block : currentProgram.getMemory().getBlocks()) {
            if (!block.isInitialized()) {
                continue;
            }
            long start = block.getStart().getOffset();
            long end = block.getEnd().getOffset();
            for (long ea = start; ea + 3 <= end; ea += 4) {
                long word = getInt(toAddr(ea)) & 0xFFFFFFFFL;
                if (word >>> 26 == 3) {
                    long target = ((word & 0x3FFFFFFL) << 2) | (ea & 0xF0000000L);
                    if (target >= start && target <= end) {
                        starts.add(target);
                    }
                } else if (word >>> 16 == 0x27BD && (word & 0x8000) != 0) {
                    starts.add(ea);
                }
            }
        }
        int made = 0;
        for (long ea : starts) {
            Address address = toAddr(ea);
            if (getFunctionAt(address) != null) {
                continue;
            }
            disassemble(address);
            if (createFunction(address, null) != null) {
                made++;
            }
        }
        analyzeAll(currentProgram);
        println("SEED " + starts.size() + " starts, " + made + " functions");
    }
}
