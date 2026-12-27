# Space reverbs

Plate, Hall and Ambient are separate devices in the Reverbs menu. Mix, Input and Output use the standard effect controls. The device knobs use the existing preset, TransMod and pad graph paths.

Plate uses stereo input diffusion and a cross-coupled, modulated two-branch allpass tank. Hall uses eight delay lines with a Householder reflection and per-line decay compensation. Ambient uses a longer eight-line network and additional input diffusion. The low and high time multipliers control decay below and above the midrange. Damping further shortens the high band. Freeze ramps input toward silence, removes modulation and moves feedback toward unity. Interpolation can still cause a slow loss of energy in a frozen tail.

Delay storage is allocated at device creation. Processing uses fixed storage and smoothed delay, gain, width and freeze values. Selecting a different device follows the existing effect replacement behavior, which resets its tail.

## Design references

- Jon Dattorro, [Effect Design, Part 1](https://nagasm.org/ASL/Sketch14/fig5/EffectDesignPart1.pdf)
- Julius O. Smith, [FDN Reverberation](https://ccrma.stanford.edu/~jos/pasp/FDN_Reverberation.html)
- Sebastian J. Schlecht, [FDNTB](https://www.sebastianjiroschlecht.com/publication/schlecht-2020-fdntb/)
- [Faust reverbs documentation](https://faustlibraries.grame.fr/libs/reverbs/)

The implementation was written independently using the published principles. No third-party source code was copied. The FDNTB MATLAB code is GPL-3.0 and Faust library licenses vary by algorithm, so neither is a build dependency.

## Offline validation

The macOS test script runs `tools/check_space_reverb.cpp` against the same DSP objects as the plug-ins. It tests impulses at five sample rates, decay estimates, stereo correlation, automation, freeze, finite output and timing. It also writes impulse, synthetic snare, chord and bass examples to `build/mac/reverb_examples`.
