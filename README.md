# Bass Saucener

Bass saturation + widener VST3 for FL Studio. Built with JUCE 8.

## Signal chain (preset "Hard Ash")
1. Drive: tanh soft clip, 4x oversampled. Pre gain 0 to 24 dB (75% = 18 dB)
2. Sauce: wet mix. 39% = Fast Dist internal mix (65%) x FL mixer slot mix (60%)
3. Low Cut: 4th-order high-pass, 25 Hz
4. Mud Cut: bell, 330 Hz, -5.5 dB, Q 0.8
5. Width: stereo phase offset, 3.7 ms on the LEFT channel, applied to the full signal
6. Output level

Mono Check and Phone Check are monitoring aids only. Turn them off before bouncing.

## Build
Push to GitHub: the Actions workflow builds the VST3 and runs the DSP tests.
Download the `BassSaucener-VST3` artifact, copy `Bass Saucener.vst3` into
`C:\Program Files\Common Files\VST3`, then rescan plugins in FL Studio.

Local build: `cmake -B build -G "Visual Studio 17 2022" -A x64` then
`cmake --build build --config Release`.

DSP tests only (any compiler): `g++ -std=c++17 -O1 tests/test_dsp.cpp -o dsp_tests && ./dsp_tests`

## Licensing
JUCE is free for revenue under $20k/12 months, otherwise a paid JUCE licence is needed.
Check the VST3 SDK terms before you ship.
