// @category PS2Port
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressIterator;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.scalar.Scalar;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.RefType;
import java.io.*;
import java.util.*;

// Uso: ps2_graph_export.java <saidaDir>
// Exporta o grafo do programa em TSV: funcoes, arestas de referencia e acessos a
// registrador de hardware. O acesso a registrador nao vira referencia do Ghidra quando o
// jogo monta a base com lui e soma deslocamento, entao a base e refeita instrucao por
// instrucao dentro de cada funcao. Roda uma vez; o cruzamento depois e offline em re_graph.py.
public class ps2_graph_export extends GhidraScript {
 static final long EE_LO = 0x10000000L, EE_HI = 0x11000000L;
 static final long IOP_LO = 0x1F800000L, IOP_HI = 0x1FA00000L;
 static final long ROM_LO = 0x1FC00000L, ROM_HI = 0x20000000L;
 static final String[] MEM = { "lb", "lbu", "lh", "lhu", "lw", "lwl", "lwr", "lq", "ld", "sb", "sh", "sw",
  "swl", "swr", "sq", "sd", "lwc1", "swc1", "cdc1", "cwc1", "lqc1", "sqc1", "cdq", "clq", "pref", "cache" };

 long[] bStart, bEnd;
 PrintWriter hw;
 PrintWriter ed;
 long refs, hwRows, instrs;

 public void run() throws Exception {
  File dir = new File(getScriptArgs()[0]);
  dir.mkdirs();
  MemoryBlock[] blocks = currentProgram.getMemory().getBlocks();
  bStart = new long[blocks.length];
  bEnd = new long[blocks.length];
  for (int i = 0; i < blocks.length; i++) {
   bStart[i] = blocks[i].getStart().getOffset();
   bEnd[i] = blocks[i].getEnd().getOffset();
  }

  try (PrintWriter fn = new PrintWriter(new File(dir, "ghidra-functions.tsv"), "UTF-8");
       PrintWriter edges = new PrintWriter(new File(dir, "ghidra-edges.tsv"), "UTF-8");
       PrintWriter hwp = new PrintWriter(new File(dir, "ghidra-hw.tsv"), "UTF-8")) {
   ed = edges;
   hw = hwp;
   fn.println("entry\tname\tkind\tbodyBytes\tsigSource");
   ed.println("srcFn\tsrcName\tsrcAddr\tdstAddr\tdstFn\tdstName\trefType\tkind\taccess\tinMemory\tspace\tsource\tmnemonic");
   hw.println("hwAddr\tregion\tfn\tfnName\taddr\tmnemonic\taccess\torigin\tdetail");

   FunctionIterator fs = currentProgram.getFunctionManager().getFunctions(true);
   while (fs.hasNext()) {
    Function f = fs.next();
    int size = 0;
    AddressIterator addrs = f.getBody().getAddresses(true);
    while (addrs.hasNext()) { addrs.next(); size++; }
    fn.println(hex(f.getEntryPoint()) + "\t" + f.getName() + "\t"
     + (f.isExternal() ? "EXTERNAL" : "INTERNAL") + "\t" + size + "\t" + f.getSignatureSource());
    scanFunction(f);
    if (monitor.isCancelled()) { println("cancelado em " + instrs); break; }
   }

   InstructionIterator orphan = currentProgram.getListing().getInstructions(true);
   while (orphan.hasNext()) {
    Instruction in = orphan.next();
    if (getFunctionContaining(in.getAddress()) == null) row(in);
   }
  }
  println("instrucoes=" + instrs + " referencias=" + refs + " linhasHw=" + hwRows);
 }

 // Primeira passada registra as bases (lui/li e o deslocamento somado depois); a segunda
 // resolve cada acesso de memoria cuja base seja uma registrador de hardware conhecido.
 void scanFunction(Function f) {
  Map<String, Long> bases = new HashMap<>();
  List<Instruction> body = new ArrayList<>();
  InstructionIterator it = currentProgram.getListing().getInstructions(f.getBody(), true);
  while (it.hasNext()) {
   Instruction in = it.next();
   body.add(in);
   instrs++;
   Register dst = reg(in, 0);
   String mnem = in.getMnemonicString().toLowerCase();
   if (dst != null && (mnem.equals("lui") || mnem.equals("li"))) {
    Long v = scalar(in, 1);
    if (v != null) {
     long cand = hwFromLui(v);
     if (cand > 0) bases.put(name(dst), cand);
    }
   } else if (dst != null && (mnem.equals("addiu") || mnem.equals("daddiu") || mnem.equals("ori"))) {
    Register src = reg(in, 1);
    Long imm = scalar(in, 2);
    if (src != null && imm != null && bases.containsKey(name(src)))
     bases.put(name(dst), bases.get(name(src)) + imm);
   }
   row(in);
  }
  for (Instruction in : body) {
   if (!isMem(in.getMnemonicString().toLowerCase())) continue;
   Register base = lastReg(in);
   if (base == null) continue;
   Long value = bases.get(name(base));
   if (value == null) continue;
   Long off = offsetOf(in);
   long target = value + (off == null ? 0 : off);
   if (isHw(target))
    line(target, in, access(in.getMnemonicString(), null), "BASE",
     name(base) + "+0x" + Long.toHexString(off == null ? 0 : off));
  }
 }

 void row(Instruction in) {
  String mnem = in.getMnemonicString();
  for (Reference r : in.getReferencesFrom()) {
   refs++;
   Address to = r.getToAddress();
   RefType rt = r.getReferenceType();
   boolean flow = rt.isCall() || rt.isJump();
   boolean mapped = inMemory(to.getOffset());
   Function sf = getFunctionContaining(in.getAddress());
   Function tf = mapped ? getFunctionContaining(to) : null;
   ed.println((sf == null ? "-" : hex(sf.getEntryPoint())) + "\t" + (sf == null ? "-" : sf.getName())
    + "\t" + hex(in.getAddress()) + "\t" + hex(to)
    + "\t" + (tf == null ? "-" : hex(tf.getEntryPoint())) + "\t" + (tf == null ? "-" : tf.getName())
    + "\t" + rt + "\t" + (flow ? "FLOW" : "DATA") + "\t" + access(mnem, rt)
    + "\t" + (mapped ? 1 : 0) + "\t" + to.getAddressSpace().getName() + "\t" + r.getSource() + "\t" + mnem);
   if (isHw(to.getOffset())) line(to.getOffset(), in, access(mnem, rt), "REF", rt.toString());
  }
  for (int op = 0; op < in.getNumOperands(); op++) {
   for (Object o : in.getOpObjects(op)) {
    long v = -1;
    String kind = null;
    if (o instanceof Scalar) { v = ((Scalar) o).getValue(); kind = "CONST"; }
    else if (o instanceof Address) { v = ((Address) o).getOffset(); kind = "ADDR"; }
    if (v < 0) continue;
    if (isHw(v)) line(v, in, access(mnem, null), kind, o.getClass().getSimpleName());
    if (mnem.equalsIgnoreCase("lui")) {
     long cand = hwFromLui(v);
     if (cand > 0) line(cand, in, "-", "LUI", "0x" + Long.toHexString(v));
    }
   }
  }
 }

 void line(long target, Instruction in, String access, String origin, String detail) {
  Function f = getFunctionContaining(in.getAddress());
  hw.println(hex(target) + "\t" + region(target) + "\t" + (f == null ? "-" : hex(f.getEntryPoint()))
   + "\t" + (f == null ? "-" : f.getName()) + "\t" + hex(in.getAddress()) + "\t" + in.getMnemonicString()
   + "\t" + access + "\t" + origin + "\t" + (detail == null ? "" : detail.replace("\t", " ")));
  hwRows++;
 }

 long hwFromLui(long v) {
  if (isHw(v)) return v;
  if (v >= 0 && v <= 0xffff && isHw(v << 16)) return v << 16;
  if (v > 0xffff && isHw(v << 16)) return v << 16;
  return -1;
 }

 Register reg(Instruction in, int op) {
  if (op >= in.getNumOperands()) return null;
  for (Object o : in.getOpObjects(op)) if (o instanceof Register) return (Register) o;
  return null;
 }

 Long scalar(Instruction in, int op) {
  if (op >= in.getNumOperands()) return null;
  for (Object o : in.getOpObjects(op)) if (o instanceof Scalar) return ((Scalar) o).getValue();
  return null;
 }

 // Em MIPS o operando de memoria vem por ultimo: em sw rt, off(base) a base e o ultimo registrador.
 Register lastReg(Instruction in) {
  Register found = null;
  for (int op = 0; op < in.getNumOperands(); op++)
   for (Object o : in.getOpObjects(op))
    if (o instanceof Register) found = (Register) o;
  return found;
 }

 Long offsetOf(Instruction in) {
  Long best = null;
  for (int op = 0; op < in.getNumOperands(); op++)
   for (Object o : in.getOpObjects(op))
    if (o instanceof Scalar) {
     long v = ((Scalar) o).getValue();
     if (v >= -0x8000 && v < 0x100000 && (best == null || Math.abs(v) < Math.abs(best))) best = v;
    }
  return best;
 }

 static String name(Register r) {
  return r.getBaseRegister().getName().toUpperCase();
 }

 boolean isMem(String mnem) {
  for (String m : MEM) if (mnem.startsWith(m)) return true;
  return false;
 }

 boolean inMemory(long off) {
  for (int i = 0; i < bStart.length; i++) if (off >= bStart[i] && off <= bEnd[i]) return true;
  return false;
 }

 static boolean isHw(long v) {
  return (v >= EE_LO && v < EE_HI) || (v >= IOP_LO && v < IOP_HI) || (v >= ROM_LO && v < ROM_HI);
 }

 static String region(long v) {
  if (v >= EE_LO && v < EE_HI) return "EE-reg";
  if (v >= IOP_LO && v < IOP_HI) return "IOP-reg";
  return "IOP-rom";
 }

 static String access(String mnem, RefType t) {
  String m = mnem.toLowerCase();
  if (m.startsWith("st") || m.startsWith("sq") || m.startsWith("sd") || m.equals("sw") || m.equals("sh")
   || m.equals("sb") || m.startsWith("swl") || m.startsWith("swr") || m.equals("cdq") || m.startsWith("swc")) return "W";
  if (m.startsWith("ld") || m.startsWith("lq") || m.equals("lw") || m.equals("lh") || m.equals("lbu")
   || m.startsWith("lwr") || m.startsWith("lwl") || m.startsWith("mfc") || m.equals("clq") || m.startsWith("lwc")) return "R";
  if (t != null) {
   String s = t.toString();
   if (s.contains("WRITE")) return "W";
   if (s.contains("READ")) return "R";
  }
  return "-";
 }

 static String hex(Address a) {
  return "0x" + Long.toHexString(a.getOffset());
 }

 static String hex(long v) {
  return "0x" + Long.toHexString(v);
 }
}
