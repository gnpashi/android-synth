#include "SynthCore.h"

#include <algorithm>
#include <cmath>

namespace mw {

SynthCore::SynthCore() {
    bank_.build();
    for (Voice& v : voices_) v.setBank(&bank_);
    bend_.snap(0.f);
    modWheel_.snap(0.f);
    pressure_.snap(0.f);
    modeWeight_[0].snap(1.f);
    modeWeight_[1].snap(0.f);
    modeWeight_[2].snap(0.f);
    for (int s = 0; s < Lfo::kShapes; ++s) lfoShapeW_[s].snap(s == 0 ? 1.f : 0.f);
    for (int d = 0; d < 4; ++d) lfoDestW_[d].snap(d == 0 ? 1.f : 0.f);
    for (auto& snap : snapshots_) {
        for (int i = 0; i < kParamCount; ++i) snap[i] = kParamInfo[i].def;
    }
    prepare(48000.f);
}

void SynthCore::applyMorph(float x, float y) {
    x = std::clamp(x, 0.f, 1.f);
    y = std::clamp(y, 0.f, 1.f);
    const float w[kSnapshots] = {(1.f - x) * (1.f - y), x * (1.f - y), (1.f - x) * y, x * y};
    int nearest = 0;
    for (int c = 1; c < kSnapshots; ++c) {
        if (w[c] > w[nearest]) nearest = c;
    }
    std::copy(w, w + kSnapshots, morphW_);
    for (int id = 0; id < kParamCount; ++id) {
        if (!isMorphable(id)) continue;
        const ParamInfo& p = kParamInfo[id];
        if (p.stepped) {
            // The base value (nearest corner) is what the UI shows; the sound itself crossfades
            // between the corners' values via steppedWeights() / oscLayers().
            params_.setBase(id, snapshots_[nearest][id]);
            fromMorph_[id] = true;
        } else {
            float n = 0.f;
            for (int c = 0; c < kSnapshots; ++c) n += w[c] * toNormalized(p, snapshots_[c][id]);
            params_.setBase(id, fromNormalized(p, n));
        }
    }
}

int SynthCore::cornerStepped(int id, int corner) const {
    const ParamInfo& p = kParamInfo[id];
    float v = snapshots_[corner][id];
    if (offsets_[id] != 0.f) v = fromNormalized(p, toNormalized(p, v) + offsets_[id]);  // macros still apply
    return static_cast<int>(std::round(std::clamp(v, p.min, p.max)));
}

void SynthCore::steppedWeights(ParamId pid, float* out, int count) const {
    std::fill(out, out + count, 0.f);
    const int id = static_cast<int>(pid);
    if (fromMorph_[id]) {
        for (int c = 0; c < kSnapshots; ++c) {
            const int v = std::clamp(cornerStepped(id, c), 0, count - 1);
            out[v] += morphW_[c];
        }
    } else {
        out[std::clamp(params_.stepped(pid), 0, count - 1)] = 1.f;
    }
}

void SynthCore::oscLayers(ParamId table, ParamId octave, BlockContext::OscLayers& L) const {
    const int t = static_cast<int>(table), o = static_cast<int>(octave);
    if (fromMorph_[t] && fromMorph_[o]) {
        for (int c = 0; c < kSnapshots; ++c) {
            L.table[c] = cornerStepped(t, c);
            L.octave[c] = cornerStepped(o, c);
            L.weight[c] = morphW_[c];
        }
        // Corners with identical table+octave share one layer (saves CPU, keeps phase coherent).
        for (int c = 1; c < kSnapshots; ++c) {
            for (int d = 0; d < c; ++d) {
                if (L.table[d] == L.table[c] && L.octave[d] == L.octave[c]) {
                    L.weight[d] += L.weight[c];
                    L.weight[c] = 0.f;
                    break;
                }
            }
        }
    } else {
        for (int c = 0; c < kSnapshots; ++c) {
            L.table[c] = params_.stepped(table);
            L.octave[c] = params_.stepped(octave);
            L.weight[c] = c == 0 ? 1.f : 0.f;
        }
    }
}

void SynthCore::recomputeMacroOffsets() {
    std::fill(offsets_, offsets_ + kParamCount, 0.f);
    for (const MacroSlot& slot : macros_) {
        if (slot.value == 0.f) continue;
        for (const MacroAssign& a : slot.assigns) {
            if (a.param >= 0 && a.param < kParamCount) offsets_[a.param] += slot.value * a.amount;
        }
    }
    params_.setOffsets(offsets_);
}

void SynthCore::prepare(float sampleRate) {
    sampleRate_ = sampleRate;
    params_.setSampleRate(sampleRate);
    for (Voice& v : voices_) v.setSampleRate(sampleRate);
    lfo_.setSampleRate(sampleRate);
    delay_.prepare(sampleRate, 2.1f);
    reverb_.prepare(sampleRate);
}

bool SynthCore::allFinite(const float* x, int n) {
    float acc = 0.f;
    for (int i = 0; i < n; ++i) acc += x[i] * 0.f;  // NaN or Inf anywhere makes acc NaN
    return std::isfinite(acc);
}

void SynthCore::reportNonFinite(int stage) {
    nonFiniteStage_.store(stage, std::memory_order_relaxed);
    nonFiniteCount_.fetch_add(1, std::memory_order_relaxed);
}
void SynthCore::renderBlock(float* left, float* right, int n) {
    std::fill(left, left + n, 0.f);
    params_.beginBlock(n);
    const float coef = blockCoef(n, 0.008f, sampleRate_);
    bend_.begin(n, coef);
    modWheel_.begin(n, coef);
    pressure_.begin(n, coef);

    BlockContext ctx;

    // Stepped parameters are weight distributions so they morph (and switch) without jumps.
    oscLayers(ParamId::Osc1Table, ParamId::Osc1Octave, ctx.osc[0]);
    oscLayers(ParamId::Osc2Table, ParamId::Osc2Octave, ctx.osc[1]);

    float modeTarget[3];
    steppedWeights(ParamId::FilterMode, modeTarget, 3);
    for (int m = 0; m < 3; ++m) {
        modeWeight_[m].target = modeTarget[m];
        modeWeight_[m].begin(n, coef);
        ctx.modeStart[m] = modeWeight_[m].start;
        ctx.modeInc[m] = modeWeight_[m].inc;
    }
    float shapeTarget[Lfo::kShapes];
    steppedWeights(ParamId::LfoShape, shapeTarget, Lfo::kShapes);
    float shapeW[Lfo::kShapes];
    for (int s = 0; s < Lfo::kShapes; ++s) {
        lfoShapeW_[s].target = shapeTarget[s];
        lfoShapeW_[s].begin(n, coef);
        shapeW[s] = lfoShapeW_[s].end();
    }
    float destTarget[4];
    steppedWeights(ParamId::LfoDest, destTarget, 4);
    for (int d = 0; d < 4; ++d) {
        lfoDestW_[d].target = destTarget[d];
        lfoDestW_[d].begin(n, coef);
        ctx.lfoDestW[d] = lfoDestW_[d].end();
    }
    const float range = static_cast<float>(params_.stepped(ParamId::PitchBendRange));
    ctx.bendStart = bend_.start * range;
    ctx.bendEnd = bend_.end() * range;
    ctx.pressureStart = pressure_.start;
    ctx.pressureInc = pressure_.inc;

    // LFO (global). The mod wheel adds depth on top of the Depth knob.
    float lfoBuf[kMaxBlock];
    for (int i = 0; i < n; ++i) {
        const float depth = std::min(1.f, params_.at(ParamId::LfoDepth, i) + modWheel_.at(i));
        lfoBuf[i] = lfo_.next(params_.at(ParamId::LfoRate, i), shapeW) * depth;
    }
    ctx.lfo = lfoBuf;
    ctx.lfoDepth = std::min(1.f, params_.end(ParamId::LfoDepth) + modWheel_.end());

    int active = 0;
    for (Voice& v : voices_) {
        if (!v.isActive()) continue;
        v.render(left, n, params_, ctx);
        if (!allFinite(left, n)) {
            reportNonFinite(1);
            v.kill();
            std::fill(left, left + n, 0.f);
        }
        ++active;
    }
    activeVoices_.store(active, std::memory_order_relaxed);

    // Voices are mono; effects make it stereo.
    for (int i = 0; i < n; ++i) {
        left[i] *= 0.5f;  // polyphony headroom
        right[i] = left[i];
    }

    const ParamStore& p = params_;
    delay_.process(left, right, n,
                   [&p](int i) { return p.at(ParamId::DelayTime, i); },
                   [&p](int i) { return p.at(ParamId::DelayFeedback, i); },
                   [&p](int i) { return p.at(ParamId::DelayMix, i); });
    if (!allFinite(left, n) || !allFinite(right, n)) {
        reportNonFinite(2);
        delay_.clear();
        std::fill(left, left + n, 0.f);
        std::fill(right, right + n, 0.f);
    }
    reverb_.process(left, right, n, p.end(ParamId::ReverbSize), p.end(ParamId::ReverbDamp),
                    [&p](int i) { return p.at(ParamId::ReverbMix, i); });
    if (!allFinite(left, n) || !allFinite(right, n)) {
        reportNonFinite(3);
        reverb_.clear();
        std::fill(left, left + n, 0.f);
        std::fill(right, right + n, 0.f);
    }

    for (int i = 0; i < n; ++i) {
        const float v = params_.at(ParamId::MasterVolume, i);
        const float g = v * v;  // perceptual volume curve
        left[i] = std::tanh(left[i] * g);  // soft safety clip
        right[i] = std::tanh(right[i] * g);
    }
    publishViz();
}

void SynthCore::handleEvent(const Event& e) {
    switch (e.type) {
        case EventType::NoteOn: noteOn(e.data1, e.data2); break;
        case EventType::NoteOff: noteOff(e.data1); break;
        case EventType::PitchBend:
            bend_.target = std::clamp((static_cast<float>(e.value) - 8192.f) / 8192.f, -1.f, 1.f);
            break;
        case EventType::ChannelPressure: pressure_.target = e.data2 / 127.f; break;
        case EventType::ControlChange: handleControlChange(e.data1 & 0x7F, e.data2 & 0x7F); break;
        case EventType::SetLearn:
            learnType_ = e.data2;
            learnId_ = e.value;
            break;
        case EventType::SetCcMap:
            ccMap_[e.data1 & 0x7F] = {e.data2, e.value};
            break;
        case EventType::SetParam:
            params_.setBase(e.value, e.fvalue);
            if (e.value >= 0 && e.value < kParamCount) fromMorph_[e.value] = false;  // knob edit wins
            lastParamId_.store(e.value, std::memory_order_relaxed);
            break;
        case EventType::SetSnapshotValue:
            if (e.data1 < kSnapshots && e.value >= 0 && e.value < kParamCount) {
                snapshots_[e.data1][e.value] = e.fvalue;
            }
            break;
        case EventType::SetMorph:
            morphX_ = e.fvalue;
            morphY_ = e.fvalue2;
            applyMorph(morphX_, morphY_);
            break;
        case EventType::SetMacro:
            if (e.data1 < kMacroSlots) {
                macros_[e.data1].value = std::clamp(e.fvalue, 0.f, 1.f);
                recomputeMacroOffsets();
            }
            break;
        case EventType::SetMacroAssign:
            if (e.data1 < kMacroSlots && e.data2 < kMacroAssigns) {
                MacroAssign& a = macros_[e.data1].assigns[e.data2];
                a.param = e.value;
                a.amount = std::clamp(e.fvalue, -1.f, 1.f);
                recomputeMacroOffsets();
            }
            break;
        case EventType::AllNotesOff: allNotesOff(); break;
    }
}

// ---------------------------------------------------------------- MIDI CC

void SynthCore::handleControlChange(int cc, int value) {
    ccSeen_[cc].fetch_add(1, std::memory_order_relaxed);

    // Sustain and channel-mode messages (120+) are never learnable.
    const bool learnable = cc != 64 && cc < 120;
    if (learnable && learnType_ != kNoTarget) {
        // A CC drives one target; drop any other CC already mapped to the same target.
        for (CcMap& m : ccMap_) {
            if (m.type == learnType_ && m.id == learnId_) m.type = kNoTarget;
        }
        ccMap_[cc] = {learnType_, learnId_};
        UiUpdate u;
        u.kind = UiUpdate::Learned;
        u.cc = static_cast<uint8_t>(cc);
        u.targetType = learnType_;
        u.id = learnId_;
        uiUpdates_.push(u);
        learnType_ = kNoTarget;
    }
    if (learnable && ccMap_[cc].type != kNoTarget) {
        applyMappedCc(cc, value);  // a mapping overrides the built-in meaning (e.g. mod wheel)
        return;
    }
    switch (cc) {
        case 1: modWheel_.target = value / 127.f; break;
        case 64: setSustain(value >= 64); break;
        case 120:  // all sound off
            allNotesOff();
            for (Voice& v : voices_) v.kill();
            break;
        case 123: allNotesOff(); break;
        default: break;
    }
}

void SynthCore::applyMappedCc(int cc, int value) {
    const CcMap m = ccMap_[cc];
    const float v = static_cast<float>(value) / 127.f;
    UiUpdate u;
    u.id = m.id;
    switch (m.type) {
        case kTargetParam:
            if (m.id < 0 || m.id >= kParamCount) return;
            params_.setBase(m.id, fromNormalized(kParamInfo[m.id], v));
            fromMorph_[m.id] = false;
            u.kind = UiUpdate::Param;
            u.value = params_.base(m.id);
            break;
        case kTargetMacro:
            if (m.id < 0 || m.id >= kMacroSlots) return;
            macros_[m.id].value = m.id >= 4 ? (value >= 64 ? 1.f : 0.f) : v;  // holds are on/off
            recomputeMacroOffsets();
            u.kind = UiUpdate::Macro;
            u.value = macros_[m.id].value;
            break;
        case kTargetMorphX:
            morphX_ = v;
            applyMorph(morphX_, morphY_);
            u.kind = UiUpdate::MorphX;
            u.value = v;
            break;
        case kTargetMorphY:
            morphY_ = v;
            applyMorph(morphX_, morphY_);
            u.kind = UiUpdate::MorphY;
            u.value = v;
            break;
        default: return;
    }
    uiUpdates_.push(u);  // if the UI is slow and the queue is full, the knob just lags
}

void SynthCore::publishViz() {
    const auto set = [this](int i, float v) { viz_[i].store(v, std::memory_order_relaxed); };
    const ParamStore& p = params_;
    set(VizOsc1Table, static_cast<float>(p.stepped(ParamId::Osc1Table)));
    set(VizOsc1Pos, p.end(ParamId::Osc1Position));
    set(VizOsc1Level, p.end(ParamId::Osc1Level));
    set(VizOsc1Oct, static_cast<float>(p.stepped(ParamId::Osc1Octave)));
    set(VizOsc2Table, static_cast<float>(p.stepped(ParamId::Osc2Table)));
    set(VizOsc2Pos, p.end(ParamId::Osc2Position));
    set(VizOsc2Level, p.end(ParamId::Osc2Level));
    set(VizOsc2Oct, static_cast<float>(p.stepped(ParamId::Osc2Octave)));
    set(VizCutoff, p.end(ParamId::FilterCutoff));
    set(VizReso, p.end(ParamId::FilterResonance));
    set(VizMode, static_cast<float>(p.stepped(ParamId::FilterMode)));
    set(VizDrive, p.end(ParamId::FilterDrive));
}

// ---------------------------------------------------------------- voice allocation

void SynthCore::noteOn(int note, int velocity) {
    const uint32_t age = ++ageCounter_;
    activeNote_.store(note, std::memory_order_relaxed);

    // 1. Same key still sounding (released, sustained or stealing): retrigger that voice.
    for (Voice& v : voices_) {
        if (v.isActive() && v.note() == note) {
            v.start(note, velocity, age);
            return;
        }
    }
    // 2. A free voice.
    for (Voice& v : voices_) {
        if (!v.isActive()) {
            v.start(note, velocity, age);
            return;
        }
    }
    // 3. Steal: oldest releasing voice, else oldest sustained-only voice, else oldest held voice.
    Voice* victim = nullptr;
    auto pick = [&](auto pred) {
        for (Voice& v : voices_) {
            if (pred(v) && (!victim || v.age() < victim->age())) victim = &v;
        }
    };
    pick([](const Voice& v) { return v.isReleasing(); });
    if (!victim) pick([](const Voice& v) { return !v.held(); });
    if (!victim) pick([](const Voice&) { return true; });
    victim->steal(note, velocity, age);
}

void SynthCore::noteOff(int note) {
    for (Voice& v : voices_) {
        if (v.isActive() && v.note() == note && v.held()) {
            if (sustain_) {
                v.setHeld(false);
                v.setSustained(true);
            } else {
                v.release();
            }
        }
    }
    if (activeNote_.load(std::memory_order_relaxed) == note) activeNote_.store(-1, std::memory_order_relaxed);
}

void SynthCore::setSustain(bool on) {
    if (sustain_ && !on) {
        for (Voice& v : voices_) {
            if (v.sustained() && !v.held()) v.release();
        }
    }
    sustain_ = on;
}

void SynthCore::allNotesOff() {
    sustain_ = false;
    for (Voice& v : voices_) {
        if (v.isActive()) v.release();
    }
    activeNote_.store(-1, std::memory_order_relaxed);
}

}  // namespace mw
