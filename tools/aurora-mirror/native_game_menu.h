#pragma once
#include "host_config.h"
#include "core/cpu.h"
#include <functional>
#include <optional>

// GC6E01 menu extension. All visible elements are guest window sprites/messages.
// No host overlay or draw calls are used to display the settings or confirmation.
class NativeGameMenu {
public:
  std::function<HostSettings()> settings;
  std::function<void(const HostSettings&)> apply;
  std::function<void()> quit;
  bool host_call(CPUState* cpu, uint32_t entry);
  uint32_t reserved_address() const { return base; }
  int settings_page() const { return page; }
private:
  uint32_t base=0;
  bool installed=false;
  bool pending_exit=false;
  enum class Modal { TitleExit, FieldExit, Settings };
  Modal pending_kind=Modal::TitleExit;
  bool field_installed=false;
  uint32_t pending_menu=0;
  int page=0,selected=0,scroll=0;
  bool release_gate=false;
  struct Continuation {
    uint32_t gpr[32]; double fpr[32],ps1[32];
    uint32_t lr,ctr,cr,xer,fpscr,stack;
    int step=0; bool accepted=false;
    int answer=-1; uint32_t stack_arg=0; Modal kind=Modal::TitleExit;
  };
  std::optional<Continuation> confirmation;
  struct Animation {
    Continuation saved; uint32_t window=0;
    uint32_t items[2]{},sequences[2]{};unsigned count=0,next=0;
  };
  std::optional<Animation> animation;
  CPUState* cpu=nullptr;
  bool valid(uint32_t address,uint32_t size=4) const;
  uint32_t read(uint32_t address,unsigned size=4) const;
  void write(uint32_t address,uint32_t value,unsigned size=4);
  void text(unsigned slot,const char* value);
  void install();
  void refresh();
  void install_field();
  void refresh_field();
  void change_setting(int index,int direction);
  bool tick();
  bool animate_field();
  bool confirm_exit();
  bool ret(uint32_t value=0);
};
