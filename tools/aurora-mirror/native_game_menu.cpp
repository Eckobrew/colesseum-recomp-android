#include "native_game_menu.h"
#include <algorithm>
#include <cmath>
#include <cctype>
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
constexpr uint32_t label_key(unsigned index){return 0xE0100000u+index;}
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
    write(alias,5,2);write(system+0x24,expanded);write(system+4,count+1,2);write(base+0x103,5,1);
  }
  // Body/help/typed dialog text uses the regular game font. Only option
  // labels and values use the separate styled bank; a typed prompt cannot
  // change weight midway through its reveal.
  write(base+0x100,0xE01,2);write(base+0x104,16,2);
  write(base+8,base+0x100);write(base+0x108,head);write(base+0x10C,base);
  write(head+12,base+0x100);write(system+8,base);
  for(unsigned i=1;i<=16;i++) {
    write(base+0x10+(i-1)*8,i);write(base+0x14+(i-1)*8,0x200+(i-1)*0x100);
    write(base+0x110+(i-1)*8,i);write(base+0x114+(i-1)*8,0x100+(i-1)*0x100);
  }
  auto make=[&](unsigned i,unsigned flags,int x,int y,int w,int h,unsigned image,unsigned cursor,unsigned message){
    uint32_t a=base+kItems+i*28;
    write(a,flags,1);write(a+1,255,1);write(a+2,x,2);write(a+4,y,2);
    write(a+6,w,2);write(a+8,h,2);write(a+10,image,2);write(a+12,cursor,2);
    write(a+16,message);write(a+24,kItemBase+i+1,2);
  };
  // Extra text uses the game's existing option panels and bitmap/HD font.
  for(unsigned row=0;row<3;row++) {
    make(2+row*2,0,45,130+row*76,270,24,0,0,label_key(3+row*2));
    make(3+row*2,row==2?0x40:0,375,130+row*76,220,24,0,0,label_key(4+row*2));
  }
  make(8,0,95,375,440,28,0,0,key(9));
  make(9,0x40,95,408,440,28,0,0,key(10));
  auto append=[&](unsigned old,unsigned first){write(item(old),read(item(old),1)&~0x40,1);write(item(old)+24,kItemBase+first,2);};
  append(0x525,2);append(0xA8A,8);
  text(1,"Exit game");text(2,"Exit without saving?");
  installed=true;refresh();
  std::printf("native-menu: GC6E01 guest menu extension installed\n");
}
// Reuse the old final row for Settings; the appended Close still returns
// through the retail catch-all close action. Pokémon/P*DA/Items keep their indices.
// Each appended row uses the field menu's own background and text callback.
void NativeGameMenu::install_field() {
  if(field_installed)return;
  if(!(read(item(0xDB2),1)&0x40)||!(read(item(0x12AB),1)&0x40))return;
  auto clone=[&](uint32_t to,uint32_t from){for(unsigned i=0;i<28;i++)write(to+i,read(from+i,1),1);};
  for(unsigned variant=0;variant<2;variant++) {
    unsigned last=variant?0x12AB:0xDB2,bottom=variant?0x12A6:0x61,middle=variant?0x12A7:0x62;
    unsigned first=10+variant*4;
    const int y=int16_t(read(item(last)+4,2));
    write(item(last)+16,key(13)); // Settings uses the original row animation
    write(item(last),read(item(last),1)&~0x40,1);write(item(last)+24,kItemBase+first,2);
    write(item(bottom)+4,y+86,2);
    for(unsigned row=0;row<2;row++) {
      uint32_t bg=base+kItems+(first+row*2)*28,choice=bg+28;
      clone(bg,item(middle));write(bg+4,y+row*43,2);write(bg,0,1);
      write(bg+24,kItemBase+first+row*2+1,2);
      clone(choice,item(last));write(choice+4,y+(row+1)*43,2);
      write(choice,row?0xC0:0x80,1);write(choice+16,key(row?12:11));
      write(choice+24,kItemBase+first+row*2+2,2);
    }
  }
  // A generic native selector has the field-style frame and native cursor.
  clone(base+0x2800,kMenuData+0xE7*28);write(base+0x2802,9,1);
  text(11,"CLOSE");text(12,"EXIT");text(13,"SETTINGS");
  text(14,"Would you like to save first?");text(15,"Exit without saving?");
  field_installed=true;
}
void NativeGameMenu::refresh_field() {
  HostSettings s=settings?settings():HostSettings{};
  const std::string rows[]={"Widescreen: "+s.aspect,std::string("HD text: ")+(s.hd_text?"On":"Off"),
    std::string("Movies: ")+(s.stretch_movies?"Stretch":"Original 4:3"),"Volume: "+std::to_string(s.volume)+"%",
    std::string("Touch controls: ")+(s.touch_controls==1?"On":s.touch_controls==2?"Off":"Auto"),
    "Touch opacity: "+std::to_string(int(std::round(s.touch_opacity*100)))+"%","Frame rate: "+s.frame_rate,
    std::string("Pause on focus loss: ")+(s.pause_on_focus_loss?"On":"Off"),"Done"};
  for(unsigned i=0;i<9;i++) {
    std::string label=rows[i];
    std::transform(label.begin(),label.end(),label.begin(),[](unsigned char c){return char(std::toupper(c));});
    text(i+1,label.c_str());write(base+0x2400+i*4,key(i+1));
  }
}
void NativeGameMenu::refresh() {
  if(!installed)return;
  HostSettings s=settings?settings():HostSettings{};
  const char* labels[]={"WIDESCREEN","HD TEXT","MOVIES","VOLUME","TOUCH CONTROLS",
    "TOUCH OPACITY","FRAME RATE","PAUSE ON FOCUS LOSS","DONE"};
  const std::string values[]={s.aspect=="auto"?"AUTO":s.aspect,s.hd_text?"ON":"OFF",
    s.stretch_movies?"STRETCH":"ORIGINAL 4:3",std::to_string(s.volume)+"%",
    s.touch_controls==1?"ON":s.touch_controls==2?"OFF":"AUTO",
    std::to_string(int(std::round(s.touch_opacity*100)))+"%",s.frame_rate=="native"?"NATIVE":s.frame_rate=="display"?"DISPLAY":s.frame_rate,
    s.pause_on_focus_loss?"ON":"OFF",""};
  for(unsigned row=0;row<3;row++) {
    int index=std::min(8,scroll+int(row));
    text(3+row*2,page?labels[index]:(row==2?"MORE SETTINGS":""));
    text(4+row*2,page?values[index].c_str():"");
  }
  std::string count=std::to_string(selected+1)+"/9   Up/Down: scroll";
  text(9,page?count.c_str():"Exit the game.");
  text(10,page?(selected==8?"A: finish and return":"L/R or A: change   B: back"):"Save in-game first.");
}
// Run the game's normal message box and Yes/No menu on its own guest thread.
// Only architectural call registers are restored; clocks/interrupts/downcount
// continue advancing while the guest waits for the player's answer.
bool NativeGameMenu::confirm_exit() {
  if(!confirmation) {
    Continuation c{};std::memcpy(c.gpr,cpu->gpr,sizeof c.gpr);std::memcpy(c.fpr,cpu->fpr,sizeof c.fpr);
    std::memcpy(c.ps1,cpu->ps1,sizeof c.ps1);
    c.lr=cpu->lr;c.ctr=cpu->ctr;c.cr=cpu->cr;c.xer=cpu->xer;c.fpscr=cpu->fpscr;c.stack=cpu->gpr[1];
    c.kind=pending_kind;c.stack_arg=read(c.stack+8);confirmation=c;
  }
  auto& c=*confirmation;
  auto call=[&](uint32_t address){cpu->pc=address;cpu->lr=kWait;return true;};
  auto message=[&](unsigned slot){cpu->gpr[3]=2;cpu->gpr[4]=key(slot);cpu->gpr[5]=1;cpu->gpr[6]=0;return call(0x80106D3C);};
  auto yesno=[&]{cpu->gpr[3]=0;cpu->gpr[4]=60;cpu->gpr[5]=170;cpu->gpr[6]=1;return call(0x8001E074);};
  auto close=[&]{cpu->gpr[3]=1;return call(0x801069FC);};
  auto finish=[&]{
    bool accepted=c.accepted;write(c.stack+8,c.stack_arg);
    std::memcpy(cpu->gpr,c.gpr,sizeof c.gpr);std::memcpy(cpu->fpr,c.fpr,sizeof c.fpr);std::memcpy(cpu->ps1,c.ps1,sizeof c.ps1);
    cpu->lr=c.lr;cpu->ctr=c.ctr;cpu->cr=c.cr;cpu->xer=c.xer;cpu->fpscr=c.fpscr;cpu->pc=kWait;
    confirmation.reset();text(2,"Exit without saving?");refresh();release_gate=true;
    if(accepted&&quit)quit();return false;
  };
  if(c.kind==Modal::Settings) {
    switch(c.step++) {
    case 0:refresh_field();write(base+0x2100,0);cpu->gpr[3]=0x700;cpu->gpr[4]=pending_menu;
      cpu->gpr[5]=base+0x2100;cpu->gpr[6]=0;cpu->gpr[7]=0;cpu->gpr[8]=3;cpu->gpr[9]=1;
      cpu->gpr[10]=base+0x2400;write(c.stack+8,9);return call(0x801026A4);
    case 1:cpu->gpr[3]=0x700;cpu->gpr[4]=100;cpu->gpr[5]=70;return call(0x80102868);
    case 2:cpu->gpr[3]=0x700;cpu->gpr[4]=1;return call(0x801045A8);
    case 3:cpu->gpr[3]=0x700;cpu->gpr[4]=0;cpu->gpr[5]=1;return call(0x80102568);
    default:return finish();
    }
  }
  if(c.kind==Modal::TitleExit) {
    switch(c.step++) {
    case 0:return message(2);
    case 1:return yesno();
    case 2:c.accepted=int8_t(cpu->gpr[3])==0;return close();
    default:return finish();
    }
  }
  switch(c.step++) {
  case 0:return message(14);
  case 1:return yesno();
  case 2:c.answer=int8_t(cpu->gpr[3]);return close();
  case 3:
    if(c.answer==0){c.step=8;return call(0x8006A76C);} // native story save; 1 means success
    if(c.answer!=1)return finish(); // B/cancel never means No
    c.step=5;return message(15);
  case 8:
    // Restricted saves report success without writing when saving is disabled.
    // Check that condition before accepting either native save routine's result.
    if(cpu->gpr[3]!=0)return finish();
    c.step=4;cpu->gpr[3]=pending_menu==0x109?1:0;
    return call(pending_menu==0x109?0x800889E4:0x801C766C);
  case 4:c.accepted=pending_menu==0x109?cpu->gpr[3]==0:cpu->gpr[3]==1;return finish(); // failed/cancelled save stays in game
  case 5:return yesno();
  case 6:c.accepted=int8_t(cpu->gpr[3])==0;return close();
  default:return finish();
  }
}
// The retail controller only knows the original rows. Schedule the same
// native pop-out (0x10) and retract (0x15) sequences for the appended rows,
// then resume that controller so its original rows/window transitions run.
bool NativeGameMenu::animate_field() {
  constexpr uint32_t entry=0x8000D3AC;
  if(animation&&cpu->gpr[1]!=animation->saved.stack)return false;
  if(!animation) {
    uint32_t window=cpu->gpr[3];
    if(!field_installed||!valid(window,0xB4))return false;
    unsigned id=read(window+4),phase=read(window+1,1),current=read(window+0x95,1),previous=read(window+0x97,1);
    if(id!=0x41&&id!=0x109)return false;
    bool opening=phase==0&&!read(window+2,1),changed=phase==2&&current!=previous;
    if(!opening&&!changed)return false;
    Animation a{};a.window=window;
    unsigned first_new=id==0x41?4:3,first_item=id==0x41?11:15;
    auto add=[&](unsigned index,unsigned sequence){
      if(index<first_new||index>first_new+1)return;
      a.items[a.count]=kItemBase+first_item+(index-first_new)*2;
      a.sequences[a.count++]=sequence;
    };
    add(current,0x10);if(changed)add(previous,0x15);
    if(!a.count)return false;
    auto& c=a.saved;std::memcpy(c.gpr,cpu->gpr,sizeof c.gpr);std::memcpy(c.fpr,cpu->fpr,sizeof c.fpr);
    std::memcpy(c.ps1,cpu->ps1,sizeof c.ps1);c.lr=cpu->lr;c.ctr=cpu->ctr;c.cr=cpu->cr;
    c.xer=cpu->xer;c.fpscr=cpu->fpscr;c.stack=cpu->gpr[1];animation=a;
  }
  auto& a=*animation;
  if(a.next<a.count) {
    cpu->gpr[3]=a.window;cpu->gpr[4]=a.items[a.next];cpu->gpr[5]=a.sequences[a.next++];
    cpu->lr=entry;cpu->pc=0x801081F8;return true;
  }
  auto& c=a.saved;std::memcpy(cpu->gpr,c.gpr,sizeof c.gpr);std::memcpy(cpu->fpr,c.fpr,sizeof c.fpr);
  std::memcpy(cpu->ps1,c.ps1,sizeof c.ps1);cpu->lr=c.lr;cpu->ctr=c.ctr;cpu->cr=c.cr;
  cpu->xer=c.xer;cpu->fpscr=c.fpscr;cpu->pc=entry;animation.reset();return false;
}
bool NativeGameMenu::tick() {
  if(confirmation&&confirmation->kind!=Modal::Settings)return false; // modal guest threads keep rendering
  uint32_t active=read(kMenuSystem+4),window=read(kMenuSystem+12);
  for(unsigned n=0;valid(window,0xB4)&&n<64;n++,window=read(window+0x10))if(read(window+4)==active)break;
  if(!valid(window,0xB4)||read(window+4)!=active||read(window+1,1)!=2)return false;
  uint32_t keys=kMenuSystem+0x10,pressed=read(keys+4,2),repeat=read(keys+6,2);
  if(active==0x700&&confirmation&&confirmation->kind==Modal::Settings) {
    if(release_gate){if(read(keys,2)&0x30){write(keys+4,pressed&~0x30,2);return false;}release_gate=false;}
    int index=std::clamp(int(read(window+0x94,1)+read(window+0x95,1)),0,8);
    int direction=(repeat&4)?-1:((repeat&8)||(pressed&0x10))?1:0;
    if(index<8&&direction){change_setting(index,direction);refresh_field();write(keys+4,pressed&~0x10,2);}
    return false;
  }
  if(field_installed&&(active==0x41||active==0x109)) {
    if(release_gate){if(read(keys,2)&0x30){write(keys+4,pressed&~0x30,2);return false;}release_gate=false;}
    unsigned choice=read(window+0x94,1)+read(window+0x95,1),settings_index=active==0x41?3:2,exit_index=settings_index+2;
    if((choice==settings_index||choice==exit_index)&&(pressed&0x10)) {
      write(keys+4,pressed&~0x10,2);pending_exit=true;pending_menu=active;
      pending_kind=choice==exit_index?Modal::FieldExit:Modal::Settings;release_gate=true;
    }
    return false;
  }
  if(active==0xAA&&read(window+0x95,1)==5) {
    text(9,"Exit the game.");
    if(pressed&0x10){write(keys+4,pressed&~0x10,2);pending_exit=true;pending_menu=active;pending_kind=Modal::TitleExit;return false;}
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
  if(repeat&2)selected=std::min(8,selected+1);else if(repeat&1)selected=std::max(0,selected-1);
  if(selected<scroll)scroll=selected;
  if(selected>=scroll+3)scroll=selected-2;
  write(kOptionState,selected-scroll);refresh();
  const int direction=(repeat&4)?-1:((repeat&8)||(pressed&0x10))?1:0;
  write(keys+4,pressed&~0x10,2);
  if(selected==8&&(pressed&0x10)) {
    // Retail's Done row commits its original Sound/Vibration settings too.
    page=0;write(kOptionState,2);write(keys+4,pressed,2);refresh();return false;
  }
  if(!direction||selected>=8)return false;
  change_setting(selected,direction);refresh();return false;
}
void NativeGameMenu::change_setting(int index,int direction) {
  HostSettings s=settings?settings():HostSettings{};
  auto cycle=[&](int value,int count){return (value+direction+count)%count;};
  switch(index+2) {
  case 2:{const char* names[]={"4:3","16:9","auto"};s.aspect=names[cycle(s.aspect=="4:3"?0:s.aspect=="16:9"?1:2,3)];break;}
  case 3:s.hd_text=!s.hd_text;break;
  case 4:s.stretch_movies=!s.stretch_movies;break;
  case 5:s.volume=std::clamp(s.volume+direction*10,0,100);break;
  case 6:s.touch_controls=cycle(s.touch_controls,3);break;
  case 7:s.touch_opacity=std::clamp(s.touch_opacity+direction*.1f,.15f,1.f);break;
  case 8:{const char* rates[]={"native","60","120","display"};int rate=s.frame_rate=="native"?0:s.frame_rate=="60"?1:s.frame_rate=="120"?2:3;s.frame_rate=rates[cycle(rate,4)];break;}
  case 9:s.pause_on_focus_loss=!s.pause_on_focus_loss;break;
  }
  if(apply)apply(s);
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
  if(entry==0x8010264C){install();if(installed&&(cpu->gpr[3]==0x41||cpu->gpr[3]==0x109))install_field();if(cpu->gpr[3]==0x80){page=0;refresh();}return false;}
  if(!installed)return false;
  if(entry==0x8000D3AC)return animate_field();
  if(entry==0x8005D934) {
    uint32_t index=cpu->gpr[3];if(index>=kItemBase&&index<kItemBase+(field_installed?18:10))return ret(base+kItems+(index-kItemBase)*28);
  } else if(entry==0x8005D95C&&field_installed&&cpu->gpr[3]==0x700) {
    if(cpu->gpr[4])write(cpu->gpr[4],read(base+0x2806,2),2);
    if(cpu->gpr[5])write(cpu->gpr[5],read(base+0x2808,2),2);return ret();
  } else if(entry==0x8005D9AC&&field_installed&&cpu->gpr[3]==0x700) {
    write(base+0x2806,cpu->gpr[4],2);write(base+0x2808,cpu->gpr[5],2);return ret();
  } else if(entry==0x8005DA18&&field_installed&&cpu->gpr[3]==0x700)return ret(base+0x2800);
  else if(entry==0x8005D9E4&&field_installed&&cpu->gpr[3]==0x700)return ret(9);
  else if(entry==kTick)return tick();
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
