import ghidra.app.decompiler.*;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
public class Dec extends GhidraScript {
    public void run() throws Exception {
        DecompInterface d = new DecompInterface();
        d.openProgram(currentProgram);
        for (String a : getScriptArgs()) {
            ghidra.program.model.address.Address at = toAddr(Long.parseLong(a, 16));
            Function f = getFunctionContaining(at);
            // ponteiros de script do QB nem sempre viraram funcao na analise: cria na hora (projeto somente leitura)
            if (f == null) { disassemble(at); f = createFunction(at, null); }
            if (f == null) { println("NOFUNC " + a); continue; }
            DecompileResults r = d.decompileFunction(f, 120, monitor);
            println("=== " + f.getName() + " " + f.getEntryPoint());
            if (r.getDecompiledFunction() != null) println(r.getDecompiledFunction().getC());
        }
    }
}
