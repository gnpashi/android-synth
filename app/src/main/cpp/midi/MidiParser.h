#pragma once

#include <cstddef>
#include <cstdint>

#include "engine/Event.h"

namespace mw {

// Byte-stream MIDI 1.0 parser with running status. Ignores SysEx, system common and real-time.
class MidiParser {
public:
    template <typename Emit>
    void feed(const uint8_t* bytes, size_t count, Emit&& emit) {
        for (size_t i = 0; i < count; ++i) {
            const uint8_t b = bytes[i];
            if (b >= 0xF8) continue;  // real-time: does not affect running status
            if (b & 0x80) {
                if (b == 0xF0) {
                    inSysex_ = true;
                    status_ = 0;
                } else if (b == 0xF7) {
                    inSysex_ = false;
                } else if (b >= 0xF0) {
                    inSysex_ = false;
                    status_ = 0;  // system common: skip its data bytes
                } else {
                    inSysex_ = false;
                    status_ = b;
                    count_ = 0;
                    needed_ = ((b & 0xF0) == 0xC0 || (b & 0xF0) == 0xD0) ? 1 : 2;
                }
                continue;
            }
            if (inSysex_ || status_ == 0) continue;
            data_[count_++] = b;
            if (count_ == needed_) {
                count_ = 0;
                Event e;
                if (decode(e)) emit(e);
            }
        }
    }

private:
    bool decode(Event& e) const {
        e.channel = status_ & 0x0F;
        switch (status_ & 0xF0) {
            case 0x80:
                e.type = EventType::NoteOff;
                e.data1 = data_[0];
                e.data2 = data_[1];
                return true;
            case 0x90:
                e.type = data_[1] == 0 ? EventType::NoteOff : EventType::NoteOn;
                e.data1 = data_[0];
                e.data2 = data_[1];
                return true;
            case 0xB0:
                e.type = EventType::ControlChange;
                e.data1 = data_[0];
                e.data2 = data_[1];
                return true;
            case 0xD0:
                e.type = EventType::ChannelPressure;
                e.data2 = data_[0];
                return true;
            case 0xE0:
                e.type = EventType::PitchBend;
                e.value = data_[0] | (data_[1] << 7);
                return true;
            default:
                return false;  // poly aftertouch, program change: unused for now
        }
    }

    uint8_t status_ = 0;
    uint8_t data_[2] = {0, 0};
    int count_ = 0;
    int needed_ = 2;
    bool inSysex_ = false;
};

}  // namespace mw
