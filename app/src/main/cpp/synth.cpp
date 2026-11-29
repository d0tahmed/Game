#include "synth.h"
#include "engine_spec.h"
#include <cstring>
#include <cmath>
#include <initializer_list>

namespace ew {

static inline float fastTanh(float x) {
    if (x > 3.f) return 1.f;
    if (x < -3.f) return -1.f;
    float x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}

void Synth::Biquad::bp(float sr, float f, float q) {
    f = std::min(f, sr * 0.45f);
    float w = TAU * f / sr, al = std::sin(w) / (2.f * q), c = std::cos(w), a0 = 1.f + al;
    b0 = al / a0; b1 = 0; b2 = -al / a0; a1 = -2.f * c / a0; a2 = (1.f - al) / a0;
}
void Synth::Biquad::lp(float sr, float f, float q) {
    f = std::min(f, sr * 0.45f);
    float w = TAU * f / sr, al = std::sin(w) / (2.f * q), c = std::cos(w), a0 = 1.f + al;
    b0 = (1.f - c) * 0.5f / a0; b1 = (1.f - c) / a0; b2 = b0; a1 = -2.f * c / a0; a2 = (1.f - al) / a0;
}
void Synth::Biquad::hp(float sr, float f, float q) {
    f = std::min(f, sr * 0.45f);
    float w = TAU * f / sr, al = std::sin(w) / (2.f * q), c = std::cos(w), a0 = 1.f + al;
    b0 = (1.f + c) * 0.5f / a0; b1 = -(1.f + c) / a0; b2 = b0; a1 = -2.f * c / a0; a2 = (1.f - al) / a0;
}

void Synth::init(int sampleRate) {
    int want = sampleRate > 8000 ? sampleRate : 48000;
    if (inited && want == sr) return;
    inited = true;
    sr = want;
    for (auto& c : cylStr) c.store(1.f);
    for (auto& v : voices) v.on = false;
    for (auto& p : pulses) p.on = false;
    const int cl[4] = {1116, 1188, 1277, 1356};
    for (int k = 0; k < 4; ++k) {
        combLen[k] = std::min(2300, (int)(cl[k] * sr / 44100.f));
        combLenR[k] = std::min(2390, (int)((cl[k] + 23) * sr / 44100.f));
    }
    apLen[0] = std::min(690, (int)(556 * sr / 44100.f));
    apLen[1] = std::min(690, (int)(441 * sr / 44100.f));
    std::memset(combL, 0, sizeof combL);
    std::memset(combR, 0, sizeof combR);
    std::memset(apL, 0, sizeof apL);
    std::memset(apR, 0, sizeof apR);
    intakeBp.bp((float)sr, 700, 1.4f);
    clickBp.bp((float)sr, 5200, 3.f);
    knockBp.bp((float)sr, 900, 2.f);
    dieselBp.bp((float)sr, 2300, 2.2f);
    rattleBp.bp((float)sr, 3600, 4.f);
    turboBp.bp((float)sr, 3200, 3.f);
    bovBp.bp((float)sr, 1500, 1.5f);
    starterLp.lp((float)sr, 900, 0.8f);
    leakBp.bp((float)sr, 2600, 3.f);
    cfgDirty.store(true);
    for (int b = 0; b < 2; ++b) {
        body1[b].bp((float)sr, 100, 2.5f);
        body2[b].bp((float)sr, 260, 3.f);
        muff[b].lp((float)sr, 1200, 0.7f);
        dcb[b].hp((float)sr, 32, 0.7f);
        combBp[b].bp((float)sr, 1300, 0.8f);
    }
}

void Synth::configure(const EngineAudioConfig& c) {
    std::lock_guard<std::mutex> lk(cfgMtx);
    cfgPending = c;
    cfgDirty.store(true);
}

void Synth::setEngine(float rpm, float throttle, float load, bool running, bool cranking, float boost) {
    aRpm.store(rpm); aThr.store(throttle); aLoad.store(load); aRun.store(running); aCrank.store(cranking); aBoost.store(boost);
}
void Synth::setFaults(float knock, float rattle, float leak, float misfire, bool limiter) {
    aKnock.store(knock); aRattle.store(rattle); aLeak.store(leak); aMisfire.store(misfire); aLimiter.store(limiter);
}

void Synth::trigger(Sfx s, float gain, float pitch, float pan) {
    int h = qHead.load(std::memory_order_relaxed);
    int nh = (h + 1) & 127;
    if (nh == qTail.load(std::memory_order_acquire)) return;
    queue[h] = {(uint8_t)s, gain, pitch, pan};
    qHead.store(nh, std::memory_order_release);
}

void Synth::firePulse(int bank, float amp, float tau, float nAmp, float delay, bool pop) {
    for (Pulse& p : pulses)
        if (!p.on) {
            p.on = true; p.bank = bank; p.t = -delay; p.amp = amp; p.tau = tau; p.nAmp = nAmp; p.pop = pop;
            return;
        }
}

void Synth::startVoice(const Ev& e) {
    Voice* v = nullptr;
    for (Voice& x : voices) if (!x.on) { v = &x; break; }
    if (!v) {
        float best = -1;
        for (Voice& x : voices) if (x.t > best) { best = x.t; v = &x; }
    }
    Voice& o = *v;
    o = Voice{};
    o.on = true;
    o.type = e.s;
    o.gain = e.g;
    o.pan = e.pan;
    o.rng = rngs ^ 0x9E3779B9u;
    float pr = e.p * (0.97f + 0.06f * (noise() * 0.5f + 0.5f));
    o.pitch = pr;
    auto setM = [&](std::initializer_list<Mode> ms) {
        o.nm = 0;
        for (const Mode& m : ms) if (o.nm < 7) o.modes[o.nm++] = m;
    };
    float fs = (float)sr;
    switch (e.s) {
        case SFX_CLINK:
            setM({{2150, 0.12f, 0.45f, 0, 0}, {3420, 0.08f, 0.32f, 0, 0}, {5010, 0.05f, 0.22f, 0, 0}, {7300, 0.03f, 0.14f, 0, 0}});
            o.nAmp = 0.5f; o.nTau = 0.0018f; o.nf.bp(fs, 6000 * pr, 1.2f); o.dur = 0.35f;
            break;
        case SFX_CLUNK:
            setM({{410, 0.12f, 0.5f, 0, 0}, {960, 0.09f, 0.4f, 0, 0}, {1640, 0.06f, 0.28f, 0, 0}, {2730, 0.04f, 0.18f, 0, 0}, {110, 0.05f, 0.45f, 0, 0}});
            o.nAmp = 0.8f; o.nTau = 0.005f; o.nf.bp(fs, 1800 * pr, 0.9f); o.dur = 0.45f;
            break;
        case SFX_HEAVY:
            setM({{135, 0.28f, 0.6f, 0, 0}, {305, 0.2f, 0.45f, 0, 0}, {612, 0.14f, 0.32f, 0, 0}, {1185, 0.09f, 0.2f, 0, 0}, {2050, 0.05f, 0.12f, 0, 0}, {62, 0.08f, 0.6f, 0, 0}});
            o.nAmp = 1.0f; o.nTau = 0.01f; o.nf.bp(fs, 850 * pr, 0.8f); o.dur = 0.8f;
            break;
        case SFX_BEARING:
            setM({{3300, 0.05f, 0.25f, 0, 0}, {5200, 0.03f, 0.15f, 0, 0}, {1900, 0.04f, 0.15f, 0, 0}});
            o.nAmp = 0.4f; o.nTau = 0.003f; o.nf.bp(fs, 4000 * pr, 1.5f); o.dur = 0.2f;
            break;
        case SFX_GASKET:
        case SFX_RUBBER:
            setM({{e.s == SFX_RUBBER ? 180.f : 260.f, 0.03f, 0.3f, 0, 0}});
            o.nAmp = 0.9f; o.nTau = 0.028f; o.nf.lp(fs, 1300 * pr, 0.7f); o.dur = 0.25f;
            break;
        case SFX_PLASTIC:
            setM({{2100, 0.02f, 0.3f, 0, 0}, {3500, 0.015f, 0.2f, 0, 0}});
            o.nAmp = 0.6f; o.nTau = 0.004f; o.nf.bp(fs, 3000 * pr, 1.f); o.dur = 0.15f;
            break;
        case SFX_RATCHET:
            setM({{3100, 0.012f, 0.35f, 0, 0}, {4750, 0.008f, 0.22f, 0, 0}, {1900, 0.01f, 0.12f, 0, 0}});
            o.nAmp = 0.9f; o.nTau = 0.0007f; o.nf.bp(fs, 3300 * pr, 2.5f);
            o.period = 0.026f; o.hitCount = 6; o.dur = 0.2f;
            break;
        case SFX_THREAD:
            setM({{4200, 0.006f, 0.25f, 0, 0}, {2600, 0.006f, 0.15f, 0, 0}});
            o.nAmp = 0.5f; o.nTau = 0.0006f; o.nf.bp(fs, 3800 * pr, 2.f);
            o.period = 0.03f; o.hitCount = 12; o.dur = 0.38f; o.sweep0 = 1.f;
            break;
        case SFX_TORQUE_CLICK:
            setM({{1650, 0.05f, 0.55f, 0, 0}, {2660, 0.035f, 0.4f, 0, 0}, {3920, 0.025f, 0.3f, 0, 0}, {5230, 0.02f, 0.2f, 0, 0}, {280, 0.02f, 0.5f, 0, 0}});
            o.nAmp = 1.4f; o.nTau = 0.0012f; o.nf.bp(fs, 2600 * pr, 1.2f); o.dur = 0.3f;
            break;
        case SFX_IMPACT:
            setM({{880, 0.02f, 0.45f, 0, 0}, {1720, 0.015f, 0.3f, 0, 0}, {2950, 0.01f, 0.2f, 0, 0}});
            o.nAmp = 0.8f; o.nTau = 0.002f; o.nf.bp(fs, 2000 * pr, 1.f);
            o.period = 0.042f; o.hitCount = 12; o.dur = 0.55f; o.sweep0 = 760.f * pr;
            break;
        case SFX_AIR:
            o.nAmp = 0.35f; o.nTau = 0.2f; o.nf.hp(fs, 3500, 0.7f); o.dur = 0.5f;
            break;
        case SFX_RING:
            setM({{3820, 0.25f, 0.25f, 0, 0}, {6120, 0.15f, 0.18f, 0, 0}, {8350, 0.1f, 0.1f, 0, 0}});
            o.nAmp = 0.5f; o.nTau = 0.0012f; o.nf.bp(fs, 5000, 1.5f); o.dur = 0.5f;
            break;
        case SFX_SLIDE:
            setM({{1850, 0.09f, 0.35f, 0.42f, 0}, {3100, 0.06f, 0.2f, 0.42f, 0}});
            o.nAmp = 0.0f; o.nf.bp(fs, 1400 * pr, 1.8f); o.dur = 0.65f; o.sweep0 = 1.f;
            break;
        case SFX_SPRING:
            setM({{1400, 0.03f, 0.2f, 0, 0}});
            o.nAmp = 0.3f; o.nTau = 0.002f; o.nf.bp(fs, 3500, 1.f); o.dur = 0.35f; o.sweep0 = 900.f * pr; o.sweep1 = 620.f * pr;
            break;
        case SFX_SNAP:
            setM({{2480, 0.16f, 0.5f, 0, 0}, {3910, 0.12f, 0.35f, 0, 0}, {6150, 0.08f, 0.25f, 0, 0}, {350, 0.05f, 0.5f, 0, 0}});
            o.nAmp = 2.0f; o.nTau = 0.0012f; o.nf.hp(fs, 1200, 0.7f); o.dur = 0.6f;
            break;
        case SFX_UI:
            setM({{1760, 0.016f, 0.26f, 0, 0}, {3520, 0.007f, 0.06f, 0, 0}, {880, 0.02f, 0.08f, 0, 0}});
            o.nAmp = 0.06f; o.nTau = 0.0008f; o.nf.bp(fs, 5000, 1.f); o.dur = 0.1f;
            break;
        case SFX_CASH:
            setM({{1318.5f, 0.55f, 0.32f, 0, 0}, {2637, 0.3f, 0.12f, 0, 0}, {1975.5f, 0.6f, 0.3f, 0.11f, 0}, {3951, 0.3f, 0.1f, 0.11f, 0}, {2637, 0.5f, 0.25f, 0.22f, 0}});
            o.nAmp = 0.3f; o.nTau = 0.004f; o.nf.bp(fs, 7000, 1.f); o.dur = 1.3f; o.pitch = 1.f;
            break;
        case SFX_SUCCESS:
            setM({{880, 0.35f, 0.3f, 0, 0}, {1108.7f, 0.35f, 0.28f, 0.07f, 0}, {1318.5f, 0.45f, 0.28f, 0.14f, 0}, {1760, 0.5f, 0.18f, 0.21f, 0}});
            o.nAmp = 0; o.dur = 1.0f; o.pitch = 1.f;
            break;
        case SFX_ERROR:
            setM({{220, 0.12f, 0.35f, 0, 0}, {440, 0.1f, 0.2f, 0, 0}, {207.6f, 0.12f, 0.3f, 0.12f, 0}, {415, 0.1f, 0.15f, 0.12f, 0}});
            o.nAmp = 0; o.dur = 0.4f; o.pitch = 1.f;
            break;
        case SFX_WHOOSH:
            o.nAmp = 0.0f; o.nf.bp(fs, 500, 1.2f); o.dur = 0.5f; o.sweep0 = 1.f;
            break;
        case SFX_HAMMER:
            setM({{640, 0.035f, 0.5f, 0, 0}, {1310, 0.022f, 0.3f, 0, 0}, {205, 0.03f, 0.4f, 0, 0}});
            o.nAmp = 0.9f; o.nTau = 0.004f; o.nf.lp(fs, 1400, 0.8f); o.dur = 0.25f;
            break;
        case SFX_STAND:
            setM({{620, 0.03f, 0.45f, 0, 0}, {1480, 0.02f, 0.3f, 0, 0}, {2900, 0.012f, 0.15f, 0, 0}});
            o.nAmp = 0.7f; o.nTau = 0.0015f; o.nf.bp(fs, 1500, 1.f);
            o.period = 0.11f; o.hitCount = 8; o.dur = 1.0f;
            break;
        default:
            o.on = false;
            break;
    }
    for (int i = 0; i < o.nm; ++i) o.modes[i].ph = 0;
    if (o.period > 0) { o.hits = 1; o.nextHit = o.period; }
}

float Synth::renderVoice(Voice& v, float dt) {
    if (v.period > 0 && v.hits < v.hitCount && v.t >= v.nextHit) {
        v.hits++;
        v.hitT = 0;
        float jit = 0.85f + 0.3f * (noise() * 0.5f + 0.5f);
        v.nextHit += v.period * jit;
        if (v.type == SFX_THREAD) v.pitch *= 1.015f;
    }
    float th = v.period > 0 ? v.hitT : v.t;
    float out = 0;
    for (int i = 0; i < v.nm; ++i) {
        Mode& m = v.modes[i];
        float tt = th - m.onset;
        float tAbs = v.t - m.onset;
        if ((v.period > 0 ? tt : tAbs) < 0) continue;
        float tl = v.period > 0 ? tt : tAbs;
        out += m.amp * std::exp(-tl / m.tau) * std::sin(m.ph);
        m.ph += TAU * m.f * v.pitch * dt;
        if (m.ph > TAU) m.ph -= TAU;
    }
    if (v.nAmp > 0) out += v.nf.run(noise()) * v.nAmp * std::exp(-th / v.nTau) * 3.f;
    switch (v.type) {
        case SFX_SLIDE: {
            float env = std::sin(PI * std::min(1.f, v.t / 0.45f)) * (v.t < 0.45f ? 1.f : 0.f);
            out += v.nf.run(noise()) * env * 1.6f;
            break;
        }
        case SFX_THREAD:
            out += v.nf.run(noise()) * 0.25f * (1.f - v.t / v.dur);
            break;
        case SFX_IMPACT: {
            float env = v.t < v.dur - 0.05f ? 1.f : std::max(0.f, (v.dur - v.t) / 0.05f);
            v.sweep1 += TAU * v.sweep0 * dt;
            out += std::sin(v.sweep1) * 0.08f * env + noise() * 0.05f * env;
            break;
        }
        case SFX_AIR:
            out += v.nf.run(noise()) * 0.6f * std::exp(-v.t / 0.18f);
            break;
        case SFX_SPRING: {
            float f = lerpf(v.sweep0, v.sweep1, std::min(1.f, v.t / 0.25f)) * (1.f + 0.04f * std::sin(v.t * 60.f));
            v.ph2 += TAU * f * dt;
            if (v.ph2 > TAU) v.ph2 -= TAU;
            out += std::sin(v.ph2) * 0.25f * std::exp(-v.t / 0.12f);
            break;
        }
        case SFX_WHOOSH: {
            float env = std::sin(PI * std::min(1.f, v.t / v.dur));
            out += v.nf.run(noise()) * env * 0.5f;
            break;
        }
        default: break;
    }
    v.t += dt;
    v.hitT += dt;
    if (v.t > v.dur) v.on = false;
    return out * v.gain;
}

static inline bool crossed(float prev, float cur, float mark) {
    if (cur >= prev) return prev < mark && cur >= mark;
    return prev < mark || cur >= mark;  // wrapped
}

void Synth::renderEngine(float& outL, float& outR, float dt) {
    // called per sample with smoothed params already updated
    const EngineAudioConfig& c = cfg;
    float degPerSample = rpmS / 60.f * 360.f * dt;
    theta += degPerSample;
    if (theta >= 720.f) theta -= 720.f;
    bool running = aRun.load(std::memory_order_relaxed);
    bool cranking = aCrank.load(std::memory_order_relaxed);
    ign += ((running ? 1.f : 0.f) - ign) * (running ? 0.002f : 0.0006f);
    crankEnv += ((cranking ? 1.f : 0.f) - crankEnv) * 0.003f;
    float rpmN = rpmS / std::max(1000.f, c.redline);
    float dur = 40.f / std::max(60.f, rpmS);  // exhaust open time (s)
    float tau = clampf(0.36f * dur, 0.0007f, 0.016f);
    float misfire = aMisfire.load(std::memory_order_relaxed);
    bool limiter = aLimiter.load(std::memory_order_relaxed);
    float knock = aKnock.load(std::memory_order_relaxed);
    for (int i = 0; i < c.cyl && i < 16; ++i) {
        float cyc = theta - c.fireDeg[i];
        if (cyc < 0) cyc += 720.f;
        float prev = prevCyc[i];
        if (degPerSample > 0.0001f) {
            if (crossed(prev, cyc, 6.f)) {
                // combustion event
                float s = cylStr[i].load(std::memory_order_relaxed);
                float u = noise() * 0.5f + 0.5f;
                bool fire = running && ign > 0.3f && u < s * (1.f - misfire * 0.5f);
                if (limiter && (noise() * 0.5f + 0.5f) < 0.65f) fire = false;
                if (fire) {
                    thumpEnv = std::max(thumpEnv, 0.4f + 0.6f * loadS);
                    if (c.diesel) dieselEnv = std::max(dieselEnv, (1.1f - 0.5f * loadS));
                }
                if (fire) firedMask |= (1u << i); else firedMask &= ~(1u << i);
            }
            if (crossed(prev, cyc, EVO)) {
                bool fired = (firedMask >> i) & 1u;
                float amp;
                bool pop = false;
                if (fired) {
                    amp = (0.25f + 0.75f * loadS) * (0.9f + 0.2f * (noise() * 0.5f + 0.5f)) * (1.f + cylVar[i]);
                    if (thrS < 0.04f && rpmS > 2300.f && (noise() * 0.5f + 0.5f) < 0.035f * c.bark) pop = true;
                } else {
                    amp = cranking ? 0.14f : running ? 0.06f : 0.012f * std::min(1.f, rpmS / 600.f);
                    if (running && limiter && (noise() * 0.5f + 0.5f) < 0.25f) pop = true;
                }
                if (rpmS > 30.f) firePulse(c.bank[i], amp * c.bark, tau, 0.35f + 0.35f * loadS, c.runnerDelay[i], pop);
                clickEnv = std::max(clickEnv, 0.6f);
                if (c.bank[i] == 0) leakEnv = std::max(leakEnv, aLeak.load(std::memory_order_relaxed));
            }
            if (crossed(prev, cyc, IVO)) clickEnv = std::max(clickEnv, 0.45f);
            if (i == 0 && knock > 0.01f && (crossed(prev, cyc, 3.f) || crossed(prev, cyc, 363.f)))
                knockEnv = std::max(knockEnv, knock * (0.35f + 0.65f * std::min(1.f, rpmS / 3500.f)));
        }
        prevCyc[i] = cyc;
    }
    // pulses -> per-bank pressure + combustion-noise buses
    float bus[2] = {0, 0}, nbus[2] = {0, 0};
    for (Pulse& p : pulses) {
        if (!p.on) continue;
        p.t += dt;
        if (p.t < 0) continue;
        if (p.pop) {
            float v = p.amp * 2.0f * std::exp(-p.t / 0.0045f) * (noise() * 0.8f + 0.45f);
            bus[p.bank & 1] += v;
            if (p.t > 0.05f) p.on = false;
            continue;
        }
        float s = p.t / p.tau;
        float v;
        if (s < 0.3f) v = 0.5f - 0.5f * std::cos(PI * s / 0.3f);
        else v = std::exp(-(s - 0.3f) / 0.6f);
        float dip = (s - 1.7f);
        v -= 0.2f * std::exp(-dip * dip / 0.25f);
        bus[p.bank & 1] += v * p.amp;
        nbus[p.bank & 1] += noise() * p.amp * p.nAmp * std::exp(-s * 0.9f);
        if (s > 9.f) p.on = false;
    }
    float ex[2] = {0, 0};
    int nbk = c.banks > 1 ? 2 : 1;
    int D = std::max(32, std::min(2000, (int)(sr * 2.f * c.exhaustLen / 470.f)));
    float norm = 2.f / std::sqrt((float)c.cyl * 0.6f + 2.5f);
    for (int b = 0; b < nbk; ++b) {
        float x = (bus[b] + combBp[b].run(nbus[b]) * 0.55f) * norm;
        float hdr = body1[b].run(x) * 0.55f;
        int ri = (pipeW[b] - D) & 2047;
        float yd = pipeBuf[b][ri];
        pipeLp[b] += (yd - pipeLp[b]) * 0.35f;
        float y = x + hdr - 0.32f * pipeLp[b];
        pipeBuf[b][pipeW[b]] = y;
        pipeW[b] = (pipeW[b] + 1) & 2047;
        float o = muff[b].run(y);
        o += body2[b].run(o) * 0.9f;
        ex[b] = dcb[b].run(o);
    }
    float mono = nbk == 1 ? ex[0] : (ex[0] + ex[1]) * 0.5f;
    // firing-order harmonic layer: body and V8/boxer burble
    float fFire = rpmS / 60.f * c.cyl * 0.5f;
    ordPh1 += TAU * fFire * dt; if (ordPh1 > TAU) ordPh1 -= TAU;
    ordPh05 += PI * fFire * dt; if (ordPh05 > TAU) ordPh05 -= TAU;
    ordPh2 += 2.f * TAU * fFire * dt; if (ordPh2 > TAU) ordPh2 -= TAU;
    float ordAmp = ign * (0.035f + 0.1f * loadS) * std::min(1.f, rpmS / 450.f) * (1.f - 0.45f * rpmN);
    float order = (std::sin(ordPh1) + 0.65f * c.rumble * std::sin(ordPh05 + 0.4f) + 0.3f * std::sin(ordPh2)) * ordAmp;
    float L, R;
    // stereo: banks left/right, plus a short Haas delay for width
    stereoBuf[stereoW & 63] = mono;
    float delayed = stereoBuf[(stereoW - 19) & 63];
    stereoW++;
    if (nbk == 1) { L = mono * 0.92f + delayed * 0.08f; R = delayed * 0.92f + mono * 0.08f; }
    else { L = ex[0] * 0.66f + ex[1] * 0.34f; R = ex[0] * 0.34f + ex[1] * 0.66f; }
    // intake roar pulses with the firing frequency
    float ienv = 0.55f + 0.45f * std::sin(ordPh1);
    float intake = intakeBp.run(noise()) * thrS * (0.15f + 0.85f * rpmN) * 0.32f * ign * ienv;
    // mechanical
    clickEnv *= std::exp(-dt / 0.0016f);
    float mech = clickBp.run(noise()) * clickEnv * (c.ohv ? 0.09f : 0.035f) * std::min(1.f, rpmS / 700.f);
    whinePh += TAU * (rpmS / 60.f * 18.f) * dt;
    if (whinePh > TAU) whinePh -= TAU;
    mech += std::sin(whinePh) * 0.004f * rpmN;
    thumpEnv *= std::exp(-dt / 0.02f);
    thumpPh += TAU * clampf(fFire * 1.5f, 40.f, 110.f) * dt;
    if (thumpPh > TAU) thumpPh -= TAU;
    float thump = std::sin(thumpPh) * thumpEnv * 0.1f * (1.f - 0.7f * rpmN);
    dieselEnv *= std::exp(-dt / 0.003f);
    float diesel = dieselBp.run(noise()) * dieselEnv * 0.75f;
    knockEnv *= std::exp(-dt / 0.028f);
    knockPh += TAU * 410.f * dt;
    if (knockPh > TAU) knockPh -= TAU;
    float kn = (std::sin(knockPh) * 0.7f + knockBp.run(noise()) * 0.8f) * knockEnv;
    float rattle = aRattle.load(std::memory_order_relaxed);
    if (rattle > 0.01f && (noise() * 0.5f + 0.5f) < rattle * (rpmS / 60.f) * dt * 6.f) rattleEnv = 0.5f + 0.5f * rattle;
    rattleEnv *= std::exp(-dt / 0.0025f);
    float ra = rattleBp.run(noise()) * rattleEnv * 0.45f;
    leakEnv *= std::exp(-dt / 0.0018f);
    float lk = leakBp.run(noise()) * leakEnv * 0.8f;
    // turbo whistle & blow-off
    float bn = c.boostMax > 0.01f ? saturate(boostS / c.boostMax) : 0.f;
    float tb = 0;
    if (bn > 0.01f) {
        turboPh += TAU * (2400.f + 7200.f * bn) * dt;
        if (turboPh > TAU) turboPh -= TAU;
        tb = std::sin(turboPh) * 0.022f * bn * bn + turboBp.run(noise()) * 0.03f * bn;
    }
    bovEnv *= std::exp(-dt / 0.35f);
    float bov = 0;
    if (bovEnv > 0.002f) bov = bovBp.run(noise()) * bovEnv * 0.3f;
    // starter motor: whine with gear harmonics
    float st = 0;
    if (crankEnv > 0.002f) {
        float f = 140.f + rpmS * 0.5f;
        starterPh += TAU * f * dt;
        if (starterPh > TAU) starterPh -= TAU;
        float saw = starterPh / PI - 1.f;
        st = starterLp.run(saw * 0.17f + std::sin(starterPh * 2.f) * 0.05f + noise() * 0.035f) * crankEnv;
    }
    float extra = intake + mech + thump + diesel + kn + ra + lk + tb + bov + st + order;
    engGainS += (engineGain.load(std::memory_order_relaxed) - engGainS) * 0.0005f;
    L = fastTanh((L + extra) * 1.15f) * 0.66f * engGainS;
    R = fastTanh((R + extra) * 1.15f) * 0.66f * engGainS;
    outL += L;
    outR += R;
}

void Synth::render(float* out, int frames) {
    if (cfgDirty.load(std::memory_order_acquire)) {
        std::unique_lock<std::mutex> lk(cfgMtx, std::try_to_lock);
        if (lk.owns_lock()) {
            cfg = cfgPending;
            cfgDirty.store(false);
            std::memset(pipeBuf, 0, sizeof pipeBuf);
            for (int b = 0; b < 2; ++b) {
                body1[b].bp((float)sr, 210.f + 60.f * cfg.bark, 0.9f);
                body2[b].lp((float)sr, 150.f, 0.75f);
            }
            uint32_t h = 2166136261u;
            for (int i = 0; i < 16; ++i) { h = (h ^ (uint32_t)(i * 97 + cfg.cyl)) * 16777619u; cylVar[i] = ((h >> 8) & 1023) / 1023.f * 0.16f - 0.08f; }
            for (auto& p : pulses) p.on = false;
            lastMuffCut = 0;
        }
    }
    while (qTail.load(std::memory_order_relaxed) != qHead.load(std::memory_order_acquire)) {
        int t = qTail.load(std::memory_order_relaxed);
        startVoice(queue[t]);
        qTail.store((t + 1) & 127, std::memory_order_release);
    }
    float dt = 1.f / sr;
    float rpmT = aRpm.load(), thrT = aThr.load(), loadT = aLoad.load(), boostT = aBoost.load();
    bool mute = engineMute.load();
    float m = master.load();
    // blow-off detection
    if (prevThr - thrT > 0.3f && boostS > 0.25f * std::max(0.1f, cfg.boostMax)) bovEnv = std::min(1.f, boostS / std::max(0.1f, cfg.boostMax));
    prevThr = prevThr + (thrT - prevThr) * 0.2f;
    float cut = cfg.muffler * (0.45f + 0.9f * thrS) + rpmS * 0.08f;
    if (std::fabs(cut - lastMuffCut) > lastMuffCut * 0.02f + 1.f) {
        for (int b = 0; b < 2; ++b) muff[b].lp((float)sr, cut, 0.72f);
        intakeBp.bp((float)sr, 450.f + rpmS * 0.12f, 1.4f);
        lastMuffCut = cut;
    }
    float kR = 1.f - std::exp(-dt * 18.f), kT = 1.f - std::exp(-dt * 30.f), kB = 1.f - std::exp(-dt * 4.f);
    for (int f = 0; f < frames; ++f) {
        rpmS += (rpmT - rpmS) * kR;
        thrS += (thrT - thrS) * kT;
        loadS += (loadT - loadS) * kT;
        boostS += (boostT - boostS) * kB;
        float eL = 0, eR = 0;
        if (!mute) renderEngine(eL, eR, dt);
        float sL = 0, sR = 0;
        for (Voice& v : voices) {
            if (!v.on) continue;
            float s = renderVoice(v, dt);
            float pl = 0.5f - v.pan * 0.5f;
            sL += s * (0.3f + 0.7f * pl);
            sR += s * (0.3f + 0.7f * (1.f - pl));
        }
        float msend = 0;
        float mus = renderMusic(dt, msend);
        // room reverb (true stereo: different comb lengths per side)
        float in = (sL + sR) * 0.22f + (eL + eR) * 0.04f + msend;
        float wl = 0, wr = 0;
        for (int k = 0; k < 4; ++k) {
            int i = combIdx[k], j = combIdxR[k];
            float yl = combL[k][i], yr = combR[k][j];
            combLp[k] = yl * 0.6f + combLp[k] * 0.4f;
            combLp[k + 4] = yr * 0.6f + combLp[k + 4] * 0.4f;
            combL[k][i] = in + combLp[k] * 0.78f;
            combR[k][j] = in + combLp[k + 4] * 0.78f;
            combIdx[k] = (i + 1) % combLen[k];
            combIdxR[k] = (j + 1) % combLenR[k];
            wl += yl;
            wr += yr;
        }
        for (int a = 0; a < 2; ++a) {
            int i = apIdx[a];
            float bl = apL[a][i], br = apR[a][i];
            float ol = -wl + bl, orr = -wr + br;
            apL[a][i] = wl + bl * 0.5f;
            apR[a][i] = wr + br * 0.5f;
            apIdx[a] = (i + 1) % apLen[a];
            wl = ol;
            wr = orr;
        }
        brown = brown * 0.996f + noise() * 0.004f;
        float amb = brown * 0.18f;
        float L = (eL + sL * 0.85f + wl * 0.17f + amb + mus) * m;
        float R = (eR + sR * 0.85f + wr * 0.17f + amb + mus) * m;
        float pk = std::max(std::fabs(L), std::fabs(R));
        if (pk * limEnv > 0.92f) limEnv = 0.92f / pk;
        else limEnv += (1.f - limEnv) * 0.00025f;
        out[f * 2] = L * limEnv;
        out[f * 2 + 1] = R * limEnv;
    }
}

// ---------------------------------------------------------------- ambient music
static float g_sin[4096];
static bool g_sinInit = false;
static inline float tsin(float ph) {  // ph in cycles
    ph -= std::floor(ph);
    return g_sin[(int)(ph * 4096.f) & 4095];
}
static inline float midiHz(float n) { return 440.f * std::pow(2.f, (n - 69.f) / 12.f); }

float Synth::renderMusic(float dt, float& send) {
    if (!g_sinInit) { for (int i = 0; i < 4096; ++i) g_sin[i] = std::sin(TAU * i / 4096.f); g_sinInit = true; }
    musicS += (musicTarget.load(std::memory_order_relaxed) - musicS) * 0.00004f;
    send = 0;
    if (musicS < 0.002f) return 0.f;
    static const float chords[4][5] = {{45, 52, 55, 59, 60}, {41, 48, 52, 55, 57}, {36, 48, 55, 59, 64}, {43, 50, 57, 59, 62}};
    const float len = 8.f;
    musicT += dt;
    int ci = (int)(musicT / len) % 4;
    float ct = (float)std::fmod(musicT, (double)len) / len;
    float swell = std::sin(PI * ct);
    swell = 0.35f + 0.65f * swell * swell;
    float pad = 0;
    for (int n = 0; n < 5; ++n) {
        float f = midiHz(chords[ci][n]);
        for (int d = 0; d < 2; ++d) {
            float fd = f * (d ? 1.0035f : 0.9965f);
            float v = 0;
            for (int h = 0; h < 4; ++h) {
                float& ph = padPh[n][d][h];
                ph += fd * (h + 1) * dt;
                if (ph > 1.f) ph -= 1.f;
                static const float ha[4] = {1.f, 0.42f, 0.18f, 0.08f};
                v += tsin(ph) * ha[h];
            }
            pad += v;
        }
    }
    pad *= 0.0065f * swell;
    // soft sub on the chord root
    subPh += midiHz(chords[ci][0] - 12) * dt;
    if (subPh > 1.f) subPh -= 1.f;
    float sub = tsin(subPh) * 0.022f * swell;
    // sparse bell plucks on chord tones
    nextPluck -= dt;
    if (nextPluck <= 0) {
        uint32_t r = rngs;
        int tone = (int)((r >> 5) % 5);
        float oct = ((r >> 9) & 1) ? 12.f : 24.f;
        pluckF = midiHz(chords[ci][tone] + oct);
        pluckEnv = 1.f;
        pluckPh = 0;
        nextPluck = 0.9f + ((r >> 12) & 255) / 255.f * 1.6f;
    }
    pluckEnv *= std::exp(-dt / 0.9f);
    pluckPh += pluckF * dt;
    float pl = (tsin(pluckPh) + 0.25f * tsin(pluckPh * 2.01f) + 0.08f * tsin(pluckPh * 3.98f)) * pluckEnv * 0.03f;
    float out = (pad + sub + pl) * musicS;
    send = (pad * 0.6f + pl * 1.6f) * musicS;
    return out;
}

}  // namespace ew
