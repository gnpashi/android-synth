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
    SetLearn,          // data2: target type (kNoTarget = cancel), value: target id. Next CC gets mapped.
    SetCcMap,          // data1: cc, data2: target type (kNoTarget = clear), value: target id
    SetModRoute,       // data1: row, data2: source (255 = unused), value: dest, fvalue: amount -1..1
};

// MIDI CC mapping targets
enum CcTargetType : uint8_t {
    kTargetParam = 0,   // id = param id
    kTargetMacro = 1,   // id = slot 0-7 (4-7 are holds: CC >= 64 = pressed)
    kTargetMorphX = 2,
    kTargetMorphY = 3,
    kNoTarget = 255,
};

// Engine -> UI notifications (audio thread produces, UI thread polls).
struct UiUpdate {
    enum Kind : uint8_t { Param = 0, Macro = 1, MorphX = 2, MorphY = 3, Learned = 4 };
    uint8_t kind = Param;
    uint8_t cc = 0;        // Learned: the CC number
    uint8_t targetType = 0;  // Learned: CcTargetType
    int32_t id = 0;
    float value = 0.f;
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
