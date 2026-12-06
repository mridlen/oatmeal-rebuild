import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.function.ApplyFunctionSignatureCmd;
import ghidra.program.model.data.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.SourceType;
// sets signatures for the RandomPatch helpers so the decompiler keeps call arguments
public class SetSigs extends GhidraScript {
  DataType u = new UnsignedIntegerDataType(), i = new IntegerDataType(), f = new FloatDataType(), d = new DoubleDataType();
  DataType vp = new PointerDataType(new VoidDataType()), up = new PointerDataType(new UnsignedIntegerDataType()), fp = new PointerDataType(new FloatDataType());
  void sig(String addr, String name, DataType ret, String cc, DataType... args) throws Exception {
    Function fn = getFunctionAt(toAddr(addr));
    if (fn == null) fn = createFunction(toAddr(addr), name);
    FunctionDefinitionDataType def = new FunctionDefinitionDataType(name);
    def.setReturnType(ret);
    ParameterDefinition[] p = new ParameterDefinition[args.length];
    for (int k = 0; k < args.length; k++) p[k] = new ParameterDefinitionImpl("a" + k, args[k], null);
    def.setArguments(p);
    def.setCallingConvention(cc);
    new ApplyFunctionSignatureCmd(fn.getEntryPoint(), def, SourceType.USER_DEFINED).applyTo(currentProgram, monitor);
    fn.setName(name, SourceType.USER_DEFINED);
  }
  public void run() throws Exception {
    sig("10017450", "RandomPatch", new VoidDataType(), "__thiscall", vp);
    sig("1002c390", "rpow", d, "__cdecl", f, f);
    sig("1002c3a0", "rsqrt", d, "__cdecl", f);
    sig("1002c3b0", "rtanh", d, "__cdecl", f);
    sig("1002c470", "mt_real", d, "__thiscall");
    sig("1002c590", "mt_u32", u, "__thiscall");
    sig("1002c6a0", "mt_int", u, "__thiscall", up);
    sig("10013f80", "rnd_h13f80", new VoidDataType(), "__cdecl", fp);
    sig("10014ab0", "rnd_h14ab0", new VoidDataType(), "__cdecl", fp);
    sig("10015c70", "rnd_h15c70", new VoidDataType(), "__cdecl", fp, f);
    sig("10015890", "FUN_10015890", new VoidDataType(), "__cdecl", i, fp, f);
    sig("10015400", "FUN_10015400", new VoidDataType(), "__cdecl", i, fp);
    sig("100161c0", "FUN_100161c0", i, "__cdecl", i, fp);
  }
}
