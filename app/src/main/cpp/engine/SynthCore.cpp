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
    for (int s = 0; s < Lfo::kShapes; ++s) lfoShapeW_[s].snap(s == 0 ? 1.f : 0.f);
    for (int d = 0; d < 4; ++d) lfoDestW_[d].snap(d == 0 ? 1.f : 0.f);
    for (int c = 0; c < kSnapshots; ++c) {
        for (int i = 0; i < kParamCount; ++i) {
            snapshots_[c][i] = kParamInfo[i].def;
            snapNorm_[c][i] = toNormalized(kParamInfo[i], kParamInfo[i].def);
        }
    }
    prepare(48000.f);
}

void SynthCore::prepare(float sampleRate) {
    sampleRate_ = sampleRate;
    params_.setSampleRate(sampleRate);
    for (Voice& v : voices_) v.setSampleRate(sampleRate);
    lfo_.setSampleRate(sampleRate);
    delay_.prepare(sampleRate, 2.1f);
    reverb_.prepare(sampleRate);
}

// ---------------------------------------------------------------- morph & macros

void SynthCore::cornerWeights(float x, float y, float* w) {
    x = std::clamp(x, 0.f, 1.f);
    y = std::clamp(y, 0.f, 1.f);
    w[0] = (1.f - x) * (1.f - y);
    w[1] = x * (1.f - y);
    w[2] = (1.f - x) * y;
    w[3] = x * y;
}

void SynthCore::applyMorph(float x, float y) {
    cornerWeights(x, y, morphW_);
    int nearest = 0;
    for (int c = 1; c < kSnapshots; ++c) {
        if (morphW_[c] > morphW_[nearest]) nearest = c;
    }
    for (int id = 0; id < kParamCount; ++id) {
        if (!isMorphable(id)) continue;
        const ParamInfo& p = kParamInfo[id];
        if (p.stepped) {
            // The base value (nearest corner) is what the UI shows; the sound itself crossfades
            // between the corners' values (see oscLayers / steppedWeights).
            params_.setBase(id, snapshots_[nearest][id]);
        } else {
            float n = 0.f;
            for (int c = 0; c < kSnapshots; ++c) n += morphW_[c] * snapNorm_[c][id];
            params_.setBase(id, fromNormalized(p, n));
        }
        fromMorph_[id] = true;
    }
}

void SynthCore::recomputeMacroOffsets() {
    std::fill(macroOffsets_, macroOffsets_ + kParamCount, 0.f);
    for (const MacroSlot& slot : macros_) {
        if (slot.value == 0.f) continue;
        for (const MacroAssign& a : slot.assigns) {
            if (a.param >= 0 && a.param < kParamCount) macroOffsets_[a.param] += slot.value * a.amount;
        }
    }
    // Applied to the ParamStore in updateGlobalModulation() together with the matrix.
}

// Global (non per-note) matrix sources, macros -> offsets of the global ParamStore.
void SynthCore::updateGlobalModulation(float lfoValue) {
    float src[kSourceCount] = {};
    src[SrcModWheel] = modWheel_.end();
    src[SrcAftertouch] = pressure_.end();
    src[SrcLfo] = lfoValue;
    src[SrcBend] = bend_.end();

    std::fill(matrixOffsets_, matrixOffsets_ + kParamCount, 0.f);
    matrixMorphDx_ = matrixMorphDy_ = 0.f;
    src[SrcVelocity] = lastVelocity_;
    src[SrcKey] = lastKey_;
    for (const ModRoute& r : routes_) {
        if (r.source >= kSourceCount) continue;
        // Per-note sources act inside each voice; on global params (effects, LFO...) they use
        // the most recent note instead.
        const bool perNote = r.source == SrcVelocity || r.source == SrcKey;
        if (perNote && (r.dest >= kParamCount || r.dest < 0 || isVoiceParam(r.dest))) continue;
        const float v = src[r.source] * r.amount;
        if (r.dest == kDestMorphX) matrixMorphDx_ += v;
        else if (r.dest == kDestMorphY) matrixMorphDy_ += v;
        else if (r.dest >= 0 && r.dest < kParamCount) matrixOffsets_[r.dest] += v;
    }
    for (int i = 0; i < kParamCount; ++i) totalOffsets_[i] = macroOffsets_[i] + matrixOffsets_[i];
    params_.setOffsets(totalOffsets_);
}

int SynthCore::cornerStepped(int id, int corner, float extraOffset) const {
    const ParamInfo& p = kParamInfo[id];
    float v = snapshots_[corner][id];
    const float off = totalOffsets_[id] + extraOffset;  // macros / matrix still apply per corner
    if (off != 0.f) v = fromNormalized(p, toNormalized(p, v) + off);
    return static_cast<int>(std::round(std::clamp(v, p.min, p.max)));
}

void SynthCore::steppedWeights(ParamId pid, const float* cornerW, float extraOffset, float* out, int count) const {
    std::fill(out, out + count, 0.f);
    const int id = static_cast<int>(pid);
    if (fromMorph_[id]) {
        for (int c = 0; c < kSnapshots; ++c) {
            out[std::clamp(cornerStepped(id, c, extraOffset), 0, count - 1)] += cornerW[c];
        }
    } else {
        float v = params_.target(id);
        if (extraOffset != 0.f) v = fromNormalized(kParamInfo[id], toNormalized(kParamInfo[id], v) + extraOffset);
        out[std::clamp(static_cast<int>(std::round(v)), 0, count - 1)] = 1.f;
    }
}

void SynthCore::oscLayers(ParamId table, ParamId octave, const float* cornerW, const float* extra,
                          VoiceShape::OscLayers& L) const {
    const int t = static_cast<int>(table), o = static_cast<int>(octave);
    if (fromMorph_[t] && fromMorph_[o]) {
        for (int c = 0; c < kSnapshots; ++c) {
            L.table[c] = cornerStepped(t, c, extra[t]);
            L.octave[c] = cornerStepped(o, c, extra[o]);
            L.weight[c] = cornerW[c];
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
        const auto value = [&](int id) {
            float v = params_.target(id);
            if (extra[id] != 0.f) v = fromNormalized(kParamInfo[id], toNormalized(kParamInfo[id], v) + extra[id]);
            return static_cast<int>(std::round(v));
        };
        for (int c = 0; c < kSnapshots; ++c) {
            L.table[c] = value(t);
            L.octave[c] = value(o);
            L.weight[c] = c == 0 ? 1.f : 0.f;
        }
    }
}

// Per-voice parameter set: the global values plus this note's matrix modulation, including its
// own position on the morph pad (e.g. velocity -> morph X puts hard-hit notes nearer corner B).
void SynthCore::computeVoice(Voice& v, float* targets) {
    float extra[kParamCount] = {};
    float dx = matrixMorphDx_, dy = matrixMorphDy_;
    bool anyExtra = false;
    for (const ModRoute& r : routes_) {
        float s;
        if (r.source == SrcVelocity) s = v.velocity();
        else if (r.source == SrcKey) s = std::clamp((static_cast<float>(v.note()) - 60.f) / 24.f, -1.f, 1.f);
        else continue;
        const float m = s * r.amount;
        if (r.dest == kDestMorphX) dx += m;
        else if (r.dest == kDestMorphY) dy += m;
        else if (r.dest >= 0 && r.dest < kParamCount) {
            extra[r.dest] += m;
            anyExtra = true;
        }
    }

    const bool ownMorph = dx != 0.f || dy != 0.f;
    float w[kSnapshots];
    if (ownMorph) cornerWeights(morphX_ + dx, morphY_ + dy, w);
    else std::copy(morphW_, morphW_ + kSnapshots, w);

    for (int id = 0; id < kParamCount; ++id) {
        const ParamInfo& p = kParamInfo[id];
        float t = params_.target(id);
        if (ownMorph && fromMorph_[id] && !p.stepped && isMorphable(id)) {
            float n = 0.f;
            for (int c = 0; c < kSnapshots; ++c) n += w[c] * snapNorm_[c][id];
            t = fromNormalized(p, n + totalOffsets_[id] + extra[id]);
        } else if (anyExtra && extra[id] != 0.f) {
            t = fromNormalized(p, toNormalized(p, t) + extra[id]);
        }
        targets[id] = t;
    }
    v.setParamTargets(targets);

    VoiceShape& shape = v.shape();
    oscLayers(ParamId::Osc1Table, ParamId::Osc1Octave, w, extra, shape.osc[0]);
    oscLayers(ParamId::Osc2Table, ParamId::Osc2Octave, w, extra, shape.osc[1]);
    steppedWeights(ParamId::FilterMode, w, extra[static_cast<int>(ParamId::FilterMode)], shape.filterMode, 3);
}

// ---------------------------------------------------------------- render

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
    const float coef = blockCoef(n, 0.008f, sampleRate_);
    bend_.begin(n, coef);
    modWheel_.begin(n, coef);
    pressure_.begin(n, coef);

    // Switching poly/mono/legato releases everything so no voice is left hanging.
    const int mode = params_.stepped(ParamId::VoiceMode);
    if (mode != lastMode_) {
        allNotesOff();
        lastMode_ = mode;
    }

    // LFO shape and destination are weight mixes of the corners, so they morph too.
    float shapeTarget[Lfo::kShapes];
    steppedWeights(ParamId::LfoShape, morphW_, 0.f, shapeTarget, Lfo::kShapes);
    float shapeW[Lfo::kShapes];
    for (int s = 0; s < Lfo::kShapes; ++s) {
        lfoShapeW_[s].target = shapeTarget[s];
        lfoShapeW_[s].begin(n, coef);
        shapeW[s] = lfoShapeW_[s].end();
    }

    // Raw LFO (before depth): matrix source, and (x depth) the LFO's own destination.
    float lfoBuf[kMaxBlock];
    for (int i = 0; i < n; ++i) lfoBuf[i] = lfo_.next(params_.at(ParamId::LfoRate, i), shapeW);

    updateGlobalModulation(lfoBuf[n - 1]);
    params_.beginBlock(n);

    BlockContext ctx;
    const float range = static_cast<float>(params_.stepped(ParamId::PitchBendRange));
    ctx.bendStart = bend_.start * range;
    ctx.bendEnd = bend_.end() * range;
    for (int i = 0; i < n; ++i) lfoBuf[i] *= params_.at(ParamId::LfoDepth, i);
    ctx.lfo = lfoBuf;
    ctx.lfoDepth = params_.end(ParamId::LfoDepth);
    float destTarget[4];
    steppedWeights(ParamId::LfoDest, morphW_, 0.f, destTarget, 4);
    for (int d = 0; d < 4; ++d) {
        lfoDestW_[d].target = destTarget[d];
        lfoDestW_[d].begin(n, coef);
        ctx.lfoDestW[d] = lfoDestW_[d].end();
    }

    float targets[kParamCount];
    int active = 0;
    for (Voice& v : voices_) {
        if (!v.isActive()) continue;
        computeVoice(v, targets);
        v.render(left, n, ctx);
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

// ---------------------------------------------------------------- events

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
        case EventType::SetCcMap: ccMap_[e.data1 & 0x7F] = {e.data2, e.value}; break;
        case EventType::SetParam:
            params_.setBase(e.value, e.fvalue);
            if (e.value >= 0 && e.value < kParamCount) fromMorph_[e.value] = false;  // knob edit wins
            lastParamId_.store(e.value, std::memory_order_relaxed);
            break;
        case EventType::SetSnapshotValue:
            if (e.data1 < kSnapshots && e.value >= 0 && e.value < kParamCount) {
                snapshots_[e.data1][e.value] = e.fvalue;
                snapNorm_[e.data1][e.value] = toNormalized(kParamInfo[e.value], e.fvalue);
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
        case EventType::SetModRoute:
            if (e.data1 < kModRoutes) {
                ModRoute& r = routes_[e.data1];
                r.source = e.data2;
                r.dest = e.value;
                r.amount = std::clamp(e.fvalue, -1.f, 1.f);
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
        case 1: modWheel_.target = value / 127.f; break;  // a matrix source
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

// ---------------------------------------------------------------- notes

float SynthCore::applyVelocityCurve(int velocity) const {
    // Curve > 0: soft touch reaches loud values sooner; < 0: you need to hit harder.
    const float curve = params_.target(static_cast<int>(ParamId::VelocityCurve));
    const float v = std::clamp(static_cast<float>(velocity) / 127.f, 0.f, 1.f);
    return std::pow(v, std::exp2(-1.5f * curve));
}

void SynthCore::noteOn(int note, int velocity) {
    const uint32_t age = ++ageCounter_;
    activeNote_.store(note, std::memory_order_relaxed);
    const float vel = applyVelocityCurve(velocity);
    lastVelocity_ = vel;
    lastKey_ = std::clamp((static_cast<float>(note) - 60.f) / 24.f, -1.f, 1.f);
    if (params_.stepped(ParamId::VoiceMode) == Poly) {
        polyNoteOn(note, vel, age, glideOn() ? lastPitch_ : NAN);
    } else {
        monoNoteOn(note, vel, age);
    }
    lastPitch_ = static_cast<float>(note);
}

void SynthCore::polyNoteOn(int note, float vel, uint32_t age, float glideFrom) {
    // 1. Same key still sounding (released, sustained or stealing): retrigger that voice.
    for (Voice& v : voices_) {
        if (v.isActive() && v.note() == note) {
            v.start(note, vel, age, glideFrom);
            return;
        }
    }
    // 2. A free voice.
    for (Voice& v : voices_) {
        if (!v.isActive()) {
            v.start(note, vel, age, glideFrom);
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
    victim->steal(note, vel, age, glideFrom);
}

void SynthCore::monoNoteOn(int note, float vel, uint32_t age) {
    // Key stack, last-note priority.
    for (int i = 0; i < stackCount_; ++i) {
        if (stack_[i] == note) {
            std::copy(stack_ + i + 1, stack_ + stackCount_, stack_ + i);
            --stackCount_;
            break;
        }
    }
    if (stackCount_ == 16) {
        std::copy(stack_ + 1, stack_ + stackCount_, stack_);
        --stackCount_;
    }
    const bool overlapping = stackCount_ > 0;
    stack_[stackCount_++] = note;

    Voice& v = voices_[0];
    const bool legato = params_.stepped(ParamId::VoiceMode) == Legato;
    if (legato && overlapping && v.isActive()) {
        v.legatoTo(note, vel);  // slide, no envelope retrigger
    } else {
        // Mono: retrigger envelopes (from their current level, so no click); glide from where we are.
        const float from = v.isActive() ? v.pitch() : lastPitch_;
        v.start(note, vel, age, glideOn() ? from : NAN);
    }
}

void SynthCore::noteOff(int note) {
    if (params_.stepped(ParamId::VoiceMode) != Poly) {
        for (int i = 0; i < stackCount_; ++i) {
            if (stack_[i] == note) {
                std::copy(stack_ + i + 1, stack_ + stackCount_, stack_ + i);
                --stackCount_;
                break;
            }
        }
        Voice& v = voices_[0];
        if (stackCount_ > 0) {
            const int top = stack_[stackCount_ - 1];
            if (top != v.note()) v.legatoTo(top, v.velocity());  // back to the still-held key
            activeNote_.store(top, std::memory_order_relaxed);
        } else if (v.note() == note || !v.held()) {
            if (sustain_) {
                v.setHeld(false);
                v.setSustained(true);
            } else {
                v.release();
            }
            activeNote_.store(-1, std::memory_order_relaxed);
        }
        return;
    }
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
    stackCount_ = 0;
    for (Voice& v : voices_) {
        if (v.isActive()) v.release();
    }
    activeNote_.store(-1, std::memory_order_relaxed);
}

}  // namespace mw
