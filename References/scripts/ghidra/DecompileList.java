import java.io.PrintWriter;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

public class DecompileList extends GhidraScript {
    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        String out = args[0];
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        try (PrintWriter writer = new PrintWriter(out, "UTF-8")) {
            for (int i = 1; i < args.length; i++) {
                Address address = toAddr(Long.decode(args[i]));
                Function function = getFunctionAt(address);
                if (function == null) {
                    function = createFunction(address, null);
                }
                if (function == null) {
                    writer.println("// " + args[i] + ": no function");
                    continue;
                }
                DecompileResults results = decompiler.decompileFunction(function, 120, monitor);
                writer.println("// func " + function.getEntryPoint() + " " + function.getName());
                writer.println(results.decompileCompleted() ? results.getDecompiledFunction().getC()
                        : "DECOMPILE FAILED: " + results.getErrorMessage());
            }
        }
        decompiler.dispose();
    }
}
