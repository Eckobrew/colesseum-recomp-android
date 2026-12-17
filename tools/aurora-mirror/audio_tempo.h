#pragma once
#include <SoundTouch.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Match audio duration to sustained guest speed without changing pitch. The
// queue is feedback, not a reason to stop playback and insert another silence.
class AudioTempo {
  soundtouch::SoundTouch processor;
  uint32_t rate = 0;
  float tempo = 1.f;
  std::vector<float> input;
public:
  void reset(uint32_t sample_rate) {
    processor.clear(); rate=sample_rate; tempo=1.f;
    processor.setSampleRate(rate); processor.setChannels(2);
    processor.setSetting(SETTING_SEQUENCE_MS,40);
    processor.setSetting(SETTING_SEEKWINDOW_MS,15);
    processor.setSetting(SETTING_OVERLAP_MS,8);
    processor.setSetting(SETTING_USE_QUICKSEEK,1);
    processor.setTempo(tempo);
  }
  float current_tempo() const { return tempo; }
  std::vector<int16_t> push(const std::vector<int16_t>& samples, uint32_t sample_rate, float queued_ms) {
    if(rate!=sample_rate) reset(sample_rate);
    const float target=std::clamp(1.f+.5f*(queued_ms-180.f)/180.f,.75f,1.08f);
    tempo += .025f*(target-tempo);
    processor.setTempo(tempo);
    input.resize(samples.size());
    std::transform(samples.begin(),samples.end(),input.begin(),[](int16_t v){return float(v)/32768.f;});
    processor.putSamples(input.data(),unsigned(input.size()/2));
    std::vector<int16_t> result;
    float block[4096];
    while(auto count=processor.receiveSamples(block,2048)) {
      const auto old=result.size();result.resize(old+count*2);
      for(unsigned i=0;i<count*2;++i)
        result[old+i]=int16_t(std::clamp(std::lround(block[i]*32768.f),-32768l,32767l));
    }
    return result;
  }
};
