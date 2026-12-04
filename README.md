# Guitar synth and effects box (Teensy 4.1)

COMP 396 independent project, McGill University. A box you plug a guitar into: it runs four effects
on the guitar and has a small button-played synth. I designed the circuit board, wrote all the DSP
code, and did the hardware bring-up. I started with almost no electronics experience, so this repo
is also a record of working it out.

## What it does

- **Guitar effects:** delay (DLY), chorus (CHO), distortion (DST), reverb (REV). Buttons 1 to 4 pick
  the effect (last press wins), plus a low-pass TONE filter and an equal-power wet/dry MIX.
- **Synth voice:** buttons 5 to 8 play C, D, E and G (sine oscillator, ADSR envelope, monophonic).
  The PITCH pot bends it by up to 12 semitones. The synth is added after the effects.
- **Panel:** 6 pots (LEVEL, TONE, MIX, TIME, PITCH, SYNTH) and 8 buttons.

## Hardware

- Teensy 4.1 + Teensy Audio Shield Rev D (SGTL5000 codec) for audio in and out.
- Custom 100 x 100 mm two-layer PCB (KiCad, fabricated by JLCPCB): Teensy socket, pots, buttons,
  MCP6002 input buffer, headers for the shield and jacks.
- Case: a parametric 3D-printed design (`CaseBuilder/`, a Fusion script). The demo uses a cardboard case.

## Results

| Measurement | Result |
|---|---|
| Passthrough CPU load | 0.33 % (4 of 12 audio blocks) |
| Full engine CPU load | about 8 % (max 8.55 %), 4 of 12 blocks |
| Synth pitch, A3 target 196.0 Hz | 196.2 Hz (about 0.1 % error); 392.0 Hz exact with PITCH at +12 st |
| Noise floor at the input | about -76 dBFS |
| Guitar strum level | about -60 dBFS (about 16 dB above the noise) |

Each 128-sample block has about 2.9 ms to finish, so the engine has a lot of headroom.
Set `MEASURE` to 1 in `SynthBox.ino` to reproduce the numbers over the Serial Monitor (115200 baud).

## Status and known issues

- Working: all four effects, the synth, all pots and buttons, audio in (guitar) and out (amp).
- **PCB fault, worked around:** the nets for POT1 (pin 24), BTN1 (28), BTN5 (32) and POT6 (41) are routed
  only on the top copper layer and did not conduct. Short bypass wires fix them. Every working net
  also uses the bottom layer. The exact cause is not confirmed.
- **Not fitted:** footswitch and status LED (the effect is always on; see `NO_FOOTSWITCH` and `NO_LED`),
  and the RF filter capacitor on the input.
- Latency has not been measured.
- The input buffer first used a TL072, which is not specified for a single 5 V supply, so it was replaced with a rail-to-rail MCP6002.

## Repository layout

```
SynthDSP/          firmware and DSP code (see SynthDSP/README.md)
PCB design/        KiCad project, gerbers, paper test print
synth.pretty/      custom footprints (Teensy 4.1 footprint licence in LICENSE_teensy.pretty.txt)
CaseBuilder/       Fusion script and STL files for the 3D-printed case
firmware/          first hardware test sketch (reads the panel)
cardboard_case_measurements.pdf   drilling template for the cardboard demo case
```

## Build and run

1. Install the Arduino IDE and Teensyduino.
2. Open `SynthDSP/SynthBox/SynthBox.ino`, choose **Teensy 4.1**, upload.
3. Plug a guitar into the input and an amp or headphones into the output (keep the volume low first).

DSP tests run on a laptop with `g++`: `cd SynthDSP/tests && make test`.

## Sources

- Bristow-Johnson, *Cookbook formulae for audio EQ biquad filter coefficients*
- Schroeder, "Natural Sounding Artificial Reverberation", *JAES*, 1962
- Zölzer (ed.), *DAFX: Digital Audio Effects*, 2nd ed., Wiley, 2011
- PJRC, Teensy Audio Library documentation
- NXP, SGTL5000 datasheet
