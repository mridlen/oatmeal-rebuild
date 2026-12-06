import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import java.io.*;
import java.util.*;
// args: outfile rootAddr maxDepth
public class CallTree extends GhidraScript {
  PrintWriter w; Set<Function> seen = new HashSet<>(); int max;
  public void run() throws Exception {
    String[] a = getScriptArgs();
    w = new PrintWriter(new FileWriter(a[0])); max = Integer.parseInt(a[2]);
    walk(getFunctionAt(toAddr(a[1])), 0); w.close();
  }
  void walk(Function f, int d) {
    if (f == null) return;
    boolean rep = !seen.add(f);
    w.printf("%s%s @%s size=%d%s%n", "  ".repeat(d), f.getName(), f.getEntryPoint(), f.getBody().getNumAddresses(), rep ? " (seen)" : "");
    if (rep || d >= max || f.isThunk() || f.isExternal()) return;
    List<Function> cs = new ArrayList<>(f.getCalledFunctions(monitor));
    cs.sort(Comparator.comparing(Function::getEntryPoint));
    for (Function c : cs) walk(c, d + 1);
  }
}
