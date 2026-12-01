// @category PS2Port
// Exporta o pseudocodigo C de cada funcao do programa aberto, mais um indice CSV.
// Uso: -postScript ps2_export_program.java <diretorioDeSaida>
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import java.io.File;
import java.io.PrintWriter;

public class ps2_export_program extends GhidraScript {
	public void run() throws Exception {
		File outDir = new File(getScriptArgs()[0]);
		outDir.mkdirs();
		String base = currentProgram.getName().replaceAll("[^A-Za-z0-9_.-]", "_");
		DecompInterface decomp = new DecompInterface();
		decomp.openProgram(currentProgram);
		int total = 0;
		int ok = 0;
		int failed = 0;
		try (PrintWriter c = new PrintWriter(new File(outDir, base + ".c"), "UTF-8");
			 PrintWriter idx = new PrintWriter(new File(outDir, base + ".csv"), "UTF-8")) {
			c.println("// programa: " + currentProgram.getName());
			c.println("// linguagem: " + currentProgram.getLanguageID());
			c.println("// imagem: " + currentProgram.getImageBase());
			idx.println("address,name,returnType,params,thunks");
			FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
			while (it.hasNext() && !monitor.isCancelled()) {
				Function fn = it.next();
				total++;
				idx.println(fn.getEntryPoint() + ",\"" + fn.getName().replace("\"", "'") + "\",\""
						+ fn.getReturnType() + "\"," + fn.getParameterCount() + "," + fn.isThunk());
				DecompileResults res = decomp.decompileFunction(fn, 60, monitor);
				c.println("\n/* ==== " + fn.getEntryPoint() + " " + fn.getName() + " params="
						+ fn.getParameterCount() + " ==== */");
				if (res.decompileCompleted()) {
					c.print(res.getDecompiledFunction().getC());
					ok++;
				} else {
					c.println("/* falhou: " + res.getErrorMessage() + " */");
					failed++;
				}
			}
		} finally {
			decomp.dispose();
		}
		println("EXPORT " + base + " funcoes=" + total + " decompiladas=" + ok + " falhas=" + failed);
	}
}
