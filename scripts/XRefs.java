import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.io.*;
// args: outfile addr...   lists functions referencing each address (+ ref type)
public class XRefs extends GhidraScript {
  public void run() throws Exception {
    String[] a = getScriptArgs(); PrintWriter w = new PrintWriter(new FileWriter(a[0]));
    for (int i = 1; i < a.length; i++) {
      w.println("== " + a[i]);
      for (Reference r : getReferencesTo(toAddr(a[i]))) {
        Function f = getFunctionContaining(r.getFromAddress());
        w.println("  " + r.getFromAddress() + " " + r.getReferenceType() + " in " + (f == null ? "?" : f.getName() + "@" + f.getEntryPoint()));
      }
    }
    w.close();
  }
}
