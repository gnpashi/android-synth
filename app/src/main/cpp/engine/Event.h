#pragma once

#include <cstdint>

namespace mw {

enum class EventType : uint8_t {
    NoteOn,
    NoteOff,
    ControlChange,
    PitchBend,         // value: 0..16383, 8192 = centre
    ChannelPressure,
    SetParam,          // value: param id, fvalue: new base value
    AllNotesOff,
    SetSnapshotValue,  // data1: corner 0..3, value: param id, fvalue: value
    SetMorph,          // fvalue: x 0..1, fvalue2: y 0..1 (applies the blend of the 4 snapshots)
    SetMacro,          // data1: slot, fvalue: 0..1
    SetMacroAssign,    // data1: slot, data2: index, value: param id (-1 = none), fvalue: amount -1..1
};

struct Event {
    EventType type = EventType::NoteOff;
    uint8_t channel = 0;
    uint8_t data1 = 0;    // note / controller number / slot
    uint8_t data2 = 0;    // velocity / controller value / index
    int32_t value = 0;    // pitch bend or param id
    float fvalue = 0.f;
    float fvalue2 = 0.f;
};

}  // namespace mw
