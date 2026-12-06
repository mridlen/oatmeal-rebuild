import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.pcode.*;
import ghidra.program.model.symbol.SourceType;
import java.io.*;
// args: outfile callee1,callee2,... target1 target2 ...
// Decompiles the callees and commits their parameter lists, so call sites in the targets show arguments.
public class SigDecomp extends GhidraScript {
  public void run() throws Exception {
    String[] a = getScriptArgs();
    DecompInterface d = new DecompInterface(); d.openProgram(currentProgram);
    for (String c : a[1].split(",")) {
      Function f = getFunctionAt(toAddr(c));
      if (f == null) { println("MISSING " + c); continue; }
      DecompileResults r = d.decompileFunction(f, 120, monitor);
      if (!r.decompileCompleted()) { println("FAILED " + c); continue; }
      HighFunctionDBUtil.commitParamsToDatabase(r.getHighFunction(), true, HighFunctionDBUtil.ReturnCommitOption.COMMIT, SourceType.ANALYSIS);
    }
    d.dispose(); d = new DecompInterface(); d.openProgram(currentProgram);
    PrintWriter w = new PrintWriter(new FileWriter(a[0]));
    for (int i = 2; i < a.length; i++) {
      Function f = getFunctionContaining(toAddr(a[i]));
      DecompileResults r = d.decompileFunction(f, 300, monitor);
      w.println("// ===== " + f.getName() + " @ " + f.getEntryPoint());
      w.println(r.decompileCompleted() ? r.getDecompiledFunction().getC() : "// FAILED " + r.getErrorMessage());
    }
    w.close();
  }
}
