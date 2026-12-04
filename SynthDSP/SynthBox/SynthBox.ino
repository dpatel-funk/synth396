#include <Audio.h>
#include "src/io/LibraryAudioIO.h"
#include "src/engine/Engine.h"

// Set to 1 to bypass the engine completely (out = in): use it to test the hardware
// (L2: guitar straight to headphones) before blaming the DSP. Set back to 0 for the effects.
#define PASSTHROUGH 0
// 1 = footswitch not fitted: the effect is simply always ON (set to 0 if SW9 is wired)
#define NO_FOOTSWITCH 1
// 1 = LED not fitted: leave the LED pin alone (set to 0 if D1 is wired)
#define NO_LED 1
// 1 = print the raw panel (buttons + pots) 5x a second, to check the hardware without listening
#define DEBUG_PANEL 0
// 1 = once a second print input/output level (dBFS), gain, pitch and CPU per effect (used for the report's measurements)
#define MEASURE 0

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
AudioConnection      c1(i2sIn, 0, io, 0);     // guitar (left) -> adapter
AudioConnection      c2(io, 0, i2sOut, 0);    // adapter -> left out
AudioConnection      c3(io, 0, i2sOut, 1);    // adapter -> right out (same signal)
AudioControlSGTL5000 sgtl;

// The library hands us a plain function pointer, so this small function forwards to the engine.
#if MEASURE
static double mIn = 0, mOut = 0; static float mPk = 0; static long mN = 0, mCross = 0;   // sums since last report
static bool mHigh = false;                                                            // for zero-crossing pitch count
#endif
static void engineCb(const float *in, float *out, int n, void *user) {
#if PASSTHROUGH
  (void)user;
  for (int i = 0; i < n; i++) out[i] = in[i];
#else
  static_cast<dsp::Engine *>(user)->processBlock(in, out, n);
#endif
#if MEASURE
  for (int i = 0; i < n; i++) {
    mIn += (double)in[i] * in[i];  mOut += (double)out[i] * out[i];
    const float a = fabsf(out[i]);  if (a > mPk) mPk = a;
    if (!mHigh && out[i] > 0.01f) { mHigh = true; mCross++; }      // rising crossing (0.01 hysteresis ignores noise)
    else if (mHigh && out[i] < -0.01f) mHigh = false;
  }
  mN += n;
#endif
}

void setup() {
  Serial.begin(115200);       // no waiting for a PC: the box must also run standalone
  AudioMemory(12);
  sgtl.enable();
  sgtl.inputSelect(AUDIO_INPUT_LINEIN);
  sgtl.lineInLevel(13);        
  sgtl.volume(3.0f);          // start quiet, headphones can be loud!

  analogReadResolution(10);
  for (int i = 0; i < 8; i++) pinMode(BTN_PINS[i], INPUT_PULLUP);
  pinMode(FSW_PIN, INPUT_PULLUP);
#if !NO_LED
  pinMode(LED_PIN, OUTPUT);
#endif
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
  static int curFx = 0;                                   // 0 Dly 1 Cho 2 Dst 3 Rev (for the per-effect table)
  for (int j = 0; j < 4; j++) if (c.btn[j]) curFx = j;
#if NO_FOOTSWITCH
  c.fsw = true;   // one up->down edge at start toggles the effect ON; no more edges after that
#else
  c.fsw = (digitalRead(FSW_PIN) == LOW);
#endif

  AudioNoInterrupts();        // don't let the audio interrupt read controls half-written
  engine.setControls(c);
  AudioInterrupts();

#if !NO_LED
  digitalWrite(LED_PIN, engine.fxOn() ? HIGH : LOW);   // LED = effect on
#endif

  // Once a second: how busy is the audio code? Must stay well under 100 % (block time < 2.9 ms).
  static uint32_t lastReport = 0;
  if (millis() - lastReport >= 1000) {
    lastReport = millis();
    Serial.print("CPU max: ");   Serial.print(AudioProcessorUsageMax());
    Serial.print(" %  | audio blocks used (max): "); Serial.print(AudioMemoryUsageMax());
    Serial.println(" of 12");
#if MEASURE
    AudioNoInterrupts();
    const double i2 = mIn, o2 = mOut; const float pk = mPk; const long cnt = mN, cr = mCross;
    mIn = mOut = 0; mPk = 0; mN = 0; mCross = 0;
    AudioInterrupts();
    if (cnt > 0 && o2 > 1e-12) {
      Serial.print("   IN rms "); Serial.print(10.0 * log10(i2 / cnt + 1e-12), 1);
      Serial.print(" dBFS | OUT rms "); Serial.print(10.0 * log10(o2 / cnt), 1);
      Serial.print(" dBFS | OUT peak "); Serial.print(20.0 * log10(pk > 1e-9f ? pk : 1e-9f), 1);
      Serial.print(" dBFS | pitch ~"); Serial.print((float)cr * 44100.0f / (float)cnt, 1);
      Serial.println(" Hz");
      // memory for the report: (a) loudest guitar second in the last 60 s (seconds with a synth note are skipped),
      // (b) the most recent second in which a synth note was playing
      static float hI[60], hO[60], hP[60], hF[60]; static bool hSyn[60]; static int hn = 0;
      static float lastO = -99, lastP = -99, lastF = 0;
      const float f = (float)cr * 44100.0f / (float)cnt;
      hI[hn % 60] = 10.0f * (float)log10(i2 / cnt + 1e-12);
      hO[hn % 60] = 10.0f * (float)log10(o2 / cnt);
      hP[hn % 60] = 20.0f * log10f(pk > 1e-9f ? pk : 1e-9f);
      hF[hn % 60] = f;
      hSyn[hn % 60] = (f > 20.0f);
      hn++;
      // most recent synth note = the LOUDEST synth second within the last 10 s (the first and last seconds of a
      // press are only partly filled, so they read low; the loudest one is a fully-sounding second)
      int bs = -1;
      for (int k = 0; k < 10 && k < hn; k++) { const int j = (hn - 1 - k + 60) % 60; if (hSyn[j] && (bs < 0 || hO[j] > hO[bs])) bs = j; }
      if (bs >= 0) { lastO = hO[bs]; lastP = hP[bs]; lastF = hF[bs]; }   // no new note: keep showing the previous one
      // per-effect table: best (loudest-input) guitar second for each effect, plus the highest CPU seen with it selected
      static float eI[4] = {-999,-999,-999,-999}, eO[4], eP[4], eC[4] = {0,0,0,0};
      const float cpu = AudioProcessorUsageMax();
      if (cpu > eC[curFx]) eC[curFx] = cpu;
      if (!hSyn[(hn - 1) % 60] && hI[(hn - 1) % 60] > eI[curFx]) { eI[curFx] = hI[(hn - 1) % 60]; eO[curFx] = hO[(hn - 1) % 60]; eP[curFx] = hP[(hn - 1) % 60]; }
      const char *nm[4] = {"DELAY ", "CHORUS", "DISTORT", "REVERB"};
      for (int e = 0; e < 4; e++) {
        Serial.print("   "); Serial.print(nm[e]);
        if (eI[e] < -900) { Serial.println(": (not tested yet)"); continue; }
        Serial.print(": IN "); Serial.print(eI[e], 1);
        Serial.print(" | OUT "); Serial.print(eO[e], 1);
        Serial.print(" | peak "); Serial.print(eP[e], 1);
        Serial.print(" | gain "); Serial.print(eO[e] - eI[e], 1);
        Serial.print(" dB | CPU "); Serial.print(eC[e], 1); Serial.println(" %");
      }
      Serial.print("   LAST SYNTH sec: OUT "); Serial.print(lastO, 1);
      Serial.print(" | peak "); Serial.print(lastP, 1);
      Serial.print(" | pitch ~"); Serial.print(lastF, 1); Serial.println(" Hz");
    }
#endif
    AudioProcessorUsageMaxReset();
    AudioMemoryUsageMaxReset();
  }

#if DEBUG_PANEL
  static uint32_t lastPanel = 0;
  if (millis() - lastPanel >= 200) {
    lastPanel = millis();
    Serial.print("BTN1-8: ");
    for (int i = 0; i < 8; i++) Serial.print(c.btn[i] ? '#' : '.');   // # = pressed
    Serial.print("  POT1-6: ");
    for (int i = 0; i < 6; i++) { Serial.print(c.pot[i], 2); Serial.print(' '); }
    Serial.println();
  }
#endif

  delay(5);                   // ~200 panel updates per second is plenty
}
