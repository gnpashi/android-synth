// Native stress test for SynthCore. Runs on the phone via adb (see run.ps1):
// holds chords and sweeps every parameter the way the UI would, reporting NaN/Inf, voices
// dropping out, sudden level drops and clipping.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

#include "engine/SynthCore.h"
#include "util/Denormals.h"

using namespace mw;

namespace {

constexpr float kSr = 48000.f;
constexpr int kBlock = 64;

struct BlockStats {
    float rms = 0, peak = 0, maxJump = 0;
};

struct Runner {
    SynthCore core;
    float prevL = 0;

    Runner() { core.prepare(kSr); }

    void send(const Event& e) { core.handleEvent(e); }
    void set(int id, float v) {
        Event e;
        e.type = EventType::SetParam;
        e.value = id;
        e.fvalue = v;
        send(e);
    }
    void note(int n, bool on, int vel = 100) {
        Event e;
        e.type = on ? EventType::NoteOn : EventType::NoteOff;
        e.data1 = static_cast<uint8_t>(n);
        e.data2 = static_cast<uint8_t>(vel);
        send(e);
    }
    void resetAll() {
        for (int i = 0; i < kParamCount; ++i) set(i, kParamInfo[i].def);
        Event e;
        e.type = EventType::AllNotesOff;
        send(e);
        run(48000);  // let tails die
    }
    BlockStats block() {
        float l[kBlock], r[kBlock];
        core.renderBlock(l, r, kBlock);
        BlockStats s;
        double sum = 0;
        for (int i = 0; i < kBlock; ++i) {
            sum += l[i] * l[i];
            s.peak = std::max(s.peak, std::fabs(l[i]));
            s.maxJump = std::max(s.maxJump, std::fabs(l[i] - prevL));
            prevL = l[i];
        }
        s.rms = static_cast<float>(std::sqrt(sum / kBlock));
        return s;
    }
    void run(int frames) {
        for (int i = 0; i < frames / kBlock; ++i) block();
    }
};

float valueAt(const ParamInfo& p, float x) {  // x in 0..1 along the knob
    if (p.curve == 1) return p.min * std::pow(p.max / p.min, x);
    float v = p.min + x * (p.max - p.min);
    return p.stepped ? std::round(v) : v;
}

}  // namespace

int main() {
    disableDenormals();
    Runner r;
    int problems = 0;

    std::printf("== Sweep test: chord held, each parameter swept min->max->min over 2 s ==\n");
    std::printf("%-18s %8s %8s %8s %8s %6s %6s\n", "param", "rmsMin", "rmsMax", "peak", "jump", "vMin", "nan");
    for (int id = 0; id < kParamCount; ++id) {
        const ParamInfo& p = kParamInfo[id];
        r.resetAll();
        r.set(static_cast<int>(ParamId::Osc2Level), 0.6f);  // exercise both oscillators
        r.note(48, true);
        r.note(55, true);
        r.note(64, true);
        r.run(24000);  // settle into sustain
        const int nanBefore = r.core.nonFiniteCount();
        float rmsMin = 1e9f, rmsMax = 0, peak = 0, jump = 0;
        int vMin = 99;
        const int steps = static_cast<int>(2.f * kSr / kBlock);
        for (int s = 0; s < steps; ++s) {
            const float t = static_cast<float>(s) / (steps - 1);
            r.set(id, valueAt(p, t < 0.5f ? t * 2.f : (1.f - t) * 2.f));
            const BlockStats b = r.block();
            rmsMin = std::min(rmsMin, b.rms);
            rmsMax = std::max(rmsMax, b.rms);
            peak = std::max(peak, b.peak);
            jump = std::max(jump, b.maxJump);
            vMin = std::min(vMin, r.core.activeVoices());
        }
        const int nans = r.core.nonFiniteCount() - nanBefore;
        // Switching voice mode releases all notes on purpose.
        const bool bad = nans > 0 || (vMin < 3 && id != static_cast<int>(ParamId::VoiceMode));
        problems += bad;
        std::printf("%-18s %8.4f %8.4f %8.3f %8.3f %6d %6d%s\n", p.key, rmsMin, rmsMax, peak, jump, vMin, nans,
                    bad ? "   <-- PROBLEM" : "");
        r.note(48, false);
        r.note(55, false);
        r.note(64, false);
    }

    std::printf("\n== Random test: 60 s of random notes + random parameter jumps every 10 ms ==\n");
    r.resetAll();
    std::mt19937 rng(1234);
    std::uniform_real_distribution<float> u(0.f, 1.f);
    const int nanBefore = r.core.nonFiniteCount();
    int held[6] = {-1, -1, -1, -1, -1, -1};
    float peak = 0;
    for (int b = 0; b < static_cast<int>(60.f * kSr / kBlock); ++b) {
        if (b % 8 == 0) {
            const int id = static_cast<int>(u(rng) * kParamCount) % kParamCount;
            if (id != static_cast<int>(ParamId::MasterVolume)) r.set(id, valueAt(kParamInfo[id], u(rng)));
        }
        if (b % 40 == 0) {
            const int slot = static_cast<int>(u(rng) * 6) % 6;
            if (held[slot] >= 0) r.note(held[slot], false);
            held[slot] = 36 + static_cast<int>(u(rng) * 60);
            r.note(held[slot], true, 1 + static_cast<int>(u(rng) * 126));
        }
        peak = std::max(peak, r.block().peak);
    }
    const int randomNans = r.core.nonFiniteCount() - nanBefore;
    problems += randomNans > 0;
    std::printf("non-finite blocks: %d (stage %d, last param %s), output peak %.3f\n", randomNans,
                r.core.nonFiniteStage(),
                r.core.lastParamId() >= 0 ? kParamInfo[r.core.lastParamId()].key : "-", peak);

    std::printf("\n== Morph + macro test: random corners, circling the pad, macros and holds ==\n");
    r.resetAll();
    for (int c = 0; c < SynthCore::kSnapshots; ++c) {
        for (int id = 0; id < kParamCount; ++id) {
            Event e;
            e.type = EventType::SetSnapshotValue;
            e.data1 = static_cast<uint8_t>(c);
            e.value = id;
            e.fvalue = id == static_cast<int>(ParamId::MasterVolume) ? kParamInfo[id].def
                                                                     : valueAt(kParamInfo[id], u(rng));
            r.send(e);
        }
    }
    for (int slot = 0; slot < SynthCore::kMacroSlots; ++slot) {
        for (int k = 0; k < 4; ++k) {
            Event e;
            e.type = EventType::SetMacroAssign;
            e.data1 = static_cast<uint8_t>(slot);
            e.data2 = static_cast<uint8_t>(k);
            e.value = 1 + static_cast<int>(u(rng) * (kParamCount - 1)) % (kParamCount - 1);
            e.fvalue = u(rng) * 2.f - 1.f;
            r.send(e);
        }
    }
    r.note(48, true);
    r.note(60, true);
    r.note(67, true);
    const int morphNanBefore = r.core.nonFiniteCount();
    int morphVMin = 99;
    float morphJump = 0;
    for (int b = 0; b < static_cast<int>(30.f * kSr / kBlock); ++b) {
        const float t = static_cast<float>(b) / 750.f;  // ~1 revolution per second
        Event m;
        m.type = EventType::SetMorph;
        m.fvalue = 0.5f + 0.5f * std::cos(t * 6.283f);
        m.fvalue2 = 0.5f + 0.5f * std::sin(t * 6.283f * 0.7f);
        r.send(m);
        if (b % 16 == 0) {
            Event mac;
            mac.type = EventType::SetMacro;
            mac.data1 = static_cast<uint8_t>(b / 16 % SynthCore::kMacroSlots);
            mac.fvalue = mac.data1 >= 4 ? static_cast<float>((b / 128) % 2) : u(rng);
            r.send(mac);
        }
        const BlockStats s = r.block();
        morphJump = std::max(morphJump, s.maxJump);
        morphVMin = std::min(morphVMin, r.core.activeVoices());
    }
    const int morphNans = r.core.nonFiniteCount() - morphNanBefore;
    problems += morphNans > 0 || morphVMin < 3;
    std::printf("non-finite blocks: %d, min voices %d, max sample jump %.3f\n", morphNans, morphVMin, morphJump);

    std::printf("\n== Midline test: A/C = Basic saw, B/D = Sync +1 oct; slow sweep A->B ==\n");
    {
        Runner m;
        auto setCorner = [&](int c, float table, float oct) {
            for (int id = 0; id < kParamCount; ++id) {
                Event e;
                e.type = EventType::SetSnapshotValue;
                e.data1 = static_cast<uint8_t>(c);
                e.value = id;
                e.fvalue = kParamInfo[id].def;
                if (id == static_cast<int>(ParamId::Osc1Table)) e.fvalue = table;
                if (id == static_cast<int>(ParamId::Osc1Octave)) e.fvalue = oct;
                if (id == static_cast<int>(ParamId::Osc1Position)) e.fvalue = 0.66f;
                if (id == static_cast<int>(ParamId::FilterCutoff)) e.fvalue = 20000.f;
                if (id == static_cast<int>(ParamId::ReverbMix)) e.fvalue = 0.f;
                m.send(e);
            }
        };
        setCorner(0, 0, 0);
        setCorner(2, 0, 0);
        setCorner(1, 4, 1);
        setCorner(3, 4, 1);
        Event mv;
        mv.type = EventType::SetMorph;
        m.send(mv);
        m.note(48, true);
        m.run(9600);
        // Brightness per 1024-sample window.
        std::vector<float> zcr;
        int window = 0;
        double diffSq = 0.0, sigSq = 0.0;
        float prev = 0.f;
        const int blocks = static_cast<int>(4.f * kSr / kBlock);
        for (int b = 0; b < blocks; ++b) {
            mv.fvalue = static_cast<float>(b) / (blocks - 1);
            mv.fvalue2 = 0.f;
            m.send(mv);
            float l[kBlock], rr[kBlock];
            m.core.renderBlock(l, rr, kBlock);
            for (float x : l) {
                diffSq += (x - prev) * (x - prev);
                sigSq += x * x;
                prev = x;
            }
            if (++window == 16) {
                // Brightness proxy: RMS of the slope relative to RMS of the signal (x1000).
                zcr.push_back(sigSq > 0.0 ? static_cast<float>(1000.0 * std::sqrt(diffSq / sigSq)) : 0.f);
                diffSq = sigSq = 0.0;
                window = 0;
            }
        }
        float lo = 1e9f, hi = 0.f, step = 0.f;
        for (size_t i = 0; i < zcr.size(); ++i) {
            lo = std::min(lo, zcr[i]);
            hi = std::max(hi, zcr[i]);
            if (i > 0) step = std::max(step, std::fabs(zcr[i] - zcr[i - 1]));
        }
        const float stepPct = hi > lo ? 100.f * step / (hi - lo) : 0.f;
        const bool bad = stepPct > 20.f;
        problems += bad;
        std::printf("brightness range %.0f..%.0f brightness, biggest step between windows %.0f%% of range%s\n",
                    lo, hi, stepPct, bad ? "   <-- PROBLEM (hard switch)" : "");
    }

    std::printf("\n== Legato + glide test ==\n");
    {
        Runner g;
        g.set(static_cast<int>(ParamId::VoiceMode), 2.f);  // legato
        g.set(static_cast<int>(ParamId::GlideTime), 0.2f);
        g.run(1024);
        g.note(48, true);
        g.run(4800);
        g.note(60, true);  // overlapping -> slide, one voice
        g.run(960);        // 20 ms into a 200 ms glide
        const float mid = g.core.voicePitchForTest(0);
        const int voicesLegato = g.core.activeVoices();
        g.run(24000);
        const float settled = g.core.voicePitchForTest(0);
        g.note(60, false);  // back to the still-held 48
        g.run(24000);
        const float back = g.core.voicePitchForTest(0);
        const bool bad = voicesLegato != 1 || !(mid > 48.5f && mid < 59.5f) || std::fabs(settled - 60.f) > 0.05f ||
                         std::fabs(back - 48.f) > 0.05f;
        problems += bad;
        std::printf("voices %d, pitch after 20 ms %.2f (gliding 48->60), settled %.2f, back to %.2f%s\n",
                    voicesLegato, mid, settled, back, bad ? "   <-- PROBLEM" : "");
    }

    std::printf("\n== Mod matrix fuzz: random routes (all sources/dests incl. morph), notes, CCs ==\n");
    {
        Runner mm;
        for (int c = 0; c < SynthCore::kSnapshots; ++c) {
            for (int id = 0; id < kParamCount; ++id) {
                Event e;
                e.type = EventType::SetSnapshotValue;
                e.data1 = static_cast<uint8_t>(c);
                e.value = id;
                e.fvalue = (id == static_cast<int>(ParamId::MasterVolume) || id == static_cast<int>(ParamId::VoiceMode))
                               ? kParamInfo[id].def : valueAt(kParamInfo[id], u(rng));
                mm.send(e);
            }
        }
        Event mv;
        mv.type = EventType::SetMorph;
        mv.fvalue = 0.3f;
        mv.fvalue2 = 0.6f;
        mm.send(mv);
        const int nanBefore3 = mm.core.nonFiniteCount();
        float peak3 = 0.f;
        for (int b = 0; b < static_cast<int>(30.f * kSr / kBlock); ++b) {
            if (b % 200 == 0) {
                for (int row = 0; row < SynthCore::kModRoutes; ++row) {
                    Event e;
                    e.type = EventType::SetModRoute;
                    e.data1 = static_cast<uint8_t>(row);
                    e.data2 = static_cast<uint8_t>(static_cast<int>(u(rng) * SynthCore::kSourceCount) % SynthCore::kSourceCount);
                    const float d = u(rng);
                    e.value = d < 0.15f ? SynthCore::kDestMorphX
                              : d < 0.3f ? SynthCore::kDestMorphY
                                         : 1 + static_cast<int>(u(rng) * (kParamCount - 1)) % (kParamCount - 1);
                    e.fvalue = u(rng) * 2.f - 1.f;
                    mm.send(e);
                }
            }
            if (b % 30 == 0) mm.note(36 + static_cast<int>(u(rng) * 60), u(rng) < 0.6f, 1 + static_cast<int>(u(rng) * 126));
            if (b % 7 == 0) {
                Event cce;
                cce.type = EventType::ControlChange;
                cce.data1 = 1;
                cce.data2 = static_cast<uint8_t>(u(rng) * 127);
                mm.send(cce);
                Event at;
                at.type = EventType::ChannelPressure;
                at.data2 = static_cast<uint8_t>(u(rng) * 127);
                mm.send(at);
            }
            if (b % 500 == 0) mm.set(static_cast<int>(ParamId::VoiceMode), static_cast<float>(b / 500 % 3));
            peak3 = std::max(peak3, mm.block().peak);
        }
        const int n3 = mm.core.nonFiniteCount() - nanBefore3;
        problems += n3 > 0;
        std::printf("non-finite blocks: %d, output peak %.3f%s\n", n3, peak3, n3 ? "   <-- PROBLEM" : "");
    }

    std::printf("\n== MIDI learn + CC mapping test ==\n");
    {
        auto cc = [&](int num, int val) {
            Event e;
            e.type = EventType::ControlChange;
            e.data1 = static_cast<uint8_t>(num);
            e.data2 = static_cast<uint8_t>(val);
            r.send(e);
        };
        UiUpdate upd;
        while (r.core.popUiUpdate(upd)) {}
        // Learn CC 21 -> cutoff, CC 22 -> morph X, CC 23 -> hold H2
        const int targets[3][2] = {{kTargetParam, static_cast<int>(ParamId::FilterCutoff)}, {kTargetMorphX, 0},
                                   {kTargetMacro, 5}};
        int learned = 0;
        for (int i = 0; i < 3; ++i) {
            Event l;
            l.type = EventType::SetLearn;
            l.data2 = static_cast<uint8_t>(targets[i][0]);
            l.value = targets[i][1];
            r.send(l);
            cc(21 + i, 64);
            while (r.core.popUiUpdate(upd)) learned += upd.kind == UiUpdate::Learned && upd.cc == 21 + i;
        }
        const int nanBefore2 = r.core.nonFiniteCount();
        int updates = 0;
        for (int b = 0; b < static_cast<int>(10.f * kSr / kBlock); ++b) {
            cc(21 + b % 3, static_cast<int>(u(rng) * 127));
            r.block();
            while (r.core.popUiUpdate(upd)) ++updates;
        }
        const int ccNans = r.core.nonFiniteCount() - nanBefore2;
        const bool bad = learned != 3 || updates < 1000 || ccNans > 0;
        problems += bad;
        std::printf("learned %d/3, UI updates %d, non-finite %d%s\n", learned, updates, ccNans, bad ? "  <-- PROBLEM" : "");
    }

    std::printf("\n%s (%d problems)\n", problems ? "FAILED" : "PASSED", problems);
    return problems ? 1 : 0;
}
