import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.DataType;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.symbol.Reference;
import java.io.File;
import java.io.PrintWriter;

// Args: <outFile> <addr> [<addr> ...]
// Lista toda instrucao que le/escreve cada endereco de dados, com o valor inicial armazenado.
public class ps2_data_access_report extends GhidraScript {
	public void run() throws Exception {
		try (PrintWriter out = new PrintWriter(new File(getScriptArgs()[0]), "UTF-8")) {
			out.println("// programa: " + currentProgram.getName() + " imagem: " + currentProgram.getImageBase());
			for (int i = 1; i < getScriptArgs().length; i++) {
				Address addr = toAddr(Long.decode(getScriptArgs()[i]));
				out.println("\n/* ===================== " + addr + " ===================== */");
				int raw = currentProgram.getMemory().getInt(addr);
				out.println("// valor inicial: int=0x" + String.format("%08x", raw)
					+ " como float=" + Float.intBitsToFloat(raw)
					+ " short[0]=" + currentProgram.getMemory().getShort(addr));
				int n = 0;
				for (Reference ref : currentProgram.getReferenceManager().getReferencesTo(addr)) {
					Instruction in = currentProgram.getListing().getInstructionAt(ref.getFromAddress());
					Functionish info = locate(in);
					out.println("// " + ref.getFromAddress() + " [" + ref.getReferenceType() + "] "
						+ (in == null ? "<dado/nao-instrucao>" : in.toString()) + "  em " + info.name + " @" + info.entry);
					if (in != null && info.body != null) out.println("   contexto: " + info.body);
					n++;
				}
				out.println("// total de acessos: " + n);
			}
		}
	}

	static class Functionish { String name = "<fora>"; String entry = "-"; String body; }

	private Functionish locate(Instruction in) {
		Functionish r = new Functionish();
		if (in == null) return r;
		var fn = getFunctionContaining(in.getAddress());
		if (fn != null) { r.name = fn.getName(); r.entry = fn.getEntryPoint().toString(); }
		StringBuilder sb = new StringBuilder();
		Instruction cur = in;
		java.util.List<String> lines = new java.util.ArrayList<>();
		for (int i = 0; i < 6 && cur != null; i++) {
			lines.add(0, String.format("%08x %s", cur.getAddress().getOffset(), cur.toString()));
			cur = currentProgram.getListing().getInstructionBefore(cur.getAddress());
		}
		for (String line : lines) { if (sb.length() > 0) sb.append(" | "); sb.append(line); }
		r.body = sb.toString();
		return r;
	}
}
