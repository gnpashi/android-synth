#pragma once

#include <jni.h>

#include <atomic>
#include <cstdint>
#include <thread>

#include "MidiParser.h"
#include "engine/Event.h"
#include "util/SpscQueue.h"

struct AMidiDevice;
struct AMidiOutputPort;

namespace mw {

using MidiQueue = SpscQueue<Event, 1024>;

// Reads raw bytes from a USB (or BLE) MIDI device's output port on a dedicated native thread
// and pushes parsed events straight to the audio engine's queue. No JVM involvement after open().
class MidiReader {
public:
    explicit MidiReader(MidiQueue& queue) : queue_(queue) {}
    ~MidiReader() { close(); }

    // midiDevice is an android.media.midi.MidiDevice that the Java side keeps open.
    bool open(JNIEnv* env, jobject midiDevice, int portNumber);
    void close();

    bool isOpen() const { return running_.load(std::memory_order_acquire); }
    uint32_t eventCount() const { return eventCount_.load(std::memory_order_relaxed); }

private:
    void run();

    MidiQueue& queue_;
    MidiParser parser_;
    AMidiDevice* device_ = nullptr;
    AMidiOutputPort* port_ = nullptr;
    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<uint32_t> eventCount_{0};
};

}  // namespace mw
