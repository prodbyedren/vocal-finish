# Vocal Finish native alpha

A Windows x64 JUCE VST3 insert effect, separate from the browser prototype
on main. All seven macros and seven preset settings are carried over; the
native DSP algorithms approximate the web effects rather than reproducing
Web Audio's proprietary/host-specific dynamics exactly. The Warmth stage uses
gentle band-limited parallel soft rounding. Width adds only side signal so it
cancels in a mono fold-down. In a mono instance, Width has no effect.

**Tame Harshness** is a separate, zero-default adaptive resonance filter. At
0%, the stage is bypassed; presets do not change it. Above zero it monitors
narrow peaks relative to neighboring bands, links reduction across stereo,
and caps individual filter cuts at 7 dB. The Peak cut indicator estimates
the strongest band attenuation. Start around 20%-35% and use your ears;
this is not a denoiser, de-clipper, or clone of a commercial plugin.

GitHub Actions builds the Windows bundle and runs the portable DSP test.
A successful build is not FL Studio QA; use the included install/check guide.

Build DSP only:
```sh
cmake -S native -B build-dsp -DVF_SMOKE_ONLY=ON
cmake --build build-dsp
ctest --test-dir build-dsp --output-on-failure
```
