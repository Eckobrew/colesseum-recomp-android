#include "core/cpu.h"
#include <stdexcept>
extern "C" int dolrecomp_native_dcflushrange(CPUState*);
static unsigned calls=0;
static uint32_t address=0,length=0;
static bool cache_call(CPUState* cpu,uint32_t op) {
  if(op==PPC_HOST_CALL_CACHE_RANGE) {++calls;address=cpu->external_addr;length=cpu->external_value;return true;}
  return false;
}
int main() {
  auto check=[](bool ok){if(!ok)throw std::runtime_error("cache range regression");};
  CPUState cpu{};cpu.host_call=cache_call;cpu.pc=0x8009B2D0;cpu.lr=0x80123456;
  cpu.external_addr=7;cpu.external_value=9;cpu.external_rid=3;
  cpu.gpr[3]=0x80000000;cpu.gpr[4]=0;
  check(dolrecomp_native_dcflushrange(&cpu)==0 && calls==0 && cpu.gpr[4]==0);
  cpu.gpr[4]=64;
  check(dolrecomp_native_dcflushrange(&cpu)==0 && calls==0 && cpu.gpr[4]==64);
  cpu.gpr[4]=0x80000000;
  check(dolrecomp_native_dcflushrange(&cpu)==0 && calls==1);
  check(address==0x80000000 && length==0x7fffffe0);
  check(uint32_t(cpu.gpr[3])==0xffffffe0 && cpu.gpr[4]==32);
  check(cpu.pc==0x8009B2D0 && cpu.lr==0x80123456); // Final guest dcbf/sc/return still runs.
  check(cpu.external_addr==7 && cpu.external_value==9 && cpu.external_rid==3);
  cpu.gpr[3]=0x80001007;cpu.gpr[4]=256;
  check(dolrecomp_native_dcflushrange(&cpu)==0 && calls==2);
  check(address==0x80001000 && length==256 && cpu.gpr[3]==0x80001100 && cpu.gpr[4]==32);
}
