import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.SourceType;
// args: addr=name ...
public class Rename extends GhidraScript {
  public void run() throws Exception {
    for (String s : getScriptArgs()) {
      String[] p = s.split("=");
      Function f = getFunctionAt(toAddr(p[0]));
      if (f == null) f = createFunction(toAddr(p[0]), null);
      if (f != null) f.setName(p[1], SourceType.USER_DEFINED); else println("MISSING " + s);
    }
  }
}
