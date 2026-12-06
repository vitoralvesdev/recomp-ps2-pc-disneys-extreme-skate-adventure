// @category PS2Port
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import java.io.*;

public class ps2_multi_decompile extends GhidraScript {
 public void run() throws Exception {
  String[] args = getScriptArgs();
  File output = new File(args[0]);
  DecompInterface decompiler = new DecompInterface();
  try (PrintWriter out = new PrintWriter(output, "UTF-8")) {
   out.println("Program: " + currentProgram.getName());
   out.println("Language: " + currentProgram.getLanguageID());
   out.println("Functions: " + currentProgram.getFunctionManager().getFunctionCount());
   decompiler.openProgram(currentProgram);
   for (int i = 1; i < args.length; ++i) {
    Address at = toAddr(Long.decode(args[i]));
    Function function = getFunctionContaining(at);
    out.println("\n===== " + args[i] + " =====");
    if (function == null) {
     out.println("No containing function; disassembly from the address:");
     InstructionIterator it = currentProgram.getListing().getInstructions(at, true);
     for (int n = 0; n < 48 && it.hasNext(); ++n) out.println("  " + it.next());
     continue;
    }
    out.println("entry=" + function.getEntryPoint() + " name=" + function.getName()
     + " body=" + function.getBody().getNumAddresses() + " bytes");
    DecompileResults results = decompiler.decompileFunction(function, 120, monitor);
    if (results.decompileCompleted() && results.getDecompiledFunction() != null) {
     out.println(results.getDecompiledFunction().getC());
    } else {
     out.println("Decompilation incomplete: " + results.getErrorMessage());
    }
   }
  } finally { decompiler.dispose(); }
 }
}
