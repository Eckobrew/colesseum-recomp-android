#include "native_game_menu.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace {
constexpr uint32_t kReserve=0x4000,kItemBase=0x7000,kItems=0x3000;
constexpr uint32_t kMessageKey=0xE0000000,kMessageSystem=0x80478B08;
constexpr uint32_t kMenuSystem=0x80404ACC,kOptionState=0x803A1FC8;
constexpr uint32_t kWait=0x80104694,kTick=0x801028E0,kMenuData=0x802E2DB8,kRetailItems=0x802EF0A8;
constexpr uint32_t item(unsigned index){return kRetailItems+index*28;}
constexpr uint32_t key(unsigned index){return kMessageKey+index;}
}
bool NativeGameMenu::valid(uint32_t a,uint32_t n)const {
  return cpu&&cpu->ram&&(a&0xFE000000u)==0x80000000u&&
    (a&0x1FFFFFFu)<=cpu->ram_size&&n<=cpu->ram_size-(a&0x1FFFFFFu);
}
uint32_t NativeGameMenu::read(uint32_t a,unsigned n)const {
  if(!valid(a,n))return 0;
  uint32_t v=0;for(unsigned i=0;i<n;i++)v=(v<<8)|cpu->ram[(a&0x1FFFFFFu)+i];return v;
}
void NativeGameMenu::write(uint32_t a,uint32_t v,unsigned n) {
  if(!valid(a,n))return;
  for(unsigned i=0;i<n;i++)cpu->ram[(a&0x1FFFFFFu)+n-1-i]=uint8_t(v>>(i*8));
}
bool NativeGameMenu::ret(uint32_t value){cpu->gpr[3]=value;cpu->pc=cpu->lr;--cpu->downcount;return true;}
void NativeGameMenu::text(unsigned slot,const char* value) {
  if(slot<1||slot>16)return;
  uint32_t a=base+0x200+(slot-1)*0x100;
  unsigned i=0;for(;value[i]&&i<120;i++)write(a+i*2,uint8_t(value[i]),2);
  write(a+i*2,0,2);
}
void NativeGameMenu::install() {
  if(installed||!base||!valid(base,kReserve))return;
  const uint32_t system=read(kMessageSystem),head=read(system+8);
  if(!valid(system,0x2C)||!valid(head,0x10))return;
  // Validate retail chain endpoints before touching them. A different game or
  // already modified menu safely keeps its own definitions.
  if(!(read(item(0x525),1)&0x40)||
     !(read(item(0xA8A),1)&0x40))return;
  std::memset(cpu->ram+(base&0x1FFFFFFu),0,kReserve);
  write(base,0xE00,2);write(base+3,0,1);write(base+4,16,2);
  // Alias the game's own 22px font under a reserved ID. The HD text backend
  // recognizes ID 5 and preserves its original glyph shapes for native menus.
  uint32_t fonts=read(system+0x24),count=read(system+4,2),original=0;
  bool alias_id_used=false;
  if(count<=64&&valid(fonts,count*8))for(unsigned i=0;i<count;i++) {
    uint32_t f=fonts+i*8,id=read(f,2);
    if(id==0)original=f;if(id==5)alias_id_used=true;
  }
  if(original&&!alias_id_used) {
    // Retail allocates exactly five font slots. Give the manager an owned
    // copy with one extra slot rather than overwriting a live game font.
    uint32_t expanded=base+0x2200,alias=expanded+count*8;
    for(unsigned i=0;i<count*8;i++)write(expanded+i,read(fonts+i,1),1);
    for(unsigned i=0;i<8;i++)write(alias+i,read(original+i,1),1);
    write(alias,5,2);write(system+0x24,expanded);write(system+4,count+1,2);write(base+3,5,1);
  }
  write(base+8,head);write(head+12,base);write(system+8,base);
  for(unsigned i=1;i<=16;i++){
    write(base+0x10+(i-1)*8,i);write(base+0x14+(i-1)*8,0x200+(i-1)*0x100);
  }
  auto make=[&](unsigned i,unsigned flags,int x,int y,int w,int h,unsigned image,unsigned cursor,unsigned message){
    uint32_t a=base+kItems+i*28;
    write(a,flags,1);write(a+1,255,1);write(a+2,x,2);write(a+4,y,2);
    write(a+6,w,2);write(a+8,h,2);write(a+10,image,2);write(a+12,cursor,2);
    write(a+16,message);write(a+24,kItemBase+i+1,2);
  };
  // Extra text uses the game's existing option panels and bitmap/HD font.
  for(unsigned row=0;row<3;row++) {
    make(2+row*2,0,45,130+row*76,270,24,0,0,key(3+row*2));
    make(3+row*2,row==2?0x40:0,375,130+row*76,220,24,0,0,key(4+row*2));
  }
  make(8,0,95,375,440,28,0,0,key(9));
  make(9,0x40,95,408,440,28,0,0,key(10));
  auto append=[&](unsigned old,unsigned first){write(item(old),read(item(old),1)&~0x40,1);write(item(old)+24,kItemBase+first,2);};
  append(0x525,2);append(0xA8A,8);
  text(1,"Exit game");text(2,"Exit without saving?");
  installed=true;refresh();
  std::printf("native-menu: GC6E01 guest menu extension installed\n");
}
void NativeGameMenu::refresh() {
  if(!installed)return;
  HostSettings s=settings?settings():HostSettings{};
  const char* labels[]={"WIDESCREEN","HD TEXT","MOVIES","VOLUME","TOUCH CONTROLS",
    "TOUCH OPACITY","FRAME RATE","PAUSE ON FOCUS LOSS","EXIT GAME","DONE"};
  const std::string values[]={s.aspect=="auto"?"AUTO":s.aspect,s.hd_text?"ON":"OFF",
    s.stretch_movies?"STRETCH":"ORIGINAL 4:3",std::to_string(s.volume)+"%",
    s.touch_controls==1?"ON":s.touch_controls==2?"OFF":"AUTO",
    std::to_string(int(std::round(s.touch_opacity*100)))+"%",s.frame_rate=="native"?"NATIVE":s.frame_rate=="display"?"DISPLAY":s.frame_rate,
    s.pause_on_focus_loss?"ON":"OFF","",""};
  for(unsigned row=0;row<3;row++) {
    int index=std::min(9,scroll+int(row));
    text(3+row*2,page?labels[index]:(row==2?"MORE SETTINGS":""));
    text(4+row*2,page?values[index].c_str():"");
  }
  std::string count=std::to_string(selected+1)+"/10   Up/Down: scroll";
  text(9,page?count.c_str():"Exit the game.");
  text(10,page?(selected==8?"Save in-game before exiting.":selected==9?"A: finish and return":"L/R or A: change   B: back"):"Save in-game first.");
}
// Run the game's normal message box and Yes/No menu on its own guest thread.
// Only architectural call registers are restored; clocks/interrupts/downcount
// continue advancing while the guest waits for the player's answer.
bool NativeGameMenu::confirm_exit() {
  if(!confirmation) {
    Continuation c{};std::memcpy(c.gpr,cpu->gpr,sizeof c.gpr);std::memcpy(c.fpr,cpu->fpr,sizeof c.fpr);
    std::memcpy(c.ps1,cpu->ps1,sizeof c.ps1);
    c.lr=cpu->lr;c.ctr=cpu->ctr;c.cr=cpu->cr;c.xer=cpu->xer;c.fpscr=cpu->fpscr;c.stack=cpu->gpr[1];
    confirmation=c;
  }
  auto& c=*confirmation;
  switch(c.step++) {
  case 0:cpu->gpr[3]=2;cpu->gpr[4]=key(2);cpu->gpr[5]=1;cpu->gpr[6]=0;cpu->pc=0x80106D3C;break;
  case 1:cpu->gpr[3]=0;cpu->gpr[4]=0x3C;cpu->gpr[5]=0xAA;cpu->gpr[6]=1;cpu->pc=0x8001E074;break;
  case 2:c.accepted=int8_t(cpu->gpr[3])==0;cpu->gpr[3]=1;cpu->pc=0x801069FC;break;
  default:{
    bool accepted=c.accepted;
    std::memcpy(cpu->gpr,c.gpr,sizeof c.gpr);std::memcpy(cpu->fpr,c.fpr,sizeof c.fpr);std::memcpy(cpu->ps1,c.ps1,sizeof c.ps1);
    cpu->lr=c.lr;cpu->ctr=c.ctr;cpu->cr=c.cr;cpu->xer=c.xer;cpu->fpscr=c.fpscr;cpu->pc=kWait;
    confirmation.reset();
    if(accepted&&quit)quit();
    return false;
  }}
  cpu->lr=kWait;return true;
}
bool NativeGameMenu::tick() {
  if(confirmation)return false; // other guest threads keep rendering the modal
  uint32_t active=read(kMenuSystem+4),window=read(kMenuSystem+12);
  for(unsigned n=0;valid(window,0xB4)&&n<64;n++,window=read(window+0x10))if(read(window+4)==active)break;
  if(!valid(window,0xB4)||read(window+4)!=active||read(window+1,1)!=2)return false;
  uint32_t keys=kMenuSystem+0x10,pressed=read(keys+4,2),repeat=read(keys+6,2);
  if(active==0xAA&&read(window+0x95,1)==5) {
    text(9,"Exit the game.");
    if(pressed&0x10){write(keys+4,pressed&~0x10,2);pending_exit=true;pending_menu=active;return false;}
  }
  if(active!=0x7B)return false;
  int row=std::clamp(int(read(kOptionState)),0,2);
  if(release_gate) {
    if(read(keys,2)&0x30){write(keys+4,pressed&~0x30,2);return false;}
    release_gate=false;
  }
  if(page==0) {
    if(row==2&&(pressed&0x10)) {
      page=1;selected=scroll=0;release_gate=true;write(kOptionState,0);
      write(keys+4,pressed&~0x10,2);refresh();
    }
    return false;
  }
  if(pressed&0x20){page=0;release_gate=true;write(kOptionState,2);write(keys+4,pressed&~0x30,2);refresh();return false;}
  if(repeat&2)selected=std::min(9,selected+1);else if(repeat&1)selected=std::max(0,selected-1);
  if(selected<scroll)scroll=selected;
  if(selected>=scroll+3)scroll=selected-2;
  write(kOptionState,selected-scroll);refresh();
  const int direction=(repeat&4)?-1:((repeat&8)||(pressed&0x10))?1:0;
  write(keys+4,pressed&~0x10,2);
  if(selected==8&&(pressed&0x10)){pending_exit=true;pending_menu=active;return false;}
  if(selected==9&&(pressed&0x10)) {
    // Retail's Done row commits its original Sound/Vibration settings too.
    page=0;write(kOptionState,2);write(keys+4,pressed,2);refresh();return false;
  }
  if(!direction||selected>=8)return false;
  HostSettings s=settings?settings():HostSettings{};
  auto cycle=[&](int value,int count){return (value+direction+count)%count;};
  switch(selected+2) {
  case 2:{const char* names[]={"4:3","16:9","auto"};s.aspect=names[cycle(s.aspect=="4:3"?0:s.aspect=="16:9"?1:2,3)];break;}
  case 3:s.hd_text=!s.hd_text;break;
  case 4:s.stretch_movies=!s.stretch_movies;break;
  case 5:s.volume=std::clamp(s.volume+direction*10,0,100);break;
  case 6:s.touch_controls=cycle(s.touch_controls,3);break;
  case 7:s.touch_opacity=std::clamp(s.touch_opacity+direction*.1f,.15f,1.f);break;
  case 8:{const char* rates[]={"native","60","120","display"};int rate=s.frame_rate=="native"?0:s.frame_rate=="60"?1:s.frame_rate=="120"?2:3;s.frame_rate=rates[cycle(rate,4)];break;}
  case 9:s.pause_on_focus_loss=!s.pause_on_focus_loss;break;
  }
  if(apply)apply(s);refresh();return false;
}
bool NativeGameMenu::host_call(CPUState* state,uint32_t entry) {
  cpu=state;
  if(entry==0x8009AFC0) {
    uint32_t hi=cpu->gpr[3];
    if(!base&&hi>=0x81000000&&hi<=0x81800000){base=(hi-kReserve)&~31u;}
    if(base&&hi>base)cpu->gpr[3]=base;
    return false;
  }
  if(!base)return false;
  if(entry==0x8010264C){install();if(cpu->gpr[3]==0x80){page=0;refresh();}return false;}
  if(!installed)return false;
  if(entry==0x8005D934) {
    uint32_t index=cpu->gpr[3];if(index>=kItemBase&&index<kItemBase+10)return ret(base+kItems+(index-kItemBase)*28);
  } else if(entry==kTick)return tick();
  else if(entry==kWait) {
    if(confirmation&&cpu->gpr[1]==confirmation->stack)return confirm_exit();
    // r29 holds the ID whose native windowCheckCursor loop is yielding.
    if(pending_exit&&!confirmation&&cpu->gpr[29]==pending_menu) {
      pending_exit=false;return confirm_exit();
    }
  }
  else if(entry==0x80020618&&page>0)return ret();
  else if(entry==0x80020EA4&&(page>0||(read(kMenuSystem+4)==0xAA&&read(0x8047A360)==5)))return ret();
  else if(entry==0x80108C14) {
    uint32_t sprite=cpu->gpr[4];if(!valid(sprite,0x78))return false;
    unsigned id=read(sprite+6,2);
    if(id==0x517)return ret();
    if(page>0&&((id>=0x51B&&id<=0x525)||(id>=0x517&&id<=0x51A)))return ret();
    if(id>=kItemBase+2&&id<=kItemBase+7&&page==0&&id!=kItemBase+6)return ret();
    if((id==kItemBase+8||id==kItemBase+9)&&!(page>0||(read(kMenuSystem+4)==0xAA&&read(0x8047A360)==5)))return ret();
  }
  return false;
}
