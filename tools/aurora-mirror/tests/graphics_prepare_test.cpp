#include "graphics_prepare.h"
#include <cassert>
#include <cstddef>
#include <vector>
int main() {
  std::vector<uint32_t> queue{3,2,1,0};
  std::size_t index=0; int updates=0;
  assert(prepare_graphics_cache([&]{return queue[index];},[]{return true;},
    [&](uint32_t done,uint32_t total){assert(total==3 && done==index);++updates;},[&]{++index;}));
  assert(index==3 && updates==4);
  int waits=0;
  assert(prepare_graphics_cache([]{return 0u;},[]{return true;},
    [](uint32_t done,uint32_t total){assert(done==0 && total==0);},[&]{++waits;}));
  assert(waits==0); // An empty cache must not add a fake preparation delay.
  assert(!prepare_graphics_cache([]{return 2u;},[]{return false;},
    [](uint32_t,uint32_t){assert(false);},[&]{++waits;}));
  assert(waits==0);
  queue={2,4,1,0};index=0;
  assert(prepare_graphics_cache([&]{return queue[index];},[]{return true;},
    [](uint32_t done,uint32_t total){assert(done<=total && total>=2);},[&]{++index;}));
  assert(index==3);
}
