import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.io.*;
public class Overview extends GhidraScript {
  public void run() throws Exception {
    PrintWriter w = new PrintWriter(new FileWriter(getScriptArgs()[0]));
    FunctionManager fm = currentProgram.getFunctionManager();
    w.println("functions: " + fm.getFunctionCount());
    w.println("== exports ==");
    for (Symbol s : currentProgram.getSymbolTable().getAllSymbols(true))
      if (s.isExternalEntryPoint()) w.println(s.getAddress() + " " + s.getName());
    w.println("== named functions ==");
    for (Function f : fm.getFunctions(true))
      if (!f.getName().startsWith("FUN_")) w.println(f.getEntryPoint() + " " + f.getName());
    w.close();
  }
}
