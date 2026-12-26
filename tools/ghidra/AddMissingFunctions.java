// Creates functions listed in a CSV (address,kind,stack_bytes,size) that auto-analysis missed, then exports them as C.
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.program.model.address.*;
import ghidra.program.model.data.*;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.*;
import ghidra.program.model.listing.Function.FunctionUpdateType;
import ghidra.program.model.symbol.SourceType;
import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.concurrent.*;

public class AddMissingFunctions extends GhidraScript {
    @Override public void run() throws Exception {
        String[] a = getScriptArgs();
        List<String> lines = Files.readAllLines(Paths.get(a[0]));
        int made = 0; List<String> failed = new ArrayList<>();
        for (String l : lines.subList(1, lines.size())) {
            String[] c = l.split(",", -1); Address at = toAddr(c[0]);
            if (getFunctionAt(at) != null) continue;
            clearListing(at, at.add(Math.max(1, Integer.parseInt(c[3])) - 1));
            new DisassembleCommand(at, null, true).applyTo(currentProgram, monitor);
            Function in = getFunctionContaining(at);
            Function f = createFunction(at, null);
            if (f == null) { failed.add(c[0] + (in == null ? "" : " inside " + in.getName())); continue; }
            f.addTag(c[1]); made++;
        }
        println("created " + made + ", failed " + failed.size() + " " + failed);
        int n = 0;
        for (String l : lines.subList(1, lines.size())) {
            String[] c = l.split(",", -1); Function f = getFunctionAt(toAddr(c[0])); if (f == null) continue;
            List<Variable> ps = new ArrayList<>();
            for (String r : c[4].trim().split(" ")) if (!r.isEmpty())
                ps.add(new ParameterImpl("reg_" + r, Undefined4DataType.dataType, currentProgram.getRegister(r.toUpperCase()), currentProgram));
            for (int i = 0; i < Integer.parseInt(c[2]) / 4; i++) ps.add(new ParameterImpl("stk_" + (i + 1), Undefined4DataType.dataType, 4 + 4 * i, currentProgram));
            f.setCustomVariableStorage(true);
            f.replaceParameters(ps, FunctionUpdateType.CUSTOM_STORAGE, true, SourceType.USER_DEFINED); n++;
        }
        println("signatures set " + n);
        List<Function> all = new ArrayList<>(); for (Function f : currentProgram.getFunctionManager().getFunctions(true)) all.add(f);
        String[] out = new String[all.size()]; ExecutorService ex = Executors.newFixedThreadPool(8); int T = 8;
        for (int t = 0; t < T; t++) { final int t0 = t; ex.submit(() -> {
            DecompInterface d = new DecompInterface(); d.openProgram(currentProgram);
            for (int i = t0; i < out.length; i += T) { Function f = all.get(i); DecompileResults r = d.decompileFunction(f, 30, monitor);
                out[i] = r != null && r.decompileCompleted() ? "// " + f.getName() + " @ " + f.getEntryPoint() + (f.getTags().isEmpty() ? "" : " " + f.getTags()) + "\n" + r.getDecompiledFunction().getC() : "// DECOMPILE FAILED: " + f.getName() + " @ " + f.getEntryPoint(); }
            d.dispose(); }); }
        ex.shutdown(); ex.awaitTermination(10, TimeUnit.MINUTES);
        try (PrintWriter w = new PrintWriter(a[1])) { for (String s : out) w.println(s); }
        println("exported " + out.length + " functions, failed " + Arrays.stream(out).filter(s -> s == null || s.startsWith("// DECOMPILE FAILED")).count());
    }
}
