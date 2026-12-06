import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
import java.io.*;
// args: outfile addr1 addr2 ...
public class DecompLong extends GhidraScript {
  public void run() throws Exception {
    String[] a = getScriptArgs();
    PrintWriter w = new PrintWriter(new FileWriter(a[0]));
    DecompInterface d = new DecompInterface(); DecompileOptions o = new DecompileOptions(); o.setMaxPayloadMBytes(2000); o.setMaxInstructions(1000000); d.setOptions(o); d.openProgram(currentProgram);
    for (int i = 1; i < a.length; i++) {
      Address ad = toAddr(a[i]);
      Function f = getFunctionAt(ad);
      if (f == null) f = getFunctionContaining(ad);
      if (f == null) { f = createFunction(ad, null); }
      if (f == null) { w.println("// no function at " + a[i]); continue; }
      DecompileResults r = d.decompileFunction(f, 1800, monitor);
      w.println("// ===== " + f.getName() + " @ " + f.getEntryPoint());
      w.println(r.decompileCompleted() ? r.getDecompiledFunction().getC() : "// FAILED " + r.getErrorMessage());
    }
    w.close();
  }
}
