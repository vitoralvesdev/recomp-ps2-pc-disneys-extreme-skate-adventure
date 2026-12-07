import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.symbol.RefType;
import ghidra.program.model.symbol.SourceType;
import java.io.*;
import java.util.*;

// Uso: ps2_ref_index.java <saida> <endereco> [<endereco> ...]
// Lista toda referencia (codigo + dados) para cada endereco, sem decompilar.
public class ps2_ref_index extends GhidraScript {
 public void run() throws Exception {
  try (PrintWriter out = new PrintWriter(new File(getScriptArgs()[0]), "UTF-8")) {
   for (int i = 1; i < getScriptArgs().length; i++) {
    long target = Long.decode(getScriptArgs()[i]).longValue();
    out.println("======== TARGET 0x" + Long.toHexString(target) + " ========");
    List<Function> callers = new ArrayList<>();
    int data = 0, code = 0;
    ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(toAddr(target));
    while (refs.hasNext()) {
     Reference r = refs.next();
     RefType t = r.getReferenceType();
     boolean isFlow = t.isCall() || t.isJump();
     if (isFlow) code++; else data++;
     Function f = getFunctionContaining(r.getFromAddress());
     out.println((isFlow ? "FLOW " : "DATA ") + r.getFromAddress() + " " + t + " src=" + r.getSource()
       + " fn=" + (f == null ? "-" : f.getEntryPoint() + " " + f.getName() + " [" + f.getSignatureSource() + "]"));
     if (f != null && isFlow && f.getEntryPoint().getOffset() != target) callers.add(f);
    }
    out.println("-- resumo: flow=" + code + " data=" + data + " funcoesChamadoras=" + new HashSet<>(callers).size());
    // Apontadores iguais ao alvo em tabelas de funcao (leitura dos 4 bytes na origem do DATA ref).
    for (Reference r : currentProgram.getReferenceManager().getReferencesTo(toAddr(target))) {
     if (r.getReferenceType().isCall() || r.getReferenceType().isJump()) continue;
     byte[] b = new byte[4];
     currentProgram.getMemory().getBytes(r.getFromAddress(), b);
     long v = (b[0] & 0xffL) | ((b[1] & 0xffL) << 8) | ((b[2] & 0xffL) << 16) | ((b[3] & 0xffL) << 24);
     out.println("POINTER em " + r.getFromAddress() + " = 0x" + Long.toHexString(v)
       + (v == target ? " (aponta para o alvo)" : ""));
    }
    Function self = currentProgram.getFunctionManager().getFunctionAt(toAddr(target));
    if (self != null) {
     out.println("FUNCAO no alvo: " + self.getName() + " chamadaPor=" + countCallers(self, out)
       + " origemSimbolo=" + self.getSignatureSource());
    } else {
     out.println("FUNCAO no alvo: (nao ha funcao definida neste endereco)");
    }
   }
  }
 }
 private String countCallers(Function f, PrintWriter out) {
  Set<String> names = new TreeSet<>();
  Set<Function> callers = f.getCallingFunctions(monitor);
  int n = 0;
  for (Function c : callers) {
   n++;
   if (names.size() < 40) names.add(c.getName());
  }
  out.println("  chamadores diretos: " + n + " " + names);
  return String.valueOf(n);
 }
}
