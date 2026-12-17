#include "pipe_log_reader.h"
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>
int main() {
  int descriptors[2];assert(pipe(descriptors)==0);
  std::mutex mutex;std::condition_variable cv;bool seen=false;
  std::vector<std::string> lines;
  std::thread reader([&]{pipe_log_read_lines(descriptors[0],[&](const std::string& line){
    lines.push_back(line);
    std::lock_guard lock(mutex);seen=true;cv.notify_one();
  });close(descriptors[0]);});
  assert(write(descriptors[1],"ready\n",6)==6);
  {
    std::unique_lock lock(mutex);
    assert(cv.wait_for(lock,std::chrono::seconds(2),[&]{return seen;}));
  }
  // The reader now waits on an idle, still-open pipe. Flushing all stdio must
  // finish without closing the pipe or interrupting the reader.
  assert(fflush(nullptr)==0);
  std::string long_line(5000,'x');long_line+="\nlast";
  assert(write(descriptors[1],long_line.data(),long_line.size())==ssize_t(long_line.size()));
  close(descriptors[1]);reader.join();
  assert(lines.front()=="ready\n"&&lines.back()=="last");
  std::string joined;for(size_t i=1;i<lines.size();i++){assert(lines[i].size()<=2047);joined+=lines[i];}
  assert(joined==long_line);
}
