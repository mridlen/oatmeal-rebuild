import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
import java.io.*;
// args: outfile addr1 addr2 ...
public class Decomp extends GhidraScript {
  public void run() throws Exception {
    String[] a = getScriptArgs();
    PrintWriter w = new PrintWriter(new FileWriter(a[0]));
    DecompInterface d = new DecompInterface(); d.openProgram(currentProgram);
    for (int i = 1; i < a.length; i++) {
      Address ad = toAddr(a[i]);
      Function f = getFunctionAt(ad);
      if (f == null) f = getFunctionContaining(ad);
      if (f == null) { f = createFunction(ad, null); }
      if (f == null) { w.println("// no function at " + a[i]); continue; }
      DecompileResults r = d.decompileFunction(f, 60, monitor);
      w.println("// ===== " + f.getName() + " @ " + f.getEntryPoint());
      w.println(r.decompileCompleted() ? r.getDecompiledFunction().getC() : "// FAILED " + r.getErrorMessage());
    }
    w.close();
  }
}
