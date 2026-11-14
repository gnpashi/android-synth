// Single source of truth for every engine parameter.
// The Kotlin side reads this table at start-up through JNI (nativeGetParamTable), so it never
// needs to be duplicated. Append new parameters at the end so saved ids stay stable.
//
// PARAM(EnumName, "stable.key", "Display name", min, max, default, stepped, curve, "unit")
//   curve: 0 = linear knob, 1 = exponential knob (min must be > 0)
//   unit:  display hint for the UI ("%", "s", "Hz", "ct", "st", or "")

PARAM(MasterVolume,    "master.volume",   "Volume",     0.f,    1.f,     0.7f,   0, 0, "%")
PARAM(PitchBendRange,  "midi.bendRange",  "Bend range", 0.f,    12.f,    2.f,    1, 0, "st")
PARAM(Osc1Table,       "osc1.table",      "Wavetable",  0.f,    5.f,     0.f,    1, 0, "")
PARAM(Osc1Position,    "osc1.position",   "Position",   0.f,    1.f,     0.f,    0, 0, "%")
PARAM(Osc1Octave,      "osc1.octave",     "Octave",     -3.f,   3.f,     0.f,    1, 0, "")
PARAM(Osc1Detune,      "osc1.detune",     "Detune",     -100.f, 100.f,   0.f,    0, 0, "ct")
PARAM(Osc1Level,       "osc1.level",      "Level",      0.f,    1.f,     0.8f,   0, 0, "%")

// Stage 2: filter + envelopes
PARAM(FilterMode,      "filter.mode",     "Mode",       0.f,    2.f,     0.f,    1, 0, "")
PARAM(FilterCutoff,    "filter.cutoff",   "Cutoff",     20.f,   20000.f, 6000.f, 0, 1, "Hz")
PARAM(FilterResonance, "filter.reso",     "Resonance",  0.f,    1.f,     0.2f,   0, 0, "%")
PARAM(FilterDrive,     "filter.drive",    "Drive",      0.f,    1.f,     0.f,    0, 0, "%")
PARAM(FilterEnvAmount, "filter.envAmt",   "Env amt",    -1.f,   1.f,     0.3f,   0, 0, "%")
PARAM(FilterKeyTrack,  "filter.keyTrack", "Key track",  0.f,    1.f,     0.5f,   0, 0, "%")
PARAM(FilterVelocity,  "filter.velocity", "Velocity",   0.f,    1.f,     0.3f,   0, 0, "%")
PARAM(AmpAttack,       "amp.attack",      "Attack",     0.001f, 10.f,    0.005f, 0, 1, "s")
PARAM(AmpDecay,        "amp.decay",       "Decay",      0.001f, 10.f,    0.3f,   0, 1, "s")
PARAM(AmpSustain,      "amp.sustain",     "Sustain",    0.f,    1.f,     0.8f,   0, 0, "%")
PARAM(AmpRelease,      "amp.release",     "Release",    0.001f, 10.f,    0.3f,   0, 1, "s")
PARAM(AmpVelocity,     "amp.velocity",    "Velocity",   0.f,    1.f,     0.7f,   0, 0, "%")
PARAM(FEnvAttack,      "fenv.attack",     "Attack",     0.001f, 10.f,    0.005f, 0, 1, "s")
PARAM(FEnvDecay,       "fenv.decay",      "Decay",      0.001f, 10.f,    0.4f,   0, 1, "s")
PARAM(FEnvSustain,     "fenv.sustain",    "Sustain",    0.f,    1.f,     0.3f,   0, 0, "%")
PARAM(FEnvRelease,     "fenv.release",    "Release",    0.001f, 10.f,    0.4f,   0, 1, "s")
