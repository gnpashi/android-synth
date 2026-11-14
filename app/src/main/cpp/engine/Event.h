#pragma once

#include <cstdint>

namespace mw {

enum class EventType : uint8_t {
    NoteOn,
    NoteOff,
    ControlChange,
    PitchBend,        // value: 0..16383, 8192 = centre
    ChannelPressure,
    SetParam,         // param: id, fvalue: new target
    AllNotesOff,
};

struct Event {
    EventType type = EventType::NoteOff;
    uint8_t channel = 0;
    uint8_t data1 = 0;   // note / controller number
    uint8_t data2 = 0;   // velocity / controller value / pressure
    int32_t value = 0;   // pitch bend or param id
    float fvalue = 0.f;  // param value
};

}  // namespace mw
