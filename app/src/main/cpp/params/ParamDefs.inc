// Single source of truth for every engine parameter.
// The Kotlin side reads this table at start-up through JNI (nativeGetParamTable), so it never
// needs to be duplicated. Append new parameters at the end so saved ids stay stable.
//
// PARAM(EnumName, "stable.key", "Display name", min, max, default, stepped, curve, "unit")
//   curve: 0 = linear knob, 1 = exponential knob (min must be > 0)
//   unit:  display hint for the UI ("%", "s", "Hz", "ct", "st", or "")

PARAM(MasterVolume,    "master.volume",   "Volume",     0.f,    1.f,     0.7f,   0, 0, "%")
PARAM(PitchBendRange,  "midi.bendRange",  "Bend"      , 0.f,    12.f,    2.f,    1, 0, "st")
PARAM(Osc1Table,       "osc1.table",      "Table",      0.f,    5.f,     0.f,    1, 0, "")
PARAM(Osc1Position,    "osc1.position",   "Pos",        0.f,    1.f,     0.f,    0, 0, "%")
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

// Stage 3: second oscillator, LFO, effects
PARAM(Osc2Table,       "osc2.table",      "Table",      0.f,    5.f,     2.f,    1, 0, "")
PARAM(Osc2Position,    "osc2.position",   "Pos",        0.f,    1.f,     0.5f,   0, 0, "%")
PARAM(Osc2Octave,      "osc2.octave",     "Octave",     -3.f,   3.f,     0.f,    1, 0, "")
PARAM(Osc2Detune,      "osc2.detune",     "Detune",     -100.f, 100.f,   7.f,    0, 0, "ct")
PARAM(Osc2Level,       "osc2.level",      "Level",      0.f,    1.f,     0.f,    0, 0, "%")
PARAM(LfoRate,         "lfo.rate",        "Rate",       0.05f,  20.f,    4.f,    0, 1, "Hz")
PARAM(LfoShape,        "lfo.shape",       "Shape",      0.f,    4.f,     0.f,    1, 0, "")
PARAM(LfoDest,         "lfo.dest",        "Target",     0.f,    3.f,     0.f,    1, 0, "")
PARAM(LfoDepth,        "lfo.depth",       "Depth",      0.f,    1.f,     0.f,    0, 0, "%")
PARAM(DelayTime,       "delay.time",      "Time",       0.01f,  2.f,     0.35f,  0, 1, "s")
PARAM(DelayFeedback,   "delay.feedback",  "Feedback",   0.f,    0.95f,   0.35f,  0, 0, "%")
PARAM(DelayMix,        "delay.mix",       "Mix",        0.f,    1.f,     0.f,    0, 0, "%")
PARAM(ReverbSize,      "reverb.size",     "Size",       0.f,    1.f,     0.5f,   0, 0, "%")
PARAM(ReverbDamp,      "reverb.damp",     "Damping",    0.f,    1.f,     0.4f,   0, 0, "%")
PARAM(ReverbMix,       "reverb.mix",      "Mix",        0.f,    1.f,     0.15f,  0, 0, "%")

// Expressiveness: voice mode, glide, velocity response
PARAM(VoiceMode,       "voice.mode",      "Mode",       0.f,    2.f,     0.f,    1, 0, "")
PARAM(GlideTime,       "voice.glide",     "Glide",      0.001f, 2.f,     0.001f, 0, 1, "s")
PARAM(VelocityCurve,   "voice.velCurve",  "Vel curve",  -1.f,   1.f,     0.f,    0, 0, "%")
