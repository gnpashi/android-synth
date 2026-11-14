// The only JNI surface of the native engine. Kotlin class: dev.morphwave.synth.engine.NativeEngine

#include <jni.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>
#include <mutex>
#include <string>

#include "engine/SynthEngine.h"
#include "params/Params.h"

namespace {

std::unique_ptr<mw::SynthEngine> gEngine;
std::mutex gEngineMutex;

mw::SynthEngine* engine() {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    if (!gEngine) gEngine = std::make_unique<mw::SynthEngine>();
    return gEngine.get();
}

}  // namespace

#define JNI_FN(name) Java_dev_morphwave_synth_engine_NativeEngine_##name

extern "C" {

JNIEXPORT void JNICALL JNI_FN(nativeCreate)(JNIEnv*, jobject) { engine(); }

JNIEXPORT jboolean JNICALL JNI_FN(nativeStart)(JNIEnv*, jobject) {
    return engine()->start() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL JNI_FN(nativeStop)(JNIEnv*, jobject) { engine()->stop(); }

JNIEXPORT void JNICALL JNI_FN(nativeSetParam)(JNIEnv*, jobject, jint id, jfloat value) {
    mw::Event e;
    e.type = mw::EventType::SetParam;
    e.value = id;
    e.fvalue = value;
    engine()->pushUiEvent(e);
}

JNIEXPORT void JNICALL JNI_FN(nativeNoteOn)(JNIEnv*, jobject, jint note, jint velocity) {
    mw::Event e;
    e.type = mw::EventType::NoteOn;
    e.data1 = static_cast<uint8_t>(note & 0x7F);
    e.data2 = static_cast<uint8_t>(velocity & 0x7F);
    engine()->pushUiEvent(e);
}

JNIEXPORT void JNICALL JNI_FN(nativeNoteOff)(JNIEnv*, jobject, jint note) {
    mw::Event e;
    e.type = mw::EventType::NoteOff;
    e.data1 = static_cast<uint8_t>(note & 0x7F);
    engine()->pushUiEvent(e);
}

JNIEXPORT void JNICALL JNI_FN(nativeSetSnapshot)(JNIEnv* env, jobject, jint corner, jfloatArray values) {
    const jsize n = std::min<jsize>(env->GetArrayLength(values), mw::kParamCount);
    jfloat* v = env->GetFloatArrayElements(values, nullptr);
    for (jsize i = 0; i < n; ++i) {
        mw::Event e;
        e.type = mw::EventType::SetSnapshotValue;
        e.data1 = static_cast<uint8_t>(corner);
        e.value = i;
        e.fvalue = v[i];
        engine()->pushUiEvent(e);
    }
    env->ReleaseFloatArrayElements(values, v, JNI_ABORT);
}

JNIEXPORT void JNICALL JNI_FN(nativeSetMorph)(JNIEnv*, jobject, jfloat x, jfloat y) {
    mw::Event e;
    e.type = mw::EventType::SetMorph;
    e.fvalue = x;
    e.fvalue2 = y;
    engine()->pushUiEvent(e);
}

JNIEXPORT void JNICALL JNI_FN(nativeSetMacro)(JNIEnv*, jobject, jint slot, jfloat value) {
    mw::Event e;
    e.type = mw::EventType::SetMacro;
    e.data1 = static_cast<uint8_t>(slot);
    e.fvalue = value;
    engine()->pushUiEvent(e);
}

JNIEXPORT void JNICALL JNI_FN(nativeSetMacroAssign)(JNIEnv*, jobject, jint slot, jint index, jint paramId,
                                                    jfloat amount) {
    mw::Event e;
    e.type = mw::EventType::SetMacroAssign;
    e.data1 = static_cast<uint8_t>(slot);
    e.data2 = static_cast<uint8_t>(index);
    e.value = paramId;
    e.fvalue = amount;
    engine()->pushUiEvent(e);
}

// source < 0 clears the row. dest: param id, 1000 = morph X, 1001 = morph Y.
JNIEXPORT void JNICALL JNI_FN(nativeSetModRoute)(JNIEnv*, jobject, jint row, jint source, jint dest, jfloat amount) {
    mw::Event e;
    e.type = mw::EventType::SetModRoute;
    e.data1 = static_cast<uint8_t>(row);
    e.data2 = source < 0 ? 255 : static_cast<uint8_t>(source);
    e.value = dest;
    e.fvalue = amount;
    engine()->pushUiEvent(e);
}

// targetType < 0 cancels learning.
JNIEXPORT void JNICALL JNI_FN(nativeSetLearn)(JNIEnv*, jobject, jint targetType, jint targetId) {
    mw::Event e;
    e.type = mw::EventType::SetLearn;
    e.data2 = targetType < 0 ? mw::kNoTarget : static_cast<uint8_t>(targetType);
    e.value = targetId;
    engine()->pushUiEvent(e);
}

// targetType < 0 clears the mapping of this CC.
JNIEXPORT void JNICALL JNI_FN(nativeSetCcMap)(JNIEnv*, jobject, jint cc, jint targetType, jint targetId) {
    mw::Event e;
    e.type = mw::EventType::SetCcMap;
    e.data1 = static_cast<uint8_t>(cc & 0x7F);
    e.data2 = targetType < 0 ? mw::kNoTarget : static_cast<uint8_t>(targetType);
    e.value = targetId;
    engine()->pushUiEvent(e);
}

// Drains engine->UI updates as flat groups of 5 floats: kind, id, value, cc, targetType.
JNIEXPORT jfloatArray JNICALL JNI_FN(nativePollUpdates)(JNIEnv* env, jobject) {
    static thread_local std::vector<float> buf;
    buf.clear();
    mw::UiUpdate u;
    while (buf.size() < 5 * 256 && engine()->core().popUiUpdate(u)) {
        buf.insert(buf.end(), {static_cast<float>(u.kind), static_cast<float>(u.id), u.value,
                               static_cast<float>(u.cc), static_cast<float>(u.targetType)});
    }
    jfloatArray arr = env->NewFloatArray(static_cast<jsize>(buf.size()));
    if (!buf.empty()) env->SetFloatArrayRegion(arr, 0, static_cast<jsize>(buf.size()), buf.data());
    return arr;
}

JNIEXPORT jfloatArray JNICALL JNI_FN(nativeGetViz)(JNIEnv* env, jobject) {
    float v[mw::SynthCore::VizCount];
    for (int i = 0; i < mw::SynthCore::VizCount; ++i) v[i] = engine()->core().viz(i);
    jfloatArray arr = env->NewFloatArray(mw::SynthCore::VizCount);
    env->SetFloatArrayRegion(arr, 0, mw::SynthCore::VizCount, v);
    return arr;
}

// One cycle of osc 1 (plus osc 2 at its octave ratio) as currently set, normalised to ±1.
JNIEXPORT jfloatArray JNICALL JNI_FN(nativeGetWaveform)(JNIEnv* env, jobject, jint points) {
    using C = mw::SynthCore;
    C& core = engine()->core();
    const mw::WavetableBank& bank = core.bank();
    const auto table = [&](float idx) -> const mw::Wavetable& {
        return bank.get(std::clamp(static_cast<int>(idx), 0, bank.size() - 1));
    };
    const mw::Wavetable& t1 = table(core.viz(C::VizOsc1Table));
    const mw::Wavetable& t2 = table(core.viz(C::VizOsc2Table));
    const float l1 = core.viz(C::VizOsc1Level), l2 = core.viz(C::VizOsc2Level);
    const float p1 = core.viz(C::VizOsc1Pos), p2 = core.viz(C::VizOsc2Pos);
    const float ratio = std::exp2(core.viz(C::VizOsc2Oct) - core.viz(C::VizOsc1Oct));
    std::vector<float> out(std::max(points, 2));
    float peak = 1e-6f;
    for (size_t i = 0; i < out.size(); ++i) {
        const float ph = static_cast<float>(i) / static_cast<float>(out.size() - 1);
        float s = 0.f;
        if (l1 > 0.f) s += l1 * t1.sampleAt(p1, ph);
        if (l2 > 0.f) s += l2 * t2.sampleAt(p2, ph * ratio);
        out[i] = s;
        peak = std::max(peak, std::fabs(s));
    }
    for (float& s : out) s /= peak;
    jfloatArray arr = env->NewFloatArray(static_cast<jsize>(out.size()));
    env->SetFloatArrayRegion(arr, 0, static_cast<jsize>(out.size()), out.data());
    return arr;
}

JNIEXPORT void JNICALL JNI_FN(nativeAllNotesOff)(JNIEnv*, jobject) {
    mw::Event e;
    e.type = mw::EventType::AllNotesOff;
    engine()->pushUiEvent(e);
}

// One line per parameter: id \t key \t name \t min \t max \t default \t stepped \t curve \t unit
JNIEXPORT jstring JNICALL JNI_FN(nativeGetParamTable)(JNIEnv* env, jobject) {
    std::string out;
    for (int i = 0; i < mw::kParamCount; ++i) {
        const mw::ParamInfo& p = mw::kParamInfo[i];
        out += std::to_string(i) + '\t' + p.key + '\t' + p.name + '\t' + std::to_string(p.min) + '\t' +
               std::to_string(p.max) + '\t' + std::to_string(p.def) + '\t' + (p.stepped ? "1" : "0") + '\t' +
               std::to_string(p.curve) + '\t' + p.unit + '\n';
    }
    return env->NewStringUTF(out.c_str());
}

JNIEXPORT jobjectArray JNICALL JNI_FN(nativeGetWavetableNames)(JNIEnv* env, jobject) {
    const mw::WavetableBank& bank = engine()->bank();
    jclass stringClass = env->FindClass("java/lang/String");
    jobjectArray arr = env->NewObjectArray(bank.size(), stringClass, nullptr);
    for (int i = 0; i < bank.size(); ++i) {
        jstring s = env->NewStringUTF(bank.get(i).name().c_str());
        env->SetObjectArrayElement(arr, i, s);
        env->DeleteLocalRef(s);
    }
    return arr;
}

JNIEXPORT jfloatArray JNICALL JNI_FN(nativeGetStats)(JNIEnv* env, jobject) {
    const mw::EngineStats s = engine()->stats();
    const float values[] = {s.sampleRate, s.framesPerBurst, s.bufferSize, s.bufferCapacity,
                            s.exclusive,  s.aaudio,         s.latencyMs,  s.xruns,
                            s.cpuLoad,    s.midiEvents,     s.activeNote, s.running,
                            s.activeVoices};
    constexpr jsize n = sizeof(values) / sizeof(values[0]);
    jfloatArray arr = env->NewFloatArray(n);
    env->SetFloatArrayRegion(arr, 0, n, values);
    return arr;
}

JNIEXPORT jboolean JNICALL JNI_FN(nativeOpenMidi)(JNIEnv* env, jobject, jobject midiDevice, jint port) {
    return engine()->midi().open(env, midiDevice, port) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL JNI_FN(nativeCloseMidi)(JNIEnv*, jobject) { engine()->midi().close(); }

}  // extern "C"
