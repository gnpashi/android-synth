#include "MidiReader.h"

#include <amidi/AMidi.h>
#include <android/log.h>
#include <sys/resource.h>
#include <unistd.h>

#define LOG_TAG "MorphwaveMidi"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace mw {

bool MidiReader::open(JNIEnv* env, jobject midiDevice, int portNumber) {
    close();
    media_status_t status = AMidiDevice_fromJava(env, midiDevice, &device_);
    if (status != AMEDIA_OK || device_ == nullptr) {
        LOGE("AMidiDevice_fromJava failed: %d", status);
        device_ = nullptr;
        return false;
    }
    status = AMidiOutputPort_open(device_, portNumber, &port_);
    if (status != AMEDIA_OK || port_ == nullptr) {
        LOGE("AMidiOutputPort_open(%d) failed: %d", portNumber, status);
        AMidiDevice_release(device_);
        device_ = nullptr;
        port_ = nullptr;
        return false;
    }
    parser_ = MidiParser{};
    running_.store(true, std::memory_order_release);
    thread_ = std::thread(&MidiReader::run, this);
    LOGI("MIDI port %d opened", portNumber);
    return true;
}

void MidiReader::close() {
    running_.store(false, std::memory_order_release);
    if (thread_.joinable()) thread_.join();
    if (port_) {
        AMidiOutputPort_close(port_);
        port_ = nullptr;
    }
    if (device_) {
        AMidiDevice_release(device_);
        device_ = nullptr;
    }
}

void MidiReader::run() {
    // THREAD_PRIORITY_AUDIO; failure is harmless.
    setpriority(PRIO_PROCESS, 0, -16);

    uint8_t buffer[1024];
    while (running_.load(std::memory_order_acquire)) {
        int32_t opcode = 0;
        size_t numBytes = 0;
        int64_t timestamp = 0;
        const ssize_t received =
            AMidiOutputPort_receive(port_, &opcode, buffer, sizeof(buffer), &numBytes, &timestamp);
        if (received < 0) {
            usleep(2000);
            continue;
        }
        if (received == 0) {
            // AMidi has no blocking read; a 0.5 ms poll adds at most 0.5 ms of latency.
            usleep(500);
            continue;
        }
        if (opcode == AMIDI_OPCODE_DATA && numBytes > 0) {
            parser_.feed(buffer, numBytes, [this](const Event& e) {
                if (queue_.push(e)) eventCount_.fetch_add(1, std::memory_order_relaxed);
            });
        }
    }
}

}  // namespace mw
