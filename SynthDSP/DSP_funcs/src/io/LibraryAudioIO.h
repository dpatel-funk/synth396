// LibraryAudioIO.h - the Teensy adapter: Teensy Audio library  <->  dsp::AudioIO.
//
// FakeAudioIO made a pretend sine and called your callback. This class does the same job
// for REAL audio: the Teensy Audio library calls update() once per block of 128 samples,
// we turn the incoming 16-bit integers into floats, call your callback (the engine), and
// turn the floats back into 16-bit integers for the output.
//
// Only compiles in the Arduino IDE / Teensyduino (it needs <Audio.h>). Use Verify to check it.
#pragma once
#include <Arduino.h>
#include <Audio.h>
#include "AudioIO.h"
#include "../dsp/Common.h"

namespace dsp {

// The library's block size must match the one the engine tests used.
static_assert(AUDIO_BLOCK_SAMPLES == kBlockSize, "library block size must equal kBlockSize");

class LibraryAudioIO : public AudioStream, public AudioIO {
 public:
  // One input (the guitar, left channel). The library needs the array below to hold it.
  LibraryAudioIO() : AudioStream(1, inputQueueArray) {}

  bool begin() override { return true; }

  void setCallback(AudioCallback cb, void *user_) override { callback = cb; user = user_; }

  // The library calls this every 128 samples (about 2.9 ms). Everything must finish before
  // the next call, so no printing and no waiting in here.
  void update() override {
    // TODO 1: in = receiveReadOnly(0). It can be nullptr (nothing arrived): treat as silence.
    // TODO 2: copy the 128 int16 samples into a local float array, divided by 32768.0f
    //         (so the range is -1..+1, which is what your DSP code expects).
    // TODO 3: if a callback is set, call it with (inF, outF, kBlockSize, user).
    // TODO 4: out = allocate(). If it is nullptr, release the input and return.
    // TODO 5: copy outF into out->data as int16, multiplied by 32767.0f and CLAMPED to
    //         -32768..32767 first (otherwise a loud sample wraps around: a harsh crackle).
    // TODO 6: transmit(out, 0); release(out); and release(in) if it was not nullptr.
	float inF[kBlockSize], outF[kBlockSize] = {0};
	audio_block_t *in = receiveReadOnly(0);
	if (!in) {
	  for (int j = 0; j<kBlockSize; j++) {
	    inF[j] = 0;
	  }
	}
	else {
	  for (int j = 0; j<kBlockSize; j++) {
	    inF[j] = in->data[j] / 32768.0f;
	  }
	}
	if (callback) {
	  callback(inF, outF, kBlockSize, user);
	}
	audio_block_t *out = allocate();
	if (!out) {
	  if (in) release(in);
	  return;
	}
	else {
	  for (int j = 0; j<kBlockSize; j++) {
		out->data[j] = static_cast<int16_t>(clampf(outF[j] * 32767.0f, -32768.0f, 32767.0f));
	  }
	  transmit(out, 0); release(out); if (in) release(in);
	}
  }

 private:
  audio_block_t *inputQueueArray[1];
  AudioCallback callback = nullptr;
  void *user = nullptr;
};

}  // namespace dsp
