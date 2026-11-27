// FakeAudioIO.h - a pretend audio device for laptop tests (never used on the Teensy).
//
// It makes a sine wave as the "input", calls your callback block by block, and records
// both what it sent in and what came out, so a test can inspect them.
#pragma once
#include <math.h>
#include <vector>
#include "AudioIO.h"
#include "../dsp/Common.h"

namespace dsp {

class FakeAudioIO : public AudioIO {
 public:
  bool begin() override { inBuf.clear(); outBuf.clear(); phase = 0.0f; return true; }

  void setCallback(AudioCallback cb, void *user) override { callback = cb; user_ = user; }

  void setSine(float hz, float amp, float fs) { freq = hz; amp_ = amp; fs_ = fs; }

  void run(int blocks) {
	for (int b = 0; b < blocks; b++) { 
	  float in[kBlockSize]; float out[kBlockSize] = {}; 
	  for (int j = 0; j<kBlockSize; j++) {
	    in[j] = amp_ * sinf(phase); 
	    phase += 2 * kPi * freq / fs_;
	    if (phase >= 2*kPi) {phase = phase - 2*kPi;}  
	  }
	  if (callback != nullptr) {
	    callback(in, out, kBlockSize, user_); 
	  }
	  inBuf.insert(inBuf.end(), in, in + kBlockSize);
	  outBuf.insert(outBuf.end(), out, out + kBlockSize);
	}
  }

  const std::vector<float> &inputs() const { return inBuf; }
  const std::vector<float> &outputs() const { return outBuf; }

 private:
  std::vector<float> inBuf, outBuf;
  AudioCallback callback = nullptr; void *user_ = nullptr; 
  float freq = 440.0f; float amp_ = 0.5f; float fs_ = 44100.0f; 
  float phase = 0.0f;
};

}  // namespace dsp
