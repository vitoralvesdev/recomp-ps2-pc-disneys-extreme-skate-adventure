// @category PS2Port
// Marca no Ghidra as funcoes C que os scripts QB chamam, a partir do TSV de scripts/qb_cfuncs.py.
// Nao troca o nome primario (FUN_xxxxxxxx continua sendo o nome que os exports e o AOT usam): cria um rotulo
// secundario "CFunc_<Nome>" no inicio da funcao e um comentario de cabecalho "QB: <Nome> (checksum)".
// args: 0=cfuncs.tsv
// Rodar de preferencia contra uma COPIA do projeto, como os demais scripts que escrevem (ver
// docs/historico-tecnico.md), ate decidir se os rotulos entram no analysis/DisneySkate.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.CodeUnit;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.SourceType;
import java.io.*;
import java.nio.charset.StandardCharsets;

public class ps2_apply_cfunc_names extends GhidraScript {
 @Override
 protected void run() throws Exception {
  String[] args = getScriptArgs();
  if (args.length < 1) { printerr("uso: ps2_apply_cfunc_names.java <cfuncs.tsv>"); return; }
  int labels = 0, missing = 0, lines = 0;
  try (BufferedReader r = new BufferedReader(new InputStreamReader(new FileInputStream(args[0]), StandardCharsets.UTF_8))) {
   String line = r.readLine(); // cabecalho
   while ((line = r.readLine()) != null) {
    String[] f = line.split("\t");
    if (f.length < 4) continue;
    ++lines;
    Address a = toAddr(Long.parseLong(f[1], 16));
    Function fn = getFunctionAt(a);
    if (fn == null) { ++missing; println("sem funcao em " + f[1] + " (" + f[2] + ")"); }
    currentProgram.getSymbolTable().createLabel(a, "CFunc_" + f[2], SourceType.USER_DEFINED);
    CodeUnit cu = currentProgram.getListing().getCodeUnitAt(a);
    if (cu != null) {
     String old = cu.getComment(CodeUnit.PLATE_COMMENT);
     String add = "QB: " + f[2] + " (checksum " + f[3] + ")";
     if (old == null || !old.contains(add)) cu.setComment(CodeUnit.PLATE_COMMENT, old == null ? add : old + "\n" + add);
    }
    ++labels;
   }
  }
  println(lines + " entradas, " + labels + " rotulos, " + missing + " enderecos sem funcao no Ghidra");
 }
}
