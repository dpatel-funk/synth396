#include <Audio.h>
#include "src/io/LibraryAudioIO.h"
#include "src/engine/Engine.h"

// Set to 1 to bypass the engine completely (out = in): use it to test the hardware
// (L2: guitar straight to headphones) before blaming the DSP. Set back to 0 for the effects.
#define PASSTHROUGH 0

// Big objects must be global/static (the engine is ~150 KB, too big for the stack).
static dsp::Engine engine;

// ---- front panel (pin map from DSP_funcs.ino test 7; matches the PCB) ----
const int POT_PINS[6] = {24, 25, 26, 27, 40, 41};   // LEVEL TONE MIX TIME PITCH SYNTH
const int BTN_PINS[8] = {28, 29, 30, 31, 32, 33, 34, 35};
const int FSW_PIN = 37, LED_PIN = 36;
static float potU[6];                                // smoothed 0..1

AudioInputI2S        i2sIn;
dsp::LibraryAudioIO  io;
AudioOutputI2S       i2sOut;
AudioConnection      c1(i2sIn, 0, io, 0);     // guitar (left) -> your adapter
AudioConnection      c2(io, 0, i2sOut, 0);    // adapter -> left out
AudioConnection      c3(io, 0, i2sOut, 1);    // adapter -> right out (same signal)
AudioControlSGTL5000 sgtl;

// The library hands us a plain function pointer, so this small function forwards to the engine.
static void engineCb(const float *in, float *out, int n, void *user) {
#if PASSTHROUGH
  (void)user;
  for (int i = 0; i < n; i++) out[i] = in[i];
#else
  static_cast<dsp::Engine *>(user)->processBlock(in, out, n);
#endif
}

void setup() {
  Serial.begin(115200);       // no waiting for a PC: the box must also run standalone
  AudioMemory(12);
  sgtl.enable();
  sgtl.inputSelect(AUDIO_INPUT_LINEIN);
  sgtl.lineInLevel(0);        // 0 = most sensitive; raise if the signal is too hot
  sgtl.volume(0.4f);          // start quiet, headphones can be loud!

  analogReadResolution(10);
  for (int i = 0; i < 8; i++) pinMode(BTN_PINS[i], INPUT_PULLUP);
  pinMode(FSW_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  for (int i = 0; i < 6; i++) potU[i] = analogRead(POT_PINS[i]) / 1023.0f;

  engine.begin(44100.0f);
  io.begin();
  io.setCallback(engineCb, &engine);
}

void loop() {
  dsp::Controls c;
  for (int i = 0; i < 6; i++) {                       // one-pole smoothing of noisy pot readings
    potU[i] += 0.2f * (analogRead(POT_PINS[i]) / 1023.0f - potU[i]);
    c.pot[i] = potU[i];
  }
  for (int i = 0; i < 8; i++) c.btn[i] = (digitalRead(BTN_PINS[i]) == LOW);  // pressed = LOW
  c.fsw = (digitalRead(FSW_PIN) == LOW);

  AudioNoInterrupts();        // don't let the audio interrupt read controls half-written
  engine.setControls(c);
  AudioInterrupts();

  digitalWrite(LED_PIN, engine.fxOn() ? HIGH : LOW);   // LED = effect on

  // Once a second: how busy is the audio code? Must stay well under 100 % (block time < 2.9 ms).
  static uint32_t lastReport = 0;
  if (millis() - lastReport >= 1000) {
    lastReport = millis();
    Serial.print("CPU max: ");   Serial.print(AudioProcessorUsageMax());
    Serial.print(" %  | audio blocks used (max): "); Serial.print(AudioMemoryUsageMax());
    Serial.println(" of 12");
    AudioProcessorUsageMaxReset();
    AudioMemoryUsageMaxReset();
  }

  delay(5);                   // ~200 panel updates per second is plenty
}
