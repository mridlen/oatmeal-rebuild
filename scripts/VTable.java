import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
import java.io.*;
// args: outfile vtableAddr count
public class VTable extends GhidraScript {
  public void run() throws Exception {
    String[] a = getScriptArgs();
    PrintWriter w = new PrintWriter(new FileWriter(a[0], true));
    Address v = toAddr(a[1]); int n = Integer.parseInt(a[2]);
    w.println("== vtable " + v);
    for (int i = 0; i < n; i++) {
      long p = getInt(v.add(i*4)) & 0xffffffffL;
      Address t = toAddr(p);
      Function f = getFunctionAt(t);
      if (f == null && currentProgram.getMemory().contains(t)) f = createFunction(t, null);
      w.printf("[%2d] +0x%03x %08x %s%n", i, i*4, p, f == null ? "?" : f.getName());
    }
    w.close();
  }
}
