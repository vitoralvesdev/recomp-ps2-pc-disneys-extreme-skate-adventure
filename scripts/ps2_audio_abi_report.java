import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.listing.Parameter;
import java.io.File;
import java.io.PrintWriter;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

// Args: <outFile> <addr> [<addr> ...]
// Para cada endereco: desmontagem do corpo, pseudocodigo, referencias de entrada,
// pseudocodigo de cada caller e janela de instrucoes antes de cada chamada.
public class ps2_audio_abi_report extends GhidraScript {

	static final Set<String> COP1 = new HashSet<>(List.of(
		"mtc1","lwc1","mfc1","swc1","cfc1","ctc1","add.s","sub.s","mul.s","div.s","neg.s","abs.s","mov.s",
		"max.s","min.s","c.eq.s","c.lt.s","c.le.s","trunc.w.s","ceill.w.s","round.w.s","int.w.s","cvt.s.w"));

	private PrintWriter out;
	private DecompInterface decomp;

	public void run() throws Exception {
		out = new PrintWriter(new File(getScriptArgs()[0]), "UTF-8");
		decomp = new DecompInterface();
		decomp.openProgram(currentProgram);
		try {
			out.println("// programa: " + currentProgram.getName() + " imagem: " + currentProgram.getImageBase());
			out.println("// alvo: SLUS_206.07 SHA-256 2fe6ce3a08aade170be27ea221137c96aa15083a408d61856f605f1a40f321fc");
			for (int i = 1; i < getScriptArgs().length; i++) {
				long value = Long.decode(getScriptArgs()[i]);
				out.println("\n\n/* =================############ " + hex(value) + " ############================ */");
				reportCallee(value);
				reportCallers(value);
			}
		} finally {
			decomp.dispose();
			out.close();
		}
	}

	private String hex(long v) { return String.format("0x%08x", v); }

	private void reportCallee(long address) {
		Address addr = toAddr(address);
		Function fn = getFunctionContaining(addr);
		out.println("// endereco " + hex(address) + " funcao: " + (fn == null ? "<nenhuma>" : fn.getName()));
		if (fn != null) {
			out.println("// assinatura Ghidra: " + fn.getReturnType() + " " + fn.getName() + "(" + params(fn) + ")");
			printC(fn);
		}
		out.println("\n/* ---- desmontagem do corpo (ate 120 instrucoes) ---- */");
		Address start = fn == null ? addr : fn.getEntryPoint();
		InstructionIterator it = currentProgram.getListing().getInstructions(start, true);
		int count = 0;
		while (it.hasNext() && count++ < 120) {
			Instruction in = it.next();
			out.println(flag(in) + fmt(in));
		}
	}

	private void reportCallers(long address) {
		out.println("\n/* ---- referencias de entrada para " + hex(address) + " ---- */");
		List<Instruction> sites = new ArrayList<>();
		Set<Long> done = new HashSet<>();
		for (var ref : currentProgram.getReferenceManager().getReferencesTo(toAddr(address))) {
			Instruction in = currentProgram.getListing().getInstructionAt(ref.getFromAddress());
			out.println("// from " + ref.getFromAddress() + " tipo " + ref.getReferenceType()
				+ " texto " + (in == null ? "<nao-instrucao>" : in.toString()));
			if (in != null) sites.add(in);
		}
		if (sites.isEmpty()) out.println("// SEM REFERENCIAS - chamadas podem ser indiretas (jalr com endereco em registrador)");
		for (Instruction site : sites) {
			Function fn = getFunctionContaining(site.getAddress());
			if (fn == null || !done.add(fn.getEntryPoint().getOffset())) continue;
			out.println("\n/* ==== caller " + fn.getName() + " @" + fn.getEntryPoint() + " params=" + fn.getParameterCount() + " ==== */");
			out.println("// assinatura atual: " + params(fn));
			printC(fn);
			out.println("\n/* ---- janela de 60 instrucoes antes/dentro de " + site.getAddress() + " ---- */");
			List<Instruction> window = new ArrayList<>();
			Instruction cur = site;
			for (int i = 0; i < 60 && cur != null; i++) { window.add(0, cur); cur = currentProgram.getListing().getInstructionBefore(cur.getAddress()); }
			for (Instruction in : window) out.println(flag(in) + fmt(in));
			out.println("/* ---- fim da janela ---- */");
		}
	}

	private String params(Function fn) {
		StringBuilder sb = new StringBuilder();
		for (Parameter p : fn.getParameters()) { if (sb.length() > 0) sb.append(", "); sb.append(p.getDataType()).append(' ').append(p.getName()); }
		return sb.toString();
	}

	private void printC(Function fn) {
		DecompileResults res = decomp.decompileFunction(fn, 120, monitor);
		out.println(res.decompileCompleted() ? res.getDecompiledFunction().getC() : "// descompilacao falhou: " + res.getErrorMessage());
	}

	// Marca instrucoes COP1/registradores de argumento para leitura facil do log.
	private String flag(Instruction in) {
		String m = in.getMnemonicString().toLowerCase();
		String ops = in.getOpObjects(0).length > 0 ? in.getOpObjects(0)[0].toString() : "";
		if (COP1.contains(m)) return "FLOAT> ";
		if (m.equals("jal") || m.equals("jalr") || m.equals("jsr") || m.equals("b") || m.startsWith("b")) return "BRANCH> ";
		if (ops.equals("v0") || ops.equals("a0") || ops.equals("a1")) return "ARG/RET> ";
		return "       ";
	}

	private String fmt(Instruction in) {
		StringBuilder sb = new StringBuilder(String.format("  %08x  %-10s", in.getAddress().getOffset(), in.getMnemonicString()));
		String rest = in.toString().substring(in.getMnemonicString().length()).trim();
		sb.append(rest);
		return sb.toString();
	}
}
