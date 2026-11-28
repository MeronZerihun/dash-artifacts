//
//  Jonathan Salwan - Copyright (C) 2013-08
//
//  http://shell-storm.org
//  http://twitter.com/JonathanSalwan
//
//  Note: Example 3 - https://shell-storm.org/blog/Taint-analysis-and-pattern-matching-with-Pin/
//        Spread the taint in memory/registers and follow your data.
//

#include "pin.H"
#include <asm/unistd.h>
#include <fstream>
#include <iostream>
#include <list>
#include <string>
#include <map>
#include <set>
#include <vector>

#define DEBUG_PIN false
#define PRINT_DEAD_STORES false

using namespace std;

/* bytes range tainted */
typedef struct range
{
  UINT64 start;
  UINT64 end;
} range;

typedef struct entry
{
  UINT64 ins_addr;
  bool arith_tainted;
  bool mem_tainted;

  entry(UINT64 adds, bool src1, bool src2)
  {
    ins_addr = adds;
    arith_tainted = src1;
    mem_tainted = src2;
  }
  entry()
  {
    ins_addr = 0;
    arith_tainted = false;
    mem_tainted = false;
  };
} entry;

enum TaintType
{
  NOT_SET, // Similar to Untainted
  TAINTED,
  GLOBAL_UNTAINTED
};

struct range globalsTainted;
struct range globalsUntainted;

/* Byte-precise memory taint: one 8-bit mask per 8-byte-aligned block (bit i = byte i).
 * memTaintMask marks TAINTED bytes; memUntaintMask marks GLOBAL_UNTAINTED bytes (the
 * plaintext marker used to decrypt). A store updates exactly the bytes it writes, so a
 * 4-byte public store over half of an old secret qword clears those 4 bytes and leaves
 * the other 4 tainted. */
std::map<UINT64, UINT8> memTaintMask;
std::map<UINT64, UINT8> memUntaintMask;
static const UINT64 GRANULE = 8;

static UINT8 blockMask(UINT64 g, UINT64 addr, UINT64 size)
{
  UINT64 lo = addr > g ? addr : g;
  UINT64 hi = (addr + size) < (g + GRANULE) ? (addr + size) : (g + GRANULE);
  UINT8 m = 0;
  for (UINT64 b = lo; b < hi; b++)
    m |= (UINT8)(1u << (b - g));
  return m;
}

static UINT8 maskAt(std::map<UINT64, UINT8> &mp, UINT64 g)
{
  std::map<UINT64, UINT8>::iterator it = mp.find(g);
  return it == mp.end() ? 0 : it->second;
}

static void setMask(std::map<UINT64, UINT8> &mp, UINT64 g, UINT8 m)
{
  if (m)
    mp[g] = m;
  else
    mp.erase(g);
}

static bool anyBytes(std::map<UINT64, UINT8> &mp, UINT64 addr, UINT64 size)
{
  if (size == 0)
    size = 1;
  for (UINT64 g = addr & ~(GRANULE - 1); g < addr + size; g += GRANULE)
    if (maskAt(mp, g) & blockMask(g, addr, size))
      return true;
  return false;
}

// Mark [addr, addr+size) as TAINTED, GLOBAL_UNTAINTED or NOT_SET, byte for byte.
static void setBytes(UINT64 addr, UINT64 size, TaintType t)
{
  if (size == 0)
    size = 1;
  for (UINT64 g = addr & ~(GRANULE - 1); g < addr + size; g += GRANULE)
  {
    UINT8 m = blockMask(g, addr, size);
    UINT8 tm = maskAt(memTaintMask, g), um = maskAt(memUntaintMask, g);
    if (t == TAINTED)
    {
      tm |= m;
      um &= (UINT8)~m;
    }
    else if (t == GLOBAL_UNTAINTED)
    {
      um |= m;
      tm &= (UINT8)~m;
    }
    else
    {
      tm &= (UINT8)~m;
      um &= (UINT8)~m;
    }
    setMask(memTaintMask, g, tm);
    setMask(memUntaintMask, g, um);
  }
}
std::map<UINT64, entry> insnTainted;
std::map<REG, TaintType> regsTainted;
std::map<ADDRINT, ADDRINT> stores;
int deadStores = 0;

INT32 Usage()
{
  cerr << "Ex 3" << endl;
  return -1;
}

/******************************* HELPER FUNCTIONS ****************************************/
void taintInstruction(UINT64 insnAddr, bool arith_tainted, bool mem_tainted, std::string insDis)
{
  if (DEBUG_PIN)
  {
    std::cout << "[taintInst] " << insnAddr << endl;
  }
  // Tags accumulate over executions: an instruction that ever operates on tainted data
  // stays tagged. (Previously a later execution could overwrite the tags with different
  // values, and the last line printed won.) A new line is printed only when tags grow.
  std::map<UINT64, entry>::iterator it_insnTainted = insnTainted.find(insnAddr);
  if (it_insnTainted != insnTainted.end())
  {
    entry &e = it_insnTainted->second;
    if (e.ins_addr != insnAddr)
    {
      std::cerr << "[Abort] Something went wrong " << insDis << std::endl;
    }
    bool arith = e.arith_tainted || arith_tainted;
    bool mem = e.mem_tainted || mem_tainted;
    if (arith == e.arith_tainted && mem == e.mem_tainted)
    {
      return;
    }
    arith_tainted = arith;
    mem_tainted = mem;
  }
  insnTainted[insnAddr] = entry(insnAddr, arith_tainted, mem_tainted);
  std::cerr << insnAddr << "; " << arith_tainted << "; " << mem_tainted << "; " << insDis << std::endl;
}

/**************   Register Taint Helper Functions   ********************/
TaintType getRegTaintType(REG reg)
{
  std::map<REG, TaintType>::iterator it_regsTainted = regsTainted.find(reg);
  if (it_regsTainted != regsTainted.end())
  {
    return regsTainted[reg];
  }
  return NOT_SET;
}

bool checkRegTainted(REG reg)
{
  TaintType taint = getRegTaintType(reg);
  if (taint == TAINTED)
  {
    return true;
  }
  return false;
}

void setRegTaintType(UINT64 insAddr, REG reg, TaintType taint)
{
  string header;

  switch (taint)
  {
  case TAINTED:
    header = "[taintReg] ";
    break;
  case GLOBAL_UNTAINTED:
    header = "[globalUntaint] ";
    break;
  default:
    header = "[notSet] ";
    break;
  }
  if (DEBUG_PIN)
  {
    std::cout << header << "" << REG_StringShort(reg) << " by " << insAddr << endl;
  }

  // SEE: https://docs.microsoft.com/en-us/windows-hardware/drivers/DEBUG_PINger/x64-architecture
  switch (reg)
  {
  case REG_RAX:
  case REG_EAX:
  case REG_AX:
  case REG_AH:
  case REG_AL:
    if (DEBUG_PIN)
    {
      std::cout << header << "RAX by " << insAddr << endl;
    }
    regsTainted[REG_RAX] = taint;
    regsTainted[REG_EAX] = taint;
    regsTainted[REG_AX] = taint;
    regsTainted[REG_AH] = taint;
    regsTainted[REG_AL] = taint;
    break;

  case REG_RBX:
  case REG_EBX:
  case REG_BX:
  case REG_BH:
  case REG_BL:
    if (DEBUG_PIN)
    {
      std::cout << header << "RBX by " << insAddr << endl;
    }
    regsTainted[REG_RBX] = taint;
    regsTainted[REG_EBX] = taint;
    regsTainted[REG_BX] = taint;
    regsTainted[REG_BH] = taint;
    regsTainted[REG_BL] = taint;
    break;

  case REG_RCX:
  case REG_ECX:
  case REG_CX:
  case REG_CH:
  case REG_CL:
    if (DEBUG_PIN)
    {
      std::cout << header << "RCX by " << insAddr << endl;
    }
    regsTainted[REG_RCX] = taint;
    regsTainted[REG_ECX] = taint;
    regsTainted[REG_CX] = taint;
    regsTainted[REG_CH] = taint;
    regsTainted[REG_CL] = taint;
    break;

  case REG_RDX:
  case REG_EDX:
  case REG_DX:
  case REG_DH:
  case REG_DL:
    if (DEBUG_PIN)
    {
      std::cout << header << "RDX by " << insAddr << endl;
    }
    regsTainted[REG_RDX] = taint;
    regsTainted[REG_EDX] = taint;
    regsTainted[REG_DX] = taint;
    regsTainted[REG_DH] = taint;
    regsTainted[REG_DL] = taint;
    break;

  case REG_RDI:
  case REG_EDI:
  case REG_DI:
  // case REG_DIH: --> Throws error
  case REG_DIL:
    if (DEBUG_PIN)
    {
      std::cout << header << "RDI by " << insAddr << endl;
    }
    regsTainted[REG_RDI] = taint;
    regsTainted[REG_EDI] = taint;
    regsTainted[REG_DI] = taint;
    // regsTainted[REG_DIH] = taint;
    regsTainted[REG_DIL] = taint;
    break;

  case REG_RSI:
  case REG_ESI:
  case REG_SI:
  // case REG_SIH:  --> Throws error
  case REG_SIL:
    if (DEBUG_PIN)
    {
      std::cout << header << "RSI by " << insAddr << endl;
    }
    regsTainted[REG_RSI] = taint;
    regsTainted[REG_ESI] = taint;
    regsTainted[REG_SI] = taint;
    // regsTainted[REG_SIH] = taint;
    regsTainted[REG_SIL] = taint;
    break;

  case REG_XMM0:
    regsTainted[REG_XMM0] = taint;
    break;

  case REG_XMM1:
    regsTainted[REG_XMM1] = taint;
    break;

  case REG_XMM2:
    regsTainted[REG_XMM2] = taint;
    break;

  case REG_XMM3:
    regsTainted[REG_XMM3] = taint;
    break;

  case REG_XMM4:
    regsTainted[REG_XMM4] = taint;
    break;

  case REG_XMM5:
    regsTainted[REG_XMM5] = taint;
    break;

  case REG_XMM6:
    regsTainted[REG_XMM6] = taint;
    break;

  case REG_XMM7:
    regsTainted[REG_XMM7] = taint;
    break;

  case REG_XMM8:
    regsTainted[REG_XMM8] = taint;
    break;

  case REG_XMM9:
    regsTainted[REG_XMM9] = taint;
    break;

  case REG_XMM10:
    regsTainted[REG_XMM10] = taint;
    break;

  case REG_XMM11:
    regsTainted[REG_XMM11] = taint;
    break;

  case REG_XMM12:
    regsTainted[REG_XMM12] = taint;
    break;

  case REG_XMM13:
    regsTainted[REG_XMM13] = taint;
    break;

  case REG_XMM14:
    regsTainted[REG_XMM14] = taint;
    break;

  case REG_XMM15:
    regsTainted[REG_XMM15] = taint;
    break;

  case REG_R8:
  case REG_R8D:
  case REG_R8W:
  case REG_R8B:
    if (DEBUG_PIN)
    {
      std::cout << header << "R8 by " << insAddr << endl;
    }
    regsTainted[REG_R8] = taint;
    regsTainted[REG_R8D] = taint;
    regsTainted[REG_R8W] = taint;
    regsTainted[REG_R8B] = taint;
    break;

  case REG_R9:
  case REG_R9D:
  case REG_R9W:
  case REG_R9B:
    if (DEBUG_PIN)
    {
      std::cout << header << "R9 by " << insAddr << endl;
    }
    regsTainted[REG_R9] = taint;
    regsTainted[REG_R9D] = taint;
    regsTainted[REG_R9W] = taint;
    regsTainted[REG_R9B] = taint;
    break;

  case REG_R10:
  case REG_R10D:
  case REG_R10W:
  case REG_R10B:
    if (DEBUG_PIN)
    {
      std::cout << header << "R10 by " << insAddr << endl;
    }
    regsTainted[REG_R10] = taint;
    regsTainted[REG_R10D] = taint;
    regsTainted[REG_R10W] = taint;
    regsTainted[REG_R10B] = taint;
    break;

  case REG_R11:
  case REG_R11D:
  case REG_R11W:
  case REG_R11B:
    if (DEBUG_PIN)
    {
      std::cout << header << "R11 by " << insAddr << endl;
    }
    regsTainted[REG_R11] = taint;
    regsTainted[REG_R11D] = taint;
    regsTainted[REG_R11W] = taint;
    regsTainted[REG_R11B] = taint;
    break;

  case REG_R12:
  case REG_R12D:
  case REG_R12W:
  case REG_R12B:
    if (DEBUG_PIN)
    {
      std::cout << header << "R12 by " << insAddr << endl;
    }
    regsTainted[REG_R12] = taint;
    regsTainted[REG_R12D] = taint;
    regsTainted[REG_R12W] = taint;
    regsTainted[REG_R12B] = taint;
    break;

  case REG_R13:
  case REG_R13D:
  case REG_R13W:
  case REG_R13B:
    if (DEBUG_PIN)
    {
      std::cout << header << "R13 by " << insAddr << endl;
    }
    regsTainted[REG_R13] = taint;
    regsTainted[REG_R13D] = taint;
    regsTainted[REG_R13W] = taint;
    regsTainted[REG_R13B] = taint;
    break;

  case REG_R14:
  case REG_R14D:
  case REG_R14W:
  case REG_R14B:
    if (DEBUG_PIN)
    {
      std::cout << header << "R14 by " << insAddr << endl;
    }
    regsTainted[REG_R14] = taint;
    regsTainted[REG_R14D] = taint;
    regsTainted[REG_R14W] = taint;
    regsTainted[REG_R14B] = taint;
    break;

  case REG_R15:
  case REG_R15D:
  case REG_R15W:
  case REG_R15B:
    if (DEBUG_PIN)
    {
      std::cout << header << "R15 by " << insAddr << endl;
    }
    regsTainted[REG_R15] = taint;
    regsTainted[REG_R15D] = taint;
    regsTainted[REG_R15W] = taint;
    regsTainted[REG_R15B] = taint;
    break;

  case REG_RBP:
  case REG_EBP:
  case REG_BP:
  case REG_BPL:
    if (DEBUG_PIN)
    {
      std::cout << header << "RBP by " << insAddr << endl;
    }
    regsTainted[REG_RBP] = taint;
    regsTainted[REG_EBP] = taint;
    regsTainted[REG_BP] = taint;
    regsTainted[REG_BPL] = taint;
    break;

  case REG_RSP:
  case REG_ESP:
  case REG_SP:
  case REG_SPL:
    if (DEBUG_PIN)
    {
      std::cout << header << "RSP by " << insAddr << endl;
    }
    regsTainted[REG_RSP] = taint;
    regsTainted[REG_ESP] = taint;
    regsTainted[REG_SP] = taint;
    regsTainted[REG_SPL] = taint;
    break;

  // 2022: Keeping comments for history purposes
  // case REG_RDI:     regsTainted.push_front(REG_RDI);
  //     break;
  // case REG_GDI:     regsTainted.push_front(REG_GDI);
  //     break;
  // case REG_RSI:     regsTainted.push_front(REG_RSI);
  //     break;
  // case REG_GSI:     regsTainted.push_front(REG_GSI);
  //     break;
  // case REG_GBP:     regsTainted.push_front(REG_GBP);
  //     break;
  // case REG_STACK_PTR:   regsTainted.push_front(REG_STACK_PTR);
  //     break;
  // case REG_RBX:     regsTainted.push_front(REG_RBX);
  //     break;
  // case REG_GBX:     regsTainted.push_front(REG_GBX);
  //     break;
  // case REG_RDX:     regsTainted.push_front(REG_RDX);
  //     break;
  // case REG_GDX:     regsTainted.push_front(REG_GDX);
  //     break;
  // case REG_RCX:     regsTainted.push_front(REG_RCX);
  //     break;
  // case REG_GCX:     regsTainted.push_front(REG_GCX);
  //     break;
  // case REG_RAX:     regsTainted.push_front(REG_RAX);
  //     break;
  // case REG_GAX:     regsTainted.push_front(REG_GAX);
  //      break;
  case REG_FLAGS:
  case REG_RFLAGS:
    // return false;
    if (DEBUG_PIN)
    {
      std::cout << header << "RFLAGS by " << insAddr << endl;
    }
    regsTainted[REG_FLAGS] = taint;
    regsTainted[REG_RFLAGS] = taint;
    break;
  default:
    if (DEBUG_PIN)
    {
      std::cout << REG_StringShort(reg) << " can't be tainted" << std::endl
                << std::endl;
    }
    break;
  }
}

void taintReg(UINT64 insAddr, REG reg)
{
  setRegTaintType(insAddr, reg, TAINTED);
}

void globalUntaintReg(UINT64 insAddr, REG reg)
{
  setRegTaintType(insAddr, reg, GLOBAL_UNTAINTED);
}

void removeRegTainted(UINT64 insAddr, REG reg)
{
  if (DEBUG_PIN)
  {
    std::cout << "[removeRegTaint] " << REG_StringShort(reg) << " by " << insAddr << endl;
  }

  switch (reg)
  {

  case REG_RAX:
  case REG_EAX:
  case REG_AX:
  case REG_AH:
  case REG_AL:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] RAX by " << insAddr << endl;
    }
    regsTainted.erase(REG_RAX);
    regsTainted.erase(REG_EAX);
    regsTainted.erase(REG_AX);
    regsTainted.erase(REG_AH);
    regsTainted.erase(REG_AL);
    break;

  case REG_RBX:
  case REG_EBX:
  case REG_BX:
  case REG_BH:
  case REG_BL:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] RBX by " << insAddr << endl;
    }
    regsTainted.erase(REG_RBX);
    regsTainted.erase(REG_EBX);
    regsTainted.erase(REG_BX);
    regsTainted.erase(REG_BH);
    regsTainted.erase(REG_BL);
    break;

  case REG_RCX:
  case REG_ECX:
  case REG_CX:
  case REG_CH:
  case REG_CL:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] RCX by " << insAddr << endl;
    }
    regsTainted.erase(REG_RCX);
    regsTainted.erase(REG_ECX);
    regsTainted.erase(REG_CX);
    regsTainted.erase(REG_CH);
    regsTainted.erase(REG_CL);
    break;

  case REG_RDX:
  case REG_EDX:
  case REG_DX:
  case REG_DH:
  case REG_DL:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] RDX by " << insAddr << endl;
    }
    regsTainted.erase(REG_RDX);
    regsTainted.erase(REG_EDX);
    regsTainted.erase(REG_DX);
    regsTainted.erase(REG_DH);
    regsTainted.erase(REG_DL);
    break;

  case REG_RDI:
  case REG_EDI:
  case REG_DI:
  // case REG_DIH: --> Throws error
  case REG_DIL:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] RDI by " << insAddr << endl;
    }
    regsTainted.erase(REG_RDI);
    regsTainted.erase(REG_EDI);
    regsTainted.erase(REG_DI);
    // regsTainted.erase(REG_DIH);
    regsTainted.erase(REG_DIL);
    break;

  case REG_RSI:
  case REG_ESI:
  case REG_SI:
  // case REG_SIH: --> Throws error
  case REG_SIL:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] RSI by " << insAddr << endl;
    }
    regsTainted.erase(REG_RSI);
    regsTainted.erase(REG_ESI);
    regsTainted.erase(REG_SI);
    // regsTainted.erase(REG_SIH);
    regsTainted.erase(REG_SIL);
    break;

  case REG_XMM0:
    regsTainted.erase(REG_XMM0);
    break;

  case REG_XMM1:
    regsTainted.erase(REG_XMM1);
    break;

  case REG_XMM2:
    regsTainted.erase(REG_XMM2);
    break;

  case REG_XMM3:
    regsTainted.erase(REG_XMM3);
    break;

  case REG_XMM4:
    regsTainted.erase(REG_XMM4);
    break;

  case REG_XMM5:
    regsTainted.erase(REG_XMM5);
    break;

  case REG_XMM6:
    regsTainted.erase(REG_XMM6);
    break;

  case REG_XMM7:
    regsTainted.erase(REG_XMM7);
    break;

  case REG_XMM8:
    regsTainted.erase(REG_XMM8);
    break;

  case REG_XMM9:
    regsTainted.erase(REG_XMM9);
    break;

  case REG_XMM10:
    regsTainted.erase(REG_XMM10);
    break;

  case REG_XMM11:
    regsTainted.erase(REG_XMM11);
    break;

  case REG_XMM12:
    regsTainted.erase(REG_XMM12);
    break;

  case REG_XMM13:
    regsTainted.erase(REG_XMM13);
    break;

  case REG_XMM14:
    regsTainted.erase(REG_XMM14);
    break;

  case REG_XMM15:
    regsTainted.erase(REG_XMM15);
    break;

  case REG_R8:
  case REG_R8D:
  case REG_R8W:
  case REG_R8B:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] R8 by " << insAddr << endl;
    }
    regsTainted.erase(REG_R8);
    regsTainted.erase(REG_R8D);
    regsTainted.erase(REG_R8W);
    regsTainted.erase(REG_R8B);
    break;

  case REG_R9:
  case REG_R9D:
  case REG_R9W:
  case REG_R9B:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] R9 by " << insAddr << endl;
    }
    regsTainted.erase(REG_R9);
    regsTainted.erase(REG_R9D);
    regsTainted.erase(REG_R9W);
    regsTainted.erase(REG_R9B);
    break;

  case REG_R10:
  case REG_R10D:
  case REG_R10W:
  case REG_R10B:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] R10 by " << insAddr << endl;
    }
    regsTainted.erase(REG_R10);
    regsTainted.erase(REG_R10D);
    regsTainted.erase(REG_R10W);
    regsTainted.erase(REG_R10B);
    break;

  case REG_R11:
  case REG_R11D:
  case REG_R11W:
  case REG_R11B:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] R11 by " << insAddr << endl;
    }
    regsTainted.erase(REG_R11);
    regsTainted.erase(REG_R11D);
    regsTainted.erase(REG_R11W);
    regsTainted.erase(REG_R11B);
    break;

  case REG_R12:
  case REG_R12D:
  case REG_R12W:
  case REG_R12B:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] R12 by " << insAddr << endl;
    }
    regsTainted.erase(REG_R12);
    regsTainted.erase(REG_R12D);
    regsTainted.erase(REG_R12W);
    regsTainted.erase(REG_R12B);
    break;

  case REG_R13:
  case REG_R13D:
  case REG_R13W:
  case REG_R13B:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] R13 by " << insAddr << endl;
    }
    regsTainted.erase(REG_R13);
    regsTainted.erase(REG_R13D);
    regsTainted.erase(REG_R13W);
    regsTainted.erase(REG_R13B);
    break;

  case REG_R14:
  case REG_R14D:
  case REG_R14W:
  case REG_R14B:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] R14 by " << insAddr << endl;
    }
    regsTainted.erase(REG_R14);
    regsTainted.erase(REG_R14D);
    regsTainted.erase(REG_R14W);
    regsTainted.erase(REG_R14B);
    break;

  case REG_R15:
  case REG_R15D:
  case REG_R15W:
  case REG_R15B:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] R15 by " << insAddr << endl;
    }
    regsTainted.erase(REG_R15);
    regsTainted.erase(REG_R15D);
    regsTainted.erase(REG_R15W);
    regsTainted.erase(REG_R15B);
    break;

  case REG_RBP:
  case REG_EBP:
  case REG_BP:
  case REG_BPL:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] RBP by " << insAddr << endl;
    }
    regsTainted.erase(REG_RBP);
    regsTainted.erase(REG_EBP);
    regsTainted.erase(REG_BP);
    regsTainted.erase(REG_BPL);
    break;

  case REG_RSP:
  case REG_ESP:
  case REG_SP:
  case REG_SPL:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] RSP by " << insAddr << endl;
    }
    regsTainted.erase(REG_RSP);
    regsTainted.erase(REG_ESP);
    regsTainted.erase(REG_SP);
    regsTainted.erase(REG_SPL);
    break;

  // 2022: Keeping comments for history purposes
  // case REG_RDI:     regsTainted.push_front(REG_RDI);
  //     break;
  // case REG_GDI:     regsTainted.push_front(REG_GDI);
  //     break;
  // case REG_RSI:     regsTainted.push_front(REG_RSI);
  //     break;
  // case REG_GSI:     regsTainted.push_front(REG_GSI);
  //     break;
  // case REG_GBP:     regsTainted.push_front(REG_GBP);
  //     break;
  // case REG_STACK_PTR:   regsTainted.push_front(REG_STACK_PTR);
  //     break;
  // case REG_RBX:     regsTainted.push_front(REG_RBX);
  //     break;
  // case REG_GBX:     regsTainted.push_front(REG_GBX);
  //     break;
  // case REG_RDX:     regsTainted.push_front(REG_RDX);
  //     break;
  // case REG_GDX:     regsTainted.push_front(REG_GDX);
  //     break;
  // case REG_RCX:     regsTainted.push_front(REG_RCX);
  //     break;
  // case REG_GCX:     regsTainted.push_front(REG_GCX);
  //     break;
  // case REG_RAX:     regsTainted.push_front(REG_RAX);
  //     break;
  // case REG_GAX:     regsTainted.push_front(REG_GAX);
  //      break;
  case REG_FLAGS:
  case REG_RFLAGS:
    if (DEBUG_PIN)
    {
      std::cout << "[removeRegTaint] RFLAGS by " << insAddr << endl;
    }
    regsTainted.erase(REG_FLAGS);
    regsTainted.erase(REG_RFLAGS);
    break;
  default:
    if (DEBUG_PIN)
    {
      std::cout << REG_StringShort(reg) << " can't be freed" << std::endl
                << std::endl;
    }
    break;
  }
  // std::cout << REG_StringShort(reg) << " is now freed" << std::endl << std::endl;
}
/*****************************************************************************************/

VOID debugPrintFuncName(UINT64 insAddr, string name)
{
  if (DEBUG_PIN)
  {
    cout << "[Func] Inst " << insAddr << " at " << name << endl;
  }
}

/************************** Generic taint propagation ***************************
 * Each instruction is described once, at instrumentation time, from Pin's per-operand
 * information (InsInfo): which registers are read as data, which are written (including
 * implicit ones such as RFLAGS, or RDX for mul/div/cqo), and whether memory is read or
 * written as data. Address registers (base/index) are not data sources: they are
 * checked separately by CheckAddressRegs. At run time, every destination receives the
 * combined taint of all sources.
 *
 * Semantics kept from the original tool:
 *  - a GLOBAL_UNTAINTED source (loaded from the "plaintexts" section, i.e. a decryption
 *    marker) makes the result untainted;
 *  - a MOV-family load from the plaintexts section gives the register GLOBAL_UNTAINTED;
 *  - tags: register-only computation on tainted data -> (arith=1, mem=0); moving tainted
 *    data to/from memory (mov, push, pop) -> (0, 1); computing with a memory operand -> (1, 1).
 *
 * Tag rules (-tag_rules):
 *  consistent (default): also tags two cases the original left untagged: instructions
 *    whose only tainted input is a memory operand (e.g. "add rax, [secret]",
 *    "movzx eax, byte ptr [secret]"), and treats all pure data moves (MOVZX/MOVSX,
 *    SSE/AVX moves, XCHG) like MOV: (0, 1).
 *  legacy: reproduces the original tool's tagging decisions for those cases, for
 *    comparison with earlier simulation results.
 ******************************************************************************/
static void reportViolation(UINT64 insAddr, const std::string *insDis, const char *kind, const std::string &what);

KNOB<std::string> KnobTagRules(KNOB_MODE_WRITEONCE, "pintool", "tag_rules", "consistent",
                               "instruction tagging rules: consistent (default) or legacy");
static bool legacyTags = false;

struct InsInfo
{
  UINT64 addr;
  std::string dis;
  std::vector<REG> src; // registers read as data (incl. RFLAGS, implicit operands)
  std::vector<REG> dst; // registers written (incl. RFLAGS, implicit operands)
  bool memRead;         // reads data from memory
  bool memRead2;        // reads a second memory location (cmps)
  UINT32 readSize;      // bytes per memory read
  UINT32 writeSize;     // bytes per memory write
  bool memWrite;        // writes data to memory
  bool zeroIdiom;       // xor r,r / sub r,r / pxor x,x ...: result is a constant
  bool isXchg;          // swaps its operands
  bool movClass;        // MOV family (the original "mov" handling)
  bool dataXfer;        // pure data movement (see tag rules)
  bool repCond;         // repe/repne cmps/scas: iteration count depends on compared data
};

/* Memory accesses cover every byte they touch: a 16-byte secret store taints both
 * halves, an unaligned load overlapping secret bytes is tainted, and a store changes
 * exactly the bytes it writes (see the byte masks above). */
static bool rangeOverlaps(UINT64 addr, UINT64 size, const range &r)
{
  return addr < r.end && addr + size > r.start;
}

static bool memRangeTainted(UINT64 addr, UINT64 size)
{
  if (size == 0)
    size = 1;
  return rangeOverlaps(addr, size, globalsTainted) || anyBytes(memTaintMask, addr, size);
}

static bool memRangeGlobalUntainted(UINT64 addr, UINT64 size)
{
  if (size == 0)
    size = 1;
  return rangeOverlaps(addr, size, globalsUntainted) || anyBytes(memUntaintMask, addr, size);
}

static TaintType memRangeState(UINT64 addr, UINT64 size)
{
  if (memRangeTainted(addr, size))
    return TAINTED;
  if (memRangeGlobalUntainted(addr, size))
    return GLOBAL_UNTAINTED;
  return NOT_SET;
}

static void setMemRange(UINT64 insAddr, UINT64 addr, UINT64 size, TaintType t)
{
  if (DEBUG_PIN)
  {
    std::cout << "[setMem] " << addr << "+" << size << " = " << (int)t << " by " << insAddr << endl;
  }
  if (t != TAINTED && rangeOverlaps(addr, size, globalsTainted))
  {
    // ciphertext globals stay tainted (as before); clear only bytes outside the section
    for (UINT64 b = addr; b < addr + size; b++)
      if (!(b >= globalsTainted.start && b < globalsTainted.end))
        setBytes(b, 1, t);
    return;
  }
  setBytes(addr, size, t);
}

// YMM registers share taint with their XMM halves (the register tables list XMM only).
static REG canonReg(REG r)
{
  if (REG_valid(r) && r >= REG_YMM_BASE && r <= REG_YMM_LAST)
    return (REG)(REG_XMM_BASE + (r - REG_YMM_BASE));
  return r;
}

// 8- and 16-bit writes leave the rest of the register unchanged (32-bit writes zero the
// upper half): a public value written there must not clear the register's taint.
static bool isMergeWrite(REG r)
{
  return REG_is_gr8(r) || REG_is_gr16(r);
}

// String instructions use rsi/rdi/rcx as pointers and counts, not data.
static bool isStringPointerReg(REG r)
{
  REG f = REG_FullRegName(r);
  return f == REG_RSI || f == REG_RDI || f == REG_RCX;
}

static void setRegState(UINT64 insAddr, REG r, TaintType t)
{
  if (t == TAINTED)
    taintReg(insAddr, r);
  else if (t == GLOBAL_UNTAINTED)
    globalUntaintReg(insAddr, r);
  else
    removeRegTainted(insAddr, r);
}

VOID PropagateTaint(InsInfo *in, ADDRINT readAddr, ADDRINT readAddr2, ADDRINT writeAddr)
{
  UINT64 a = in->addr;
  debugPrintFuncName(a, "PropagateTaint");

  if (in->zeroIdiom)
  {
    for (size_t i = 0; i < in->dst.size(); i++)
      removeRegTainted(a, in->dst[i]);
    return;
  }

  if (in->isXchg)
  {
    // xchg r1, r2  or  xchg r, [m]: swap the taint states.
    if (in->memRead && in->dst.size() >= 1)
    {
      REG r = in->dst[0];
      TaintType tr = getRegTaintType(r), tm = memRangeState(readAddr, in->readSize);
      setRegState(a, r, tm);
      setMemRange(a, writeAddr, in->writeSize, tr);
      // consistent: a data move (0, 1); legacy: the original tool treated it as (1, 1)
      if (tr == TAINTED || tm == TAINTED)
        taintInstruction(a, legacyTags, TRUE, in->dis);
    }
    else if (in->dst.size() >= 2)
    {
      REG r1 = in->dst[0], r2 = in->dst[1];
      TaintType t1 = getRegTaintType(r1), t2 = getRegTaintType(r2);
      setRegState(a, r1, t2);
      setRegState(a, r2, t1);
      if (t1 == TAINTED || t2 == TAINTED)
        taintInstruction(a, TRUE, FALSE, in->dis);
    }
    return;
  }

  bool regT = false, regGU = false;
  for (size_t i = 0; i < in->src.size(); i++)
  {
    TaintType t = getRegTaintType(in->src[i]);
    regT = regT || (t == TAINTED);
    regGU = regGU || (t == GLOBAL_UNTAINTED);
  }
  bool memT = (in->memRead && memRangeTainted(readAddr, in->readSize)) ||
              (in->memRead2 && memRangeTainted(readAddr2, in->readSize));
  bool memGU = (in->memRead && memRangeGlobalUntainted(readAddr, in->readSize)) ||
               (in->memRead2 && memRangeGlobalUntainted(readAddr2, in->readSize));
  bool tainted = !(regGU || memGU) && (regT || memT);

  if (in->repCond && memT)
  {
    reportViolation(a, &in->dis, "Branch", "repeat count depends on tainted memory");
  }

  // Destinations
  for (size_t i = 0; i < in->dst.size(); i++)
  {
    REG r = in->dst[i];
    if (tainted)
      taintReg(a, r);
    else if (in->movClass && memGU)
      globalUntaintReg(a, r); // load of a decryption marker
    else if (isMergeWrite(r))
      continue; // 8/16-bit write: the rest of the register keeps its taint
    else
      removeRegTainted(a, r);
  }
  if (in->memWrite)
    setMemRange(a, writeAddr, in->writeSize, tainted ? TAINTED : NOT_SET);

  // Tags for the simulator
  if (!tainted)
    return;
  bool memData = in->memRead || in->memWrite;
  if (!memData)
  {
    taintInstruction(a, TRUE, FALSE, in->dis); // register-only computation
  }
  else if (in->dataXfer)
  {
    taintInstruction(a, FALSE, TRUE, in->dis); // data movement to/from memory
  }
  else
  {
    if (legacyTags && !regT)
      return; // original tool: memory-only taint left such instructions untagged
    taintInstruction(a, TRUE, memT || in->memWrite, in->dis);
  }
}

// call writes a (public) return address to the stack: clear stale taint in that slot,
// so the matching ret is not reported as a tainted indirect jump.
VOID ClearCallSlot(UINT64 insAddr, ADDRINT writeAddr)
{
  setMemRange(insAddr, writeAddr, sizeof(ADDRINT), NOT_SET);
}

static bool isIgnoredReg(INS ins, UINT32 op, REG r)
{
  if (!REG_valid(r) || r == REG_RIP || r == REG_INST_PTR)
    return true;
  // implicit stack-pointer updates (push, pop, call, ret, leave) are address arithmetic
  if (INS_OperandIsImplicit(ins, op) && (r == REG_RSP || r == REG_STACK_PTR))
    return true;
  return false;
}

static void addUnique(std::vector<REG> &v, REG r)
{
  for (size_t i = 0; i < v.size(); i++)
    if (v[i] == r)
      return;
  v.push_back(r);
}

static InsInfo *describe(INS ins)
{
  InsInfo *in = new InsInfo();
  in->addr = INS_Address(ins);
  in->dis = INS_Disassemble(ins);
  in->memRead = INS_IsMemoryRead(ins);
  in->memRead2 = in->memRead && INS_HasMemoryRead2(ins);
  in->memWrite = INS_IsMemoryWrite(ins);
  in->readSize = in->memRead ? INS_MemoryReadSize(ins) : 0;
  in->writeSize = in->memWrite ? INS_MemoryWriteSize(ins) : 0;
  UINT32 op = INS_Opcode(ins);
  UINT32 cat = INS_Category(ins);

  for (UINT32 i = 0; i < INS_OperandCount(ins); i++)
  {
    if (INS_OperandIsReg(ins, i))
    {
      REG r = INS_OperandReg(ins, i);
      if (isIgnoredReg(ins, i, r))
        continue;
      if (cat == XED_CATEGORY_STRINGOP && INS_OperandIsImplicit(ins, i) && isStringPointerReg(r))
        continue;
      r = canonReg(r);
      if (INS_OperandRead(ins, i))
        addUnique(in->src, r);
      if (INS_OperandWritten(ins, i))
        addUnique(in->dst, r);
    }
    else if (INS_OperandIsAddressGenerator(ins, i))
    {
      // LEA: the address registers are the data being computed
      REG b = INS_OperandMemoryBaseReg(ins, i), x = INS_OperandMemoryIndexReg(ins, i);
      if (!isIgnoredReg(ins, i, b))
        addUnique(in->src, canonReg(b));
      if (!isIgnoredReg(ins, i, x))
        addUnique(in->src, canonReg(x));
    }
  }

  // CMOV keeps its destination when the condition is false: the old value is a source.
  if (cat == XED_CATEGORY_CMOV)
  {
    for (size_t i = 0; i < in->dst.size(); i++)
      if (in->dst[i] != REG_RFLAGS && in->dst[i] != REG_FLAGS)
        addUnique(in->src, in->dst[i]);
  }

  // Zeroing idioms: same register for both explicit sources.
  if ((op == XED_ICLASS_XOR || op == XED_ICLASS_SUB || op == XED_ICLASS_PXOR || op == XED_ICLASS_XORPS ||
       op == XED_ICLASS_XORPD) &&
      INS_OperandCount(ins) >= 2 && INS_OperandIsReg(ins, 0) && INS_OperandIsReg(ins, 1) &&
      INS_OperandReg(ins, 0) == INS_OperandReg(ins, 1))
    in->zeroIdiom = true;
  if (op == XED_ICLASS_VPXOR && INS_OperandCount(ins) >= 3 && INS_OperandIsReg(ins, 1) && INS_OperandIsReg(ins, 2) &&
      INS_OperandReg(ins, 1) == INS_OperandReg(ins, 2))
    in->zeroIdiom = true;

  in->isXchg = (op == XED_ICLASS_XCHG);
  in->movClass = (op >= XED_ICLASS_MOV && op <= XED_ICLASS_MOV_DR);
  bool stackMove = (cat == XED_CATEGORY_PUSH || cat == XED_CATEGORY_POP);
  in->dataXfer = legacyTags ? (in->movClass || stackMove)
                            : (in->movClass || stackMove || cat == XED_CATEGORY_DATAXFER);
  in->repCond = (INS_RepPrefix(ins) || INS_RepnePrefix(ins)) &&
                (cat == XED_CATEGORY_STRINGOP) && (op == XED_ICLASS_CMPSB || op == XED_ICLASS_CMPSW ||
                                                   op == XED_ICLASS_CMPSD || op == XED_ICLASS_CMPSQ ||
                                                   op == XED_ICLASS_SCASB || op == XED_ICLASS_SCASW ||
                                                   op == XED_ICLASS_SCASD || op == XED_ICLASS_SCASQ);
  return in;
}

// [DEBUG_PIN]
VOID CheckInstruction(UINT64 insAddr, std::string insDis, UINT32 category, UINT32 opcount)
{
  if (DEBUG_PIN)
  {
    std::cout << "[Check] " << insAddr << " " << insDis << " Category: " << category << " opcount: " << opcount << endl;
  }
}
VOID CheckWriteMem(UINT64 insAddr, std::string insDis, bool isStackWrite, UINT64 writeAddr)
{
  if (stores.find(writeAddr) != stores.end())
  {
    deadStores += 1;
  }
  else
  {
    stores[writeAddr] = insAddr;
  }
  if (DEBUG_PIN)
  {
    std::cout << "[CheckWriteMem] " << insAddr << " " << insDis << " WriteMem: " << writeAddr << " StackWrite: " << isStackWrite << endl;
  }
}

VOID CheckReadMem(UINT64 insAddr, std::string insDis, bool isStackRead, UINT64 readAddr)
{
  if (stores.find(readAddr) != stores.end())
  {
    stores.erase(readAddr);
  }
  if (DEBUG_PIN)
  {
    std::cout << "[CheckReadMem] " << insAddr << " " << insDis << " ReadMem: " << readAddr << " StackRead: " << isStackRead << endl;
  }
}

/************** Data-obliviousness checks and flag propagation **************
 * A tainted value must never (a) decide control flow or (b) form a memory address.
 * Tainted RFLAGS by itself is fine: it is an encrypted predicate, legitimately consumed
 * by setcc / cmov / adc / sbb. Reports use the "[Abort: <kind>] <addr> <disasm> ..."
 * format that generate-all-metadata.sh parses.
 ****************************************************************************/
static void reportViolation(UINT64 insAddr, const std::string *insDis, const char *kind, const std::string &what)
{
  cerr << "[Abort: " << kind << "] " << insAddr << " " << *insDis << " " << what << endl;
  if (DEBUG_PIN)
  {
    cout << "[Abort: " << kind << "] " << insAddr << " " << *insDis << " " << what << endl;
  }
}

// (b) Registers forming a memory operand's address (base, index) must be untainted.
VOID CheckAddressRegs(UINT64 insAddr, const std::string *insDis, UINT32 base, UINT32 index)
{
  std::string what;
  if (REG_valid((REG)base) && checkRegTainted((REG)base))
    what += REG_StringShort((REG)base) + " ";
  if (REG_valid((REG)index) && checkRegTainted((REG)index))
    what += REG_StringShort((REG)index) + " ";
  if (!what.empty())
    reportViolation(insAddr, insDis, "Address", "address register " + what + "is tainted");
}

// (a) A conditional branch must not read tainted state (RFLAGS, or RCX for jrcxz/loop).
VOID CheckCondBranch(UINT64 insAddr, const std::string *insDis, UINT32 r0, UINT32 r1, UINT32 r2)
{
  UINT32 regs[3] = {r0, r1, r2};
  std::string what;
  for (int i = 0; i < 3; i++)
  {
    REG r = (REG)regs[i];
    if (REG_valid(r) && r != REG_RIP && checkRegTainted(r))
      what += REG_StringShort(r) + " ";
  }
  if (!what.empty())
    reportViolation(insAddr, insDis, "Branch", "branch condition " + what + "is tainted");
}

// (a) An indirect jump/call/ret must not take its target from tainted state.
VOID CheckIndirectTarget(UINT64 insAddr, const std::string *insDis, UINT32 r0, UINT32 r1, BOOL readsMem, ADDRINT readAddr)
{
  UINT32 regs[2] = {r0, r1};
  std::string what;
  for (int i = 0; i < 2; i++)
  {
    REG r = (REG)regs[i];
    if (REG_valid(r) && r != REG_RIP && r != REG_RSP && checkRegTainted(r))
      what += REG_StringShort(r) + " ";
  }
  if (readsMem && memRangeTainted(readAddr, sizeof(ADDRINT)))
    what += "[target in memory] ";
  if (!what.empty())
    reportViolation(insAddr, insDis, "Indirect", "control-flow target " + what + "is tainted");
}

// True when RCX is a repeat count: a rep/repe/repne prefix on a string instruction.
// On SSE instructions the same F2/F3 bytes are mandatory opcode prefixes (movsd, addsd,
// mulsd, movdqu, movq ...), which Pin also reports as rep/repne; RCX plays no role there.
static bool repCountMatters(INS ins)
{
  return (INS_RepPrefix(ins) || INS_RepnePrefix(ins)) && INS_Category(ins) == XED_CATEGORY_STRINGOP;
}

VOID Instruction(INS ins, VOID * /* v: unused */)
{
  // Skip noops/prefetches that might read memory: IARG_MEMORYREAD_EA fails or pin throws weird error
  if (INS_Category(ins) == XED_CATEGORY_WIDENOP || INS_Category(ins) == XED_CATEGORY_NOP ||
      INS_Category(ins) == XED_CATEGORY_PREFETCH)
  {
    return;
  }

  INS_InsertCall(
      ins, IPOINT_BEFORE, (AFUNPTR)CheckInstruction,
      IARG_ADDRINT, INS_Address(ins),
      IARG_PTR, new string(INS_Disassemble(ins)),
      IARG_UINT32, INS_Category(ins),
      IARG_UINT32, INS_OperandCount(ins),
      IARG_END);

  if (INS_IsMemoryWrite(ins))
  {
    INS_InsertCall(
        ins, IPOINT_BEFORE, (AFUNPTR)CheckWriteMem,
        IARG_ADDRINT, INS_Address(ins),
        IARG_PTR, new string(INS_Disassemble(ins)),
        IARG_BOOL, INS_IsStackWrite(ins),
        IARG_MEMORYWRITE_EA,
        IARG_END);
  }
  if (INS_IsMemoryRead(ins))
  {
    INS_InsertCall(
        ins, IPOINT_BEFORE, (AFUNPTR)CheckReadMem,
        IARG_ADDRINT, INS_Address(ins),
        IARG_PTR, new string(INS_Disassemble(ins)),
        IARG_BOOL, INS_IsStackRead(ins),
        IARG_MEMORYREAD_EA,
        IARG_END);
  }

  // [Obliviousness] Address registers of every memory operand must be untainted.
  // Inserted before propagation, so it sees the state before this instruction executes.
  // LEA computes a value without accessing memory: not checked.
  if (INS_Opcode(ins) != XED_ICLASS_LEA)
  {
    for (UINT32 i = 0; i < INS_OperandCount(ins); i++)
    {
      if (!INS_OperandIsMemory(ins, i))
        continue;
      REG base = INS_OperandMemoryBaseReg(ins, i);
      REG index = INS_OperandMemoryIndexReg(ins, i);
      if (REG_valid(base) || REG_valid(index))
      {
        INS_InsertCall(
            ins, IPOINT_BEFORE, (AFUNPTR)CheckAddressRegs,
            IARG_ADDRINT, INS_Address(ins),
            IARG_PTR, new string(INS_Disassemble(ins)),
            IARG_UINT32, canonReg(base),
            IARG_UINT32, canonReg(index),
            IARG_END);
      }
    }
  }

  // [Obliviousness] Control flow must not depend on tainted values.
  if (INS_IsControlFlow(ins))
  {
    if (INS_Category(ins) == XED_CATEGORY_COND_BR)
    {
      INS_InsertCall(
          ins, IPOINT_BEFORE, (AFUNPTR)CheckCondBranch,
          IARG_ADDRINT, INS_Address(ins),
          IARG_PTR, new string(INS_Disassemble(ins)),
          IARG_UINT32, INS_RegR(ins, 0),
          IARG_UINT32, INS_RegR(ins, 1),
          IARG_UINT32, INS_RegR(ins, 2),
          IARG_END);
    }
    if (INS_IsIndirectControlFlow(ins))
    {
      if (INS_IsMemoryRead(ins))
      {
        INS_InsertCall(
            ins, IPOINT_BEFORE, (AFUNPTR)CheckIndirectTarget,
            IARG_ADDRINT, INS_Address(ins),
            IARG_PTR, new string(INS_Disassemble(ins)),
            IARG_UINT32, INS_RegR(ins, 0),
            IARG_UINT32, INS_RegR(ins, 1),
            IARG_BOOL, TRUE,
            IARG_MEMORYREAD_EA,
            IARG_END);
      }
      else
      {
        INS_InsertCall(
            ins, IPOINT_BEFORE, (AFUNPTR)CheckIndirectTarget,
            IARG_ADDRINT, INS_Address(ins),
            IARG_PTR, new string(INS_Disassemble(ins)),
            IARG_UINT32, INS_RegR(ins, 0),
            IARG_UINT32, INS_RegR(ins, 1),
            IARG_BOOL, FALSE,
            IARG_ADDRINT, (ADDRINT)0,
            IARG_END);
      }
    }
    if (INS_IsCall(ins) && INS_IsMemoryWrite(ins))
    {
      INS_InsertCall(
          ins, IPOINT_BEFORE, (AFUNPTR)ClearCallSlot,
          IARG_ADDRINT, INS_Address(ins),
          IARG_MEMORYWRITE_EA,
          IARG_END);
    }
    return;
  }

  // [Obliviousness] A rep prefix makes RCX an iteration count: it must be untainted.
  if (repCountMatters(ins))
  {
    INS_InsertCall(
        ins, IPOINT_BEFORE, (AFUNPTR)CheckCondBranch,
        IARG_ADDRINT, INS_Address(ins),
        IARG_PTR, new string(INS_Disassemble(ins)),
        IARG_UINT32, REG_RCX,
        IARG_UINT32, REG_INVALID(),
        IARG_UINT32, REG_INVALID(),
        IARG_END);
  }

  // [Taint] Propagate from all data sources to all destinations.
  InsInfo *in = describe(ins);
  // Arguments: readAddr, readAddr2, writeAddr (0 where the instruction has none).
  if (in->memRead2 && in->memWrite)
    INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)PropagateTaint, IARG_PTR, in,
                   IARG_MEMORYREAD_EA, IARG_MEMORYREAD2_EA, IARG_MEMORYWRITE_EA, IARG_END);
  else if (in->memRead2)
    INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)PropagateTaint, IARG_PTR, in,
                   IARG_MEMORYREAD_EA, IARG_MEMORYREAD2_EA, IARG_ADDRINT, (ADDRINT)0, IARG_END);
  else if (in->memRead && in->memWrite)
    INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)PropagateTaint, IARG_PTR, in,
                   IARG_MEMORYREAD_EA, IARG_ADDRINT, (ADDRINT)0, IARG_MEMORYWRITE_EA, IARG_END);
  else if (in->memRead)
    INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)PropagateTaint, IARG_PTR, in,
                   IARG_MEMORYREAD_EA, IARG_ADDRINT, (ADDRINT)0, IARG_ADDRINT, (ADDRINT)0, IARG_END);
  else if (in->memWrite)
    INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)PropagateTaint, IARG_PTR, in,
                   IARG_ADDRINT, (ADDRINT)0, IARG_ADDRINT, (ADDRINT)0, IARG_MEMORYWRITE_EA, IARG_END);
  else
    INS_InsertCall(ins, IPOINT_BEFORE, (AFUNPTR)PropagateTaint, IARG_PTR, in,
                   IARG_ADDRINT, (ADDRINT)0, IARG_ADDRINT, (ADDRINT)0, IARG_ADDRINT, (ADDRINT)0, IARG_END);
}

void PrintDeadStores(INT32 /* exitCode: unused */, VOID * /* v: unused */)
{
  std::cout << std::dec << deadStores << " dead stores found!" << endl;
}

int main(int argc, char *argv[])
{

  ifstream input1("elf_location.txt");
  string buf;
  getline(input1, buf);
  globalsTainted.start = std::strtol(buf.c_str(), NULL, 16);
  getline(input1, buf);
  globalsTainted.end = std::strtol(buf.c_str(), NULL, 16);

  std::cout << std::hex;
  std::cerr << std::hex;

  if (DEBUG_PIN)
  {
    UINT64 size = globalsTainted.end - globalsTainted.start;
    std::cout << "------------------------------------------------------------------------------------" << std::endl;
    std::cout << "[INIT]\t\t\t ciphertexts: Bytes tainted from " << std::hex << "0x" << globalsTainted.start << " to 0x" << globalsTainted.start + size << std::endl;
  }

  ifstream input2("plaintext_elf_location.txt");
  getline(input2, buf);
  globalsUntainted.start = std::strtol(buf.c_str(), NULL, 16);
  getline(input2, buf);
  globalsUntainted.end = std::strtol(buf.c_str(), NULL, 16);

  if (DEBUG_PIN)
  {
    UINT64 plainSize = globalsUntainted.end - globalsUntainted.start;
    std::cout << "------------------------------------------------------------------------------------" << std::endl;
    std::cout << "[INIT]\t\t\t plaintexts: Bytes untainted from " << std::hex << "0x" << globalsUntainted.start << " to 0x" << globalsUntainted.start + plainSize << std::endl;
    std::cout << "------------------------------------------------------------------------------------" << std::endl;
  }

  PIN_SetSyntaxIntel();

  if (PIN_Init(argc, argv))
  {
    return Usage();
  }
  if (KnobTagRules.Value() != "consistent" && KnobTagRules.Value() != "legacy")
  {
    cerr << "-tag_rules must be 'consistent' or 'legacy'" << endl;
    return Usage();
  }
  legacyTags = (KnobTagRules.Value() == "legacy");

  INS_AddInstrumentFunction(Instruction, nullptr);
  if (PRINT_DEAD_STORES)
  {
    PIN_AddFiniFunction(PrintDeadStores, 0);
  }
  PIN_StartProgram();

  return 0;
}