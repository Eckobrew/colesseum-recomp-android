#pragma once
#include <cerrno>
#include <string>
#include <unistd.h>

// A blocking fgets() holds its FILE lock while waiting for the next pipe byte.
// Android's fflush(nullptr) visits that FILE and can deadlock process exit.
// Keep the pipe reader outside stdio; bound partial lines like logcat messages.
template<class Emit> void pipe_log_read_lines(int fd, Emit emit) {
  char bytes[2048];
  std::string line;
  for (;;) {
    const auto count=read(fd,bytes,sizeof(bytes));
    if(count<0 && errno==EINTR)continue;
    if(count<=0)break;
    for(ssize_t i=0;i<count;i++) {
      line+=bytes[i];
      if(bytes[i]=='\n'||line.size()==2047){emit(line);line.clear();}
    }
  }
  if(!line.empty())emit(line);
}
