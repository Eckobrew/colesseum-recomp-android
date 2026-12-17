#include "audio_out.h"
#include "audio_tempo.h"
#include <SDL3/SDL.h>
#include <cmath>
#include <stdexcept>
#include <vector>
int main() {
  auto check=[](bool ok){if(!ok) throw std::runtime_error("audio continuity/tempo regression");};
  // Pitch stays 440 Hz while 2 seconds of input expands during slow emulation.
  AudioTempo tempo;
  std::vector<int16_t> wave(320), output;
  unsigned sample=0;
  for(int batch=0;batch<400;++batch) {
    for(int i=0;i<160;++i,++sample) wave[2*i]=wave[2*i+1]=int16_t(12000*std::sin(2*3.141592653589793*440*sample/32000));
    auto block=tempo.push(wave,32000,0);
    output.insert(output.end(),block.begin(),block.end());
  }
  check(output.size()/2>32000*2*1.2);
  int crossings=0;
  const size_t begin=output.size()/4 & ~size_t(1), end=output.size()*3/4 & ~size_t(1);
  for(size_t i=begin+2;i<end;i+=2) if(output[i-2]<=0 && output[i]>0) ++crossings;
  const double frequency=crossings*32000.0/((end-begin)/2);
  check(std::abs(frequency-440)<8); // Slowing playback rate alone would lower pitch.
  SDL_SetHint(SDL_HINT_AUDIO_DRIVER,"dummy");
  audio_out_init();
  std::vector<uint8_t> samples(9600*4);
  audio_out_push(samples.data(),9600,32000);
  // Emulate ~50 fields/s: only 5 ms of guest audio arrives every 6 ms.
  // Continuous time stretching should cover that sustained modest deficit.
  for(int batch=0;batch<400;++batch) {
    audio_out_push(samples.data(),160,32000);
    SDL_Delay(6);
  }
  check(audio_out_refills()==0 && audio_out_frames_dropped()==0);
  SDL_Delay(700); // Deliberately starve the live output.
  audio_out_push(samples.data(),2560,32000); // Less than a fresh startup cushion.
  check(audio_out_refills()>=1);
  SDL_Delay(250);
  check(audio_out_queued_ms()<20); // It kept playing; no stop-and-refill silence.
  audio_out_pause(true);
  check(audio_out_queued_ms()==0);
  audio_out_pause(false);
  audio_out_shutdown(); SDL_Quit();
}
