# SynthDSP: a guitar synth and effects box on a Teensy 4.1

This is my COMP 396 project at McGill. I'm building a box you plug a guitar into. It runs a few
effects on the guitar signal and has a small synth you can play with buttons. I designed the circuit
board, wrote all the DSP code myself, and I'm 3D printing the case.

I started this with basically no electronics experience, so the repo is also a record of me working it out.

## What it does

- **Effects on the guitar:** echo (DLY), chorus (CHO), distortion (DST), reverb (REV), and a low-pass
  filter for tone.
- **A synth voice:** four buttons play notes (C, D, E, G), and the pitch pot bends them.
- **Front panel:** 6 pots (LEVEL, TONE, MIX, TIME, PITCH, SYNTH), 8 buttons, and a footswitch that
  turns the effect on and off, with an LED.

## How it's put together

```
guitar -> TL072 input buffer -> audio shield (SGTL5000 codec) -> Teensy 4.1 -> shield -> line out
                                                   ^
                          pots, buttons, footswitch -> Teensy pins
```

- **Teensy 4.1** does all the processing.
- **Teensy Audio Shield (Rev D)** has the SGTL5000 chip that turns the analog guitar into numbers and back.
- **Custom PCB** (designed in KiCad, made by JLCPCB) holds the Teensy, the pots, buttons, a TL072 op-amp
  buffer on the input, and the headers for the shield, jacks and footswitch.
- **3D printed case** holds the board, two jacks and a footswitch.

## Where the code lives

```
SynthDSP/
  DSP_funcs/                 sketch for testing the DSP blocks (Arduino IDE)
    DSP_funcs.ino            plots test curves in the Serial Plotter; mode 7 is a live panel readout
    src/
      dsp/                   the building blocks (no Arduino code in here)
        Common.h             dB <-> gain, pot maps, MIDI -> Hz, equal-power mix
        Biquad.h             low-pass filter (the TONE knob)
        Delay.h              delay line, echo, chorus
        Distortion.h         soft clip, hard clip, bitcrush
        Osc.h                oscillator (sine, saw, square, triangle)
        Envelope.h           ADSR envelope
        Reverb.h             combs and allpasses
        Analysis.h           measures a filter's gain with a test sine
      engine/                puts the blocks together
        Controls.h           one snapshot of the front panel, and its mapping to real units
        Smoother.h           glides parameters so turning a knob doesn't click
        EffectSelect.h       footswitch and effect select
        Voice.h              the synth voice (oscillator x envelope)
        Engine.h             owns everything: setControls() and process()
      io/                    the line between my DSP and the hardware
        AudioIO.h            the interface: "call this function with each block of samples"
        FakeAudioIO.h        a pretend sound card for testing on a laptop
        LibraryAudioIO.h     the real one: adapts the Teensy Audio library to my engine
  SynthBox/                  the real firmware sketch (Arduino IDE)
    SynthBox.ino             audio wiring, chip setup, panel reading, CPU report
    src/                     a copy of DSP_funcs/src (see the note below)
  tests/
    run_tests.cpp            checks each block against its theory
    Makefile                 `make test`
```

The DSP is header-only C++ and doesn't call any Arduino functions, so the exact same code runs on my
laptop for testing and on the Teensy. I only use the Teensy Audio library for moving audio in and out,
not for any of the effects.

## Running the tests (on a computer)

You need `g++`. From the `tests/` folder:

```
make test           # every stage
make stage N=13     # just one stage (13 is the engine, 14 is the fake sound card)
```

Each test prints what my code measured next to what theory predicts, so a failure shows what to look at.
Stages 1 to 8 are the DSP blocks, 9 to 13 are the engine, and 14 is the audio interface.

## Building the firmware

1. Install the Arduino IDE and Teensyduino.
2. Open the `SynthBox` folder (the folder name and the `.ino` name have to match).
3. Choose the board **Teensy 4.1** and press **Verify**.

At the top of `SynthBox.ino`, `#define PASSTHROUGH 1` skips the engine and sends the guitar straight
to the output. I use it to check the hardware before blaming my DSP. Set it back to 0 for the effects.
Once a second the sketch prints how busy the audio code is over Serial. Each 128-sample block has to
finish in about 2.9 ms, so the CPU number has to stay under 100 %.

**Note on the duplicate `src/` folders:** the Arduino IDE wouldn't accept `#include "../DSP_funcs/src/..."`
from a different sketch folder, so `SynthBox/src` is a copy of `DSP_funcs/src`. If I change the DSP code,
I copy it over again.

## Pin map

| Part | Teensy pins |
|---|---|
| Pots (LEVEL, TONE, MIX, TIME, PITCH, SYNTH) | 24, 25, 26, 27, 40, 41 |
| Buttons 1 to 8 (BTN5 to 8 are the notes) | 28 to 35 |
| Footswitch | 37 |
| LED | 36 |

Buttons and the footswitch connect the pin to ground (pressed reads LOW, using `INPUT_PULLUP`).

## What the knobs do

| Pot | Range |
|---|---|
| LEVEL | -40 to +6 dB |
| TONE | 200 to 8000 Hz (log) |
| MIX | 0 to 1 |
| TIME | 20 to 600 ms (log) |
| PITCH | -12 to +12 semitones |
| SYNTH | -40 to 0 dB |

## Where things stand

- **Done and tested:** all the DSP blocks and the engine pass their tests on a computer (stages 1 to 14).
- **Done and compiles:** the Teensy audio adapter and the full firmware sketch build for the Teensy 4.1.
- **In progress:** hardware bring-up. The board is soldered. I found a short between 5 V and ground
  from a solder blob on the USB power pin, and I'm fixing it before the first power-up. Nothing has been
  tested with real audio yet.
- **If the hardware doesn't come together in time:** I'll demonstrate the effects with the fake sound
  card on the laptop, and the report will say that honestly.

## Things I'd flag

- The TL072 op-amp is meant for higher supply voltages, and I'm running it from 5 V. If the input sounds
  distorted, I'll swap it for a rail-to-rail op-amp in the same socket.
- Always set the output volume low before putting on headphones.

## Sources

- Bristow-Johnson, *Cookbook formulae for audio EQ biquad filter coefficients* (the low-pass filter)
- Schroeder, "Natural Sounding Artificial Reverberation", *JAES*, 1962 (the reverb)
- Zölzer (ed.), *DAFX: Digital Audio Effects*, 2nd ed., Wiley, 2011 (delay, echo, chorus)
- PJRC, Teensy Audio Library documentation (the 128-sample block and the audio objects)
- NXP, SGTL5000 datasheet (the codec on the shield)
