import java.io.PrintWriter;
import java.nio.file.Files;
import java.nio.file.Path;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

public class SweepList extends GhidraScript {
    private boolean intrinsic(String c) {
        java.util.regex.Matcher m = java.util.regex.Pattern.compile("(?<![A-Za-z0-9_])(_[a-z][a-z0-9]*)\\(").matcher(c);
        while (m.find()) {
            boolean isFunction = false;
            for (var symbol : currentProgram.getSymbolTable().getSymbols(m.group(1))) {
                isFunction |= getFunctionAt(symbol.getAddress()) != null;
            }
            if (!isFunction) {
                return true;
            }
        }
        return false;
    }

    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        int total = 0, failed = 0, bad = 0, opaque = 0, clean = 0;
        try (PrintWriter writer = new PrintWriter(args[0], "UTF-8")) {
            for (String text : Files.readAllLines(Path.of(args[1]))) {
                text = text.trim();
                if (text.isEmpty()) {
                    continue;
                }
                total++;
                Address address = toAddr(Long.decode(text));
                Function function = getFunctionAt(address);
                if (function == null) {
                    function = createFunction(address, null);
                }
                if (function == null) {
                    failed++;
                    writer.println(text + " NOFUNC");
                    continue;
                }
                DecompileResults results = decompiler.decompileFunction(function, 120, monitor);
                if (!results.decompileCompleted()) {
                    failed++;
                    writer.println(text + " FAILED " + results.getErrorMessage().trim().replace('\n', ' '));
                    continue;
                }
                String c = results.getDecompiledFunction().getC();
                if (c.contains("halt_baddata") || c.contains("halt_unimplemented") || c.contains("Bad instruction")
                        || c.contains("Could not recover") || c.contains("Unable to")) {
                    bad++;
                    writer.println(text + " BAD " + function.getName());
                } else if (intrinsic(c)) {
                    opaque++;
                    writer.println(text + " OPAQUE " + function.getName());
                } else {
                    clean++;
                    writer.println(text + " CLEAN " + function.getName());
                }
            }
        }
        decompiler.dispose();
        println("SWEEP total " + total + " clean " + clean + " opaque " + opaque + " bad " + bad + " failed " + failed);
    }
}
