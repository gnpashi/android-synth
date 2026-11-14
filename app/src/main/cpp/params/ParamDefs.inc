// Single source of truth for every engine parameter.
// The Kotlin side reads this table at start-up through JNI (nativeGetParamTable), so it never
// needs to be duplicated. Append new parameters at the end so saved ids stay stable.
//
// PARAM(EnumName, "stable.key", "Display name", min, max, default, stepped)

PARAM(MasterVolume,   "master.volume",   "Volume",     0.f,    1.f,   0.7f, 0)
PARAM(PitchBendRange, "midi.bendRange",  "Bend range", 0.f,    12.f,  2.f,  1)
PARAM(Osc1Table,      "osc1.table",      "Wavetable",  0.f,    5.f,   0.f,  1)
PARAM(Osc1Position,   "osc1.position",   "Position",   0.f,    1.f,   0.f,  0)
PARAM(Osc1Octave,     "osc1.octave",     "Octave",     -3.f,   3.f,   0.f,  1)
PARAM(Osc1Detune,     "osc1.detune",     "Detune",     -100.f, 100.f, 0.f,  0)
PARAM(Osc1Level,      "osc1.level",      "Level",      0.f,    1.f,   0.8f, 0)
