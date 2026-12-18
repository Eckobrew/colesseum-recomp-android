#include "native_game_menu.h"
#include <cassert>
#include <cstring>
#include <vector>
int main() {
  std::vector<uint8_t> ram(24*1024*1024);
  CPUState cpu{};cpu.ram=ram.data();cpu.ram_size=ram.size();cpu.lr=0x80012340;
  auto put=[&](uint32_t a,uint32_t v,unsigned size=4){for(unsigned i=0;i<size;i++)ram[(a&0x1FFFFFF)+size-1-i]=uint8_t(v>>(i*8));};
  auto get=[&](uint32_t a,unsigned size=4){uint32_t v=0;for(unsigned i=0;i<size;i++)v=v*256+ram[(a&0x1FFFFFF)+i];return v;};
  NativeGameMenu menu;HostSettings settings;int changes=0,exits=0;
  menu.settings=[&]{return settings;};menu.apply=[&](const HostSettings& s){settings=s;changes++;};menu.quit=[&]{exits++;};
  assert(!menu.host_call(&cpu,0x8010264C));assert(!menu.reserved_address());
  cpu.gpr[3]=0x81800000;assert(!menu.host_call(&cpu,0x8009AFC0));
  uint32_t base=menu.reserved_address();assert(base==0x817FC000&&cpu.gpr[3]==base);
  cpu.gpr[3]=0x81800000;menu.host_call(&cpu,0x8009AFC0);assert(cpu.gpr[3]==base);
  cpu.gpr[3]=0x81000000;menu.host_call(&cpu,0x8009AFC0);assert(cpu.gpr[3]==0x81000000);
  put(0x80478B08,0x804024E8);put(0x804024F0,0x80600000);put(0x80600003,1,1);
  put(0x804024EC,2,2);put(0x8040250C,0x80600200);
  put(0x80600200,0,2);put(0x80600202,22,1);put(0x80600203,22,1);put(0x80600204,0x80630000);
  put(0x80600208,0xFFFF,2);
  for(unsigned id:{0x917,0x525,0xA8A})put(0x802EF0A8+id*28,0x40,1);
  cpu.gpr[3]=0x80;menu.host_call(&cpu,0x8010264C);
  assert(get(0x804024F0)==base&&get(base+8)==base+0x100&&get(base+0x108)==0x80600000);
  assert(get(base,2)==0xE00&&get(base+0x100,2)==0xE01&&get(base+4,2)==16);
  assert(get(base+0x3000+2*28+16)==0xE0100003);
  assert(get(base+3,1)==0&&get(base+0x103,1)==5&&get(base+0x2200+16,2)==5&&get(base+0x2200+20)==0x80630000);
  assert(get(0x802EF0A8+0x917*28,1)==0x40); // original Quit chain is intact
  cpu.gpr[3]=0x7001;cpu.downcount=100;assert(menu.host_call(&cpu,0x8005D934));
  assert(cpu.gpr[3]==base+0x3000+28&&cpu.pc==cpu.lr&&cpu.downcount==99);
  // Original Options -> More settings -> actual live settings, both directions.
  uint32_t win=0x80610000;put(0x80404AD0,0x7B);put(0x80404AD8,win);put(win+4,0x7B);put(win+1,2,1);
  put(0x803A1FC8,2);put(0x80404AE0,0x10,2);
  assert(!menu.host_call(&cpu,0x801028E0));assert(menu.settings_page()==1);assert(get(0x80404AE0,2)==0);
  put(0x80404AE2,8,2);menu.host_call(&cpu,0x801028E0);assert(settings.aspect=="4:3"&&changes==1);
  put(0x80404AE2,4,2);menu.host_call(&cpu,0x801028E0);assert(settings.aspect=="auto"&&changes==2);
  put(0x80404AE0,0x20,2);put(0x80404AE2,0,2);menu.host_call(&cpu,0x801028E0);assert(menu.settings_page()==0);
  // One list scrolls beyond the three visible native rows; L/R changes values.
  put(0x80404AE0,0x10,2);menu.host_call(&cpu,0x801028E0);put(0x80404AE0,0,2);
  for(int i=0;i<3;i++){put(0x80404AE2,2,2);menu.host_call(&cpu,0x801028E0);}
  assert(get(0x803A1FC8)==2); // selected Volume is the bottom visible row
  put(0x80404AE2,4,2);menu.host_call(&cpu,0x801028E0);assert(settings.volume==90);
  put(0x80404AE2,8,2);menu.host_call(&cpu,0x801028E0);assert(settings.volume==100);
  for(int i=0;i<5;i++){put(0x80404AE2,2,2);menu.host_call(&cpu,0x801028E0);}
  uint32_t done=base+0x200+6*0x100;
  assert(get(done,2)=='D'&&get(done+2,2)=='O'); // final row is Done, not a page switch
  put(0x80404AE2,0,2);put(0x80404AE0,0x10,2);menu.host_call(&cpu,0x801028E0);
  assert(menu.settings_page()==0&&get(0x803A1FC8)==2&&get(0x80404AE0,2)==0x10);
  // Exit is intercepted without closing the underlying native window.
  put(win+4,0xAA);put(0x80404AD0,0xAA);put(win+0x95,5,1);put(0x80404AE0,0x10,2);
  menu.host_call(&cpu,0x801028E0);assert(!exits);assert(get(0x80404AE0,2)==0);
  cpu.gpr[1]=0x807FFF00;cpu.gpr[29]=0xAA;cpu.gpr[12]=123;cpu.cr=0x12345678;cpu.timebase=12;
  assert(menu.host_call(&cpu,0x80104694));assert(cpu.pc==0x80106D3C&&cpu.gpr[4]==0xE0000002);
  cpu.gpr[1]-=0x80;assert(!menu.host_call(&cpu,0x80104694));cpu.gpr[1]+=0x80;
  assert(menu.host_call(&cpu,0x80104694));assert(cpu.pc==0x8001E074&&cpu.gpr[6]==1);
  cpu.gpr[3]=1;assert(menu.host_call(&cpu,0x80104694));assert(cpu.pc==0x801069FC);
  cpu.gpr[12]=999;cpu.cr=0;cpu.timebase=50;
  assert(!menu.host_call(&cpu,0x80104694));assert(!exits&&cpu.gpr[12]==123&&cpu.cr==0x12345678&&cpu.timebase==50);
  // A fresh confirmation accepts Yes; an unconfirmed request never exits.
  put(0x80404AE0,0x10,2);menu.host_call(&cpu,0x801028E0);
  assert(menu.host_call(&cpu,0x80104694));assert(menu.host_call(&cpu,0x80104694));
  cpu.gpr[3]=0;assert(menu.host_call(&cpu,0x80104694));assert(!menu.host_call(&cpu,0x80104694));assert(exits==1);
  // Reopening options resets the page without relinking the message bank.
  cpu.gpr[3]=0x80;menu.host_call(&cpu,0x8010264C);assert(get(base+8)==base+0x100&&get(base+0x108)==0x80600000);
  // Both field layouts preserve gameplay actions and end in SETTINGS/CLOSE/EXIT.
  for(unsigned id:{0xDB2,0x12AB}){put(0x802EF0A8+id*28,0xC0,1);put(0x802EF0A8+id*28+4,id==0xDB2?224:181,2);}
  cpu.gpr[3]=0x41;menu.host_call(&cpu,0x8010264C);
  assert(get(0x802EF0A8+0xDB2*28+16)==0xE000000D);
  assert(get(0x802EF0A8+0xDB2*28+24,2)==0x700A);
  assert(get(base+0x3000+11*28+16)==0xE000000B);
  assert(get(base+0x3000+13*28+16)==0xE000000C);
  assert(get(0x802EF0A8+0x12AB*28+16)==0xE000000D);
  assert(get(base+0x3000+15*28+16)==0xE000000B);
  assert(get(base+0x3000+17*28+16)==0xE000000C);
  assert(get(base+0x3000+17*28,1)==0xC0);
  auto field_press=[&](unsigned id,unsigned choice){
    put(win+4,id);put(0x80404AD0,id);put(win+0x94,0,1);put(win+0x95,choice,1);
    put(0x80404ADC,0,2);put(0x80404AE0,0,2);menu.host_call(&cpu,0x801028E0);
    put(0x80404AE0,0x10,2);menu.host_call(&cpu,0x801028E0);cpu.gpr[29]=id;
  };
  auto advance=[&](uint32_t target){assert(menu.host_call(&cpu,0x80104694));assert(cpu.pc==target);};
  auto save_call=[&](uint32_t target){advance(0x8006A76C);cpu.gpr[3]=0;advance(target);};
  // A disabled/missing save destination must not become a false success.
  field_press(0x41,5);advance(0x80106D3C);advance(0x8001E074);cpu.gpr[3]=0;
  advance(0x801069FC);advance(0x8006A76C);cpu.gpr[3]=1;
  assert(!menu.host_call(&cpu,0x80104694));assert(exits==1);
  // Save failure must not exit. Native save returns a positive success flag.
  field_press(0x41,5);advance(0x80106D3C);assert(cpu.gpr[4]==0xE000000E);
  advance(0x8001E074);cpu.gpr[3]=0;advance(0x801069FC);save_call(0x801C766C);
  cpu.gpr[3]=0;assert(!menu.host_call(&cpu,0x80104694));assert(exits==1);
  // Successful save exits only after its native routine has returned.
  field_press(0x41,5);advance(0x80106D3C);advance(0x8001E074);cpu.gpr[3]=0;
  advance(0x801069FC);save_call(0x801C766C);assert(exits==1);
  cpu.gpr[3]=1;assert(!menu.host_call(&cpu,0x80104694));assert(exits==2);
  // No -> discard prompt; No or B in that prompt stays in the game.
  for(int answer:{1,-1,0}) {
    field_press(0x41,5);advance(0x80106D3C);advance(0x8001E074);cpu.gpr[3]=1;
    advance(0x801069FC);advance(0x80106D3C);assert(cpu.gpr[4]==0xE000000F);
    advance(0x8001E074);cpu.gpr[3]=answer;advance(0x801069FC);
    assert(!menu.host_call(&cpu,0x80104694));assert(exits==(answer==0?3:2));
  }
  field_press(0x41,5);advance(0x80106D3C);advance(0x8001E074);cpu.gpr[3]=uint32_t(-1);
  advance(0x801069FC);assert(!menu.host_call(&cpu,0x80104694));assert(exits==3);
  // Restricted field variant uses the game's suspend/capture save routine.
  field_press(0x109,4);advance(0x80106D3C);advance(0x8001E074);cpu.gpr[3]=0;
  advance(0x801069FC);save_call(0x800889E4);assert(cpu.gpr[3]==1);
  cpu.gpr[3]=uint32_t(-1);assert(!menu.host_call(&cpu,0x80104694));assert(exits==3);
  field_press(0x41,4);assert(get(0x80404AE0,2)==0x10); // Close is untouched
  field_press(0x109,4);advance(0x80106D3C);advance(0x8001E074);cpu.gpr[3]=0;
  advance(0x801069FC);save_call(0x800889E4);cpu.gpr[3]=0;
  assert(!menu.host_call(&cpu,0x80104694));assert(exits==4);
  cpu.gpr[3]=0x700;cpu.gpr[4]=100;cpu.gpr[5]=70;assert(menu.host_call(&cpu,0x8005D9AC));
  cpu.gpr[3]=0x700;cpu.gpr[4]=base+0x2104;cpu.gpr[5]=base+0x2106;
  assert(menu.host_call(&cpu,0x8005D95C));assert(get(base+0x2104,2)==100&&get(base+0x2106,2)==70);
  // Native field settings passes its ninth ABI argument and restores the stack.
  put(cpu.gpr[1]+8,0x12345678);field_press(0x41,3);advance(0x801026A4);
  assert(cpu.gpr[3]==0x700&&cpu.gpr[10]==base+0x2400&&get(cpu.gpr[1]+8)==9);
  assert(get(base+0x200,2)=='W'&&get(base+0x202,2)=='I'&&get(base+0x204,2)=='D');
  assert(get(base+0xA00,2)=='D'&&get(base+0xA02,2)=='O'&&get(base+0xA04,2)=='N');
  advance(0x80102868);advance(0x801045A8);
  put(win+4,0x700);put(0x80404AD0,0x700);put(win+0x95,0,1);put(0x80404AE0,0,2);
  menu.host_call(&cpu,0x801028E0);std::string old_aspect=settings.aspect;
  put(0x80404AE0,0x10,2);menu.host_call(&cpu,0x801028E0);
  assert(settings.aspect!=old_aspect&&get(0x80404AE0,2)==0);
  advance(0x80102568);
  assert(!menu.host_call(&cpu,0x80104694));assert(get(cpu.gpr[1]+8)==0x12345678);

  // Capitalized menu labels/values use the regular native text bank.
  auto read_text=[&](unsigned slot){std::string value;uint32_t a=base+0x200+(slot-1)*0x100;for(unsigned i=0;i<120&&get(a+i*2,2);i++)value+=char(get(a+i*2,2));return value;};
  assert(read_text(11)=="CLOSE"&&read_text(12)=="EXIT"&&read_text(13)=="SETTINGS");
  // Animation calls execute native pop-out/retract sequences and then resume
  // the original controller with its registers intact. Original rows still use
  // the original controller; custom rows animate in both field-menu variants.
  auto animation_call=[&](unsigned row,unsigned sequence){
    assert(menu.host_call(&cpu,0x8000D3AC));assert(cpu.pc==0x801081F8);
    assert(cpu.gpr[3]==win&&cpu.gpr[4]==row&&cpu.gpr[5]==sequence&&cpu.lr==0x8000D3AC);
  };
  for(unsigned id:{0x41,0x109}) {
    unsigned close=id==0x41?4:3,first=id==0x41?0x700B:0x700F;
    put(win+4,id);put(win+1,2,1);put(win+2,1,1);put(win+0x95,close,1);put(win+0x97,0,1);
    cpu.gpr[3]=win;cpu.gpr[12]=123;cpu.lr=0x80102000;
    animation_call(first,0x10);
    cpu.gpr[1]-=0x40;assert(!menu.host_call(&cpu,0x8000D3AC));cpu.gpr[1]+=0x40;
    cpu.gpr[12]=999;assert(!menu.host_call(&cpu,0x8000D3AC));
    assert(cpu.gpr[3]==win&&cpu.gpr[12]==123&&cpu.lr==0x80102000);
    put(win+0x95,close+1,1);put(win+0x97,close,1);
    animation_call(first+2,0x10);animation_call(first,0x15);
    assert(!menu.host_call(&cpu,0x8000D3AC));
    put(win+0x95,0,1);put(win+0x97,close+1,1);
    animation_call(first+2,0x15);assert(!menu.host_call(&cpu,0x8000D3AC));
    put(win+0x95,close,1);put(win+0x97,close,1); // no restart on a stationary row
    assert(!menu.host_call(&cpu,0x8000D3AC));
    put(win+1,0,1);put(win+2,0,1); // restoring a cursor directly on CLOSE animates too
    animation_call(first,0x10);assert(!menu.host_call(&cpu,0x8000D3AC));
    put(win+1,3,1);assert(!menu.host_call(&cpu,0x8000D3AC));
  }

}
