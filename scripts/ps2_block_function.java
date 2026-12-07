// @category PS2Port
// Functioniza um bloco contiguo de codigo que o Ghidra nao mapeou como FUN_ e despeja:
// cobertura da listagem, XREFs de entrada, saidas, desmontagem com os enderecos de IO
// dobrados (lui+ori/addiu, mesma tecnica de ps2_graph_export.java) e o pseudocodigo.
// args: 0=saida  1=inicio  2=fim(exclusivo)
// Rodar contra uma COPIA do projeto (build/ghidra-block-15a4c0-20261207.ps1) para que
// analysis/DisneySkate e os TSVs exportados dele continuem identicos.
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressRange;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.address.AddressSetView;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.listing.Listing;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.lang.Register;
import ghidra.program.model.scalar.Scalar;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.SourceType;
import java.io.*;
import java.util.*;

public class ps2_block_function extends GhidraScript {

 static final String[] MEM = { "lb", "lbu", "lh", "lhu", "lw", "lwl", "lwr", "lq", "ld", "sd",
  "sb", "sh", "sw", "swl", "swr", "sq", "lwc1", "swc1", "cwc1", "lqc1", "sqc1" };

 private long[][] ranges;

 private boolean isMapped(long a) {
  if (ranges == null) {
   List<long[]> list = new ArrayList<>();
   for (MemoryBlock b : currentProgram.getMemory().getBlocks())
    list.add(new long[] { b.getStart().getOffset(), b.getEnd().getOffset() });
   ranges = list.toArray(new long[0][]);
  }
  for (long[] r : ranges) if (a >= r[0] && a <= r[1]) return true;
  return false;
 }

 private static Register reg(Instruction in, int op) {
  if (op >= in.getNumOperands()) return null;
  for (Object o : in.getOpObjects(op)) if (o instanceof Register) return (Register) o;
  return null;
 }

 private static Long scalar(Instruction in, int op) {
  if (op >= in.getNumOperands()) return null;
  for (Object o : in.getOpObjects(op)) if (o instanceof Scalar) return ((Scalar) o).getValue();
  return null;
 }

 // O lspec do R5900 expoe o mesmo par como "V1" e "V1_QW": normaliza para o nome de 32 bits
 // para que o mapa de bases sobreviva ao operando de memoria de 128 bits.
 private static String name(Register r) {
  String n = r.getBaseRegister().getName().toUpperCase();
  int i = n.indexOf('_');
  return i > 0 ? n.substring(0, i) : n;
 }

 private static boolean isZero(Register r) {
  String n = name(r);
  return n.equals("$0") || n.equals("ZERO") || n.equals("R0");
 }

 private static boolean isMem(String m) {
  for (String x : MEM) if (m.startsWith(x)) return true;
  return false;
 }

 private static Register lastReg(Instruction in) {
  Register found = null;
  for (int op = 0; op < in.getNumOperands(); op++)
   for (Object o : in.getOpObjects(op)) if (o instanceof Register) found = (Register) o;
  return found;
 }

 private static Long offsetOf(Instruction in) {
  Long best = null;
  for (int op = 0; op < in.getNumOperands(); op++)
   for (Object o : in.getOpObjects(op)) if (o instanceof Scalar) {
    long v = ((Scalar) o).getValue();
    if (best == null || Math.abs(v) < Math.abs(best)) best = v;
   }
  return best;
 }

 public void run() throws Exception {
  String[] args = getScriptArgs();
  File output = new File(args[0]);
  long start = Long.decode(args[1]);
  long end = Long.decode(args[2]);
  Listing listing = currentProgram.getListing();
  try (PrintWriter out = new PrintWriter(output, "UTF-8")) {
   out.println("Programa: " + currentProgram.getName() + " | linguagem: "
    + currentProgram.getLanguageID() + " | funcoes antes: "
    + currentProgram.getFunctionManager().getFunctionCount());
   out.println("Bloco pedido: 0x" + Long.toHexString(start) + "-0x"
    + Long.toHexString(end) + " = " + (end - start) + " bytes");
   out.println("Funcao existente contendo o inicio: " + getFunctionContaining(toAddr(start)));

   int insCount = 0, dataCount = 0;
   long insBytes = 0, dataBytes = 0;
   Address cur = toAddr(start);
   while (cur.getOffset() < end) {
    Instruction ci = listing.getInstructionContaining(cur);
    if (ci != null && ci.getAddress().getOffset() == cur.getOffset()) {
     insCount++; insBytes += ci.getLength();
     cur = toAddr(cur.getOffset() + ci.getLength());
     continue;
    }
    ghidra.program.model.listing.Data d = listing.getDataAt(cur);
    if (d != null) { dataCount++; dataBytes += d.getLength(); cur = toAddr(cur.getOffset() + d.getLength()); continue; }
    cur = toAddr(cur.getOffset() + 1);
   }
   out.println("Bloco: " + insCount + " instrucoes (" + insBytes + " bytes) e " + dataCount
    + " itens de dados (" + dataBytes + " bytes) ja Decodificados na faixa");

   AddressSet body = new AddressSet(toAddr(start), toAddr(end - 1));
   CreateFunctionCmd cmd = new CreateFunctionCmd("block_00" + Long.toHexString(start),
    toAddr(start), body, SourceType.USER_DEFINED);
   boolean ok = cmd.applyTo(currentProgram, monitor);
   out.println("CreateFunctionCmd ok=" + ok + " getFunction=" + cmd.getFunction());
   Function f = getFunctionAt(toAddr(start));
   if (f == null) { out.println("Falhou criar a funcao."); return; }
   AddressSetView fb = f.getBody();
   out.println("Funcao: " + f.getName() + " entry=" + f.getEntryPoint() + " corpo="
    + fb.getNumAddresses() + " bytes, " + fb.getNumAddressRanges() + " faixas");
   out.println("Funcoes depois: " + currentProgram.getFunctionManager().getFunctionCount());
   for (AddressRange r : fb.getAddressRanges()) {
    out.println("  faixa: 0x" + Long.toHexString(r.getMinAddress().getOffset()) + "-0x"
     + Long.toHexString(r.getMaxAddress().getOffset()) + " (" + (r.getMaxAddress().getOffset() - r.getMinAddress().getOffset() + 1) + " bytes)");
   }

   out.println("");
   out.println("--- referencias de todo o programa para dentro do bloco ---");
   Set<String> xrs = new TreeSet<>();
   InstructionIterator siteIt = listing.getInstructions(toAddr(start), true);
   while (siteIt.hasNext()) {
    Address a = siteIt.next().getAddress();
    if (a.getOffset() >= end) break;
    for (Reference r : currentProgram.getReferenceManager().getReferencesTo(a)) {
     Function from = getFunctionContaining(r.getFromAddress());
     xrs.add(String.format("%-20s %-12s 0x%06x (%s) -> 0x%06x", r.getReferenceType(),
      String.valueOf(r.getSource()), r.getFromAddress().getOffset(),
      from == null ? "fora de funcao" : from.getName(), a.getOffset()));
    }
   }
   if (xrs.isEmpty()) out.println("  (nenhuma: o bloco so e alcancado por pc dinamico)");
   for (String s : xrs) out.println("  " + s);

   out.println("");
   out.println("--- saidas do bloco para fora dele ---");
   Set<String> outs = new TreeSet<>();
   InstructionIterator outIt = listing.getInstructions(toAddr(start), true);
   while (outIt.hasNext()) {
    Address a = outIt.next().getAddress();
    if (a.getOffset() >= end) break;
    for (Reference r : currentProgram.getReferenceManager().getReferencesFrom(a)) {
     long d = r.getToAddress().getOffset();
     if (d >= start && d < end) continue;
     Function tf = getFunctionContaining(toAddr(d));
     outs.add(String.format("0x%06x -> 0x%06x %-22s %s", a.getOffset(), d,
      tf == null ? "(fora de funcao)" : tf.getName(), r.getReferenceType()));
    }
   }
   if (outs.isEmpty()) out.println("  (nenhuma)");
   for (String s : outs) out.println("  " + s);

   out.println("");
   out.println("--- desmontagem com lui/ori/addiu dobrados ---");
   Map<String, Long> bases = new HashMap<>();
   InstructionIterator it = listing.getInstructions(toAddr(start), true);
   int printed = 0;
   while (it.hasNext()) {
    Instruction ins = it.next();
    if (ins.getAddress().getOffset() >= end) break;
    // Ghidra marca o delay slot no proprio mnemonic ("_lui", "_sw"): descarta o prefixo
    String mnem = ins.getMnemonicString().toLowerCase().replaceFirst("^_+", "");
    String note = "";
    if (isMem(mnem)) {
     Register base = lastReg(ins);
     Long off = offsetOf(ins);
     Long b = base == null ? Long.valueOf(0L) : (isZero(base) ? Long.valueOf(0L) : bases.get(name(base)));
     if (b != null) {
      long a = (b + (off == null ? 0L : off)) & 0xffffffffL;
      note = String.format("   ; [&0x%08x]", a) + (isMapped(a) ? "" : "  <- sem conteudo no arquivo");
     } else if (base != null) {
      note = "   ; base " + name(base) + " desconhecida";
     }
    }
    out.println(String.format("  0x%06x  %-44s%s", ins.getAddress().getOffset(),
     ins.toString(), note));

    Register dst = reg(ins, 0);
    if (dst != null && isMem(mnem) && mnem.charAt(0) == 'l' && !isZero(dst)) {
     bases.remove(name(dst)); // load sobrescreve o destino depois de usada a nota
    } else if (dst != null && !isMem(mnem)) {
     if (mnem.equals("lui") || mnem.equals("li")) {
      Long v = scalar(ins, 1);
      bases.remove(name(dst));
      if (v != null) bases.put(name(dst), mnem.equals("lui") ? ((v & 0xffffL) << 16) : v);
     } else if (mnem.equals("ori") || mnem.equals("addiu") || mnem.equals("daddiu")
      || mnem.equals("addu") || mnem.equals("or")) {
      Register src = reg(ins, 1);
      Long imm = scalar(ins, 2);
      // le a base ANTES de descartar o destino: ori v0,v0,im edita o proprio registrador
      Long b = (src == null || imm == null) ? null : bases.get(name(src));
      bases.remove(name(dst));
      if (b != null) {
       bases.put(name(dst), ((mnem.equals("ori") || mnem.equals("or"))
        ? ((b & 0xffff0000L) | (imm & 0xffffL)) : (b + imm)) & 0xffffffffL);
      }
     } else if (!mnem.equals("nop")) {
      bases.remove(name(dst));
     }
    }
    if (++printed > 1200) { out.println("  ... cortado"); break; }
   }
   out.println("instrucoes montadas no bloco: " + printed);

   DecompInterface dec = new DecompInterface();
   try {
    dec.openProgram(currentProgram);
    DecompileResults res = dec.decompileFunction(f, 120, monitor);
    out.println("");
    out.println("--- pseudocodigo do Ghidra ---");
    if (res.decompileCompleted() && res.getDecompiledFunction() != null) {
     out.println(res.getDecompiledFunction().getC());
    } else {
     out.println("Decompilacao incompleta: " + res.getErrorMessage());
    }
   } finally { dec.dispose(); }
   out.println("");
   out.println("O projeto original (analysis/DisneySkate) nao foi aberto: esta execucao"
    + " roda na copia de analysis/scratch-block.");
  }
  println("ps2_block_function: saida em " + output.getAbsolutePath());
 }
}
