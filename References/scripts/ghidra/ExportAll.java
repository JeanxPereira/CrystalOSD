import java.io.PrintWriter;
import java.nio.file.Files;
import java.nio.file.Path;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;

public class ExportAll extends GhidraScript {
    @Override
    protected void run() throws Exception {
        Path out = Path.of(getScriptArgs()[0]);
        Files.createDirectories(out);
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        int written = 0, failed = 0;
        for (Function function : currentProgram.getFunctionManager().getFunctions(true)) {
            long entry = function.getEntryPoint().getOffset();
            DecompileResults results = decompiler.decompileFunction(function, 120, monitor);
            String body = results.decompileCompleted() ? results.getDecompiledFunction().getC()
                    : "DECOMPILE FAILED: " + results.getErrorMessage();
            if (!results.decompileCompleted()) {
                failed++;
            }
            try (PrintWriter writer = new PrintWriter(out.resolve(String.format("%08X.c", entry)).toFile(), "UTF-8")) {
                writer.println("// func " + function.getEntryPoint() + " " + function.getName());
                writer.print(body);
            }
            written++;
        }
        decompiler.dispose();
        println("EXPORT " + written + " functions, " + failed + " failed");
    }
}
