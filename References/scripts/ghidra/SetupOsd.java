import java.math.BigInteger;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.TreeMap;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.lang.Register;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.SourceType;

public class SetupOsd extends GhidraScript {
    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        TreeMap<Long, Long> gp = new TreeMap<>();
        for (String pair : args[0].split("[+]")) {
            String[] parts = pair.split(":");
            gp.put(Long.decode(parts[0]), Long.decode(parts[1]));
        }
        Register register = currentProgram.getRegister("gp");
        for (MemoryBlock block : currentProgram.getMemory().getBlocks()) {
            long start = block.getStart().getOffset();
            long end = block.getEnd().getOffset();
            for (var entry : gp.entrySet()) {
                Long next = gp.higherKey(entry.getKey());
                long from = Math.max(start, entry.getKey());
                long to = Math.min(end, next == null ? end : next - 1);
                if (from <= to) {
                    currentProgram.getProgramContext().setValue(register, toAddr(from), toAddr(to),
                            BigInteger.valueOf(entry.getValue()));
                }
            }
        }
        int named = 0;
        if (args.length > 1) {
            Pattern line = Pattern.compile("^\\s*([A-Za-z_]\\w*)\\s*=\\s*(0x[0-9A-Fa-f]+)\\s*;");
            for (String text : Files.readAllLines(Path.of(args[1]))) {
                Matcher m = line.matcher(text);
                if (!m.find()) {
                    continue;
                }
                Address address = toAddr(Long.decode(m.group(2)));
                if (currentProgram.getMemory().contains(address)) {
                    createLabel(address, m.group(1), true, SourceType.USER_DEFINED);
                    named++;
                }
            }
        }
        println("gp " + gp + ", names " + named);
    }
}
