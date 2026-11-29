// Enginewright - real-time procedural audio: engine synthesis + modal workshop SFX + room reverb
#pragma once
#include <atomic>
#include <mutex>
#include <cstdint>
#include "ew_math.h"

namespace ew {

enum Sfx : uint8_t {
    SFX_CLINK, SFX_CLUNK, SFX_HEAVY, SFX_GASKET, SFX_RATCHET, SFX_THREAD, SFX_TORQUE_CLICK, SFX_IMPACT, SFX_AIR,
    SFX_RING, SFX_SLIDE, SFX_SPRING, SFX_SNAP, SFX_UI, SFX_CASH, SFX_RUBBER, SFX_PLASTIC, SFX_WHOOSH, SFX_HAMMER,
    SFX_ERROR, SFX_SUCCESS, SFX_STAND, SFX_BEARING, SFX_COUNT
};

struct EngineAudioConfig {
    int cyl = 4;
    float fireDeg[16] = {0};
    int bank[16] = {0};
    float runnerDelay[16] = {0};  // seconds
    bool diesel = false;
    bool ohv = false;
    float boostMax = 0;
    float exhaustLen = 2.f;
    float muffler = 1200.f;
    float bark = 1.f;
    float redline = 6500.f;
    int banks = 1;
    float rumble = 0.25f;  // firing unevenness (cross-plane V8, boxer, odd cylinder counts)
};

class Synth {
public:
    void init(int sampleRate);
    void render(float* out, int frames);  // interleaved stereo, audio thread

    void trigger(Sfx s, float gain = 1.f, float pitch = 1.f, float pan = 0.f);
    void configure(const EngineAudioConfig& c);
    void setEngine(float rpm, float throttle, float load, bool running, bool cranking, float boost);
    void setFaults(float knock, float rattle, float exhLeak, float misfire, bool limiter);
    void setCylStrength(int i, float s) { if (i >= 0 && i < 16) cylStr[i].store(s); }
    void setMaster(float v) { master.store(v); }
    void setEngineMute(bool m) { engineMute.store(m); }
    void setMusic(float v) { musicTarget.store(v); }
    void setEngineGain(float v) { engineGain.store(v); }

private:
    static constexpr int MAXV = 28;
    static constexpr int MAXP = 40;
    struct Biquad {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void bp(float sr, float f, float q);
        void lp(float sr, float f, float q);
        void hp(float sr, float f, float q);
        float run(float x) { float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };
    struct Mode { float f, tau, amp, onset, ph; };
    struct Voice {
        bool on = false;
        uint8_t type = 0;
        float t = 0, gain = 1, pitch = 1, pan = 0, dur = 0.5f;
        Mode modes[7];
        int nm = 0;
        float nAmp = 0, nTau = 0.002f;
        Biquad nf;
        float period = 0, nextHit = 0;
        int hits = 0, hitCount = 0;
        float hitT = 0;
        float sweep0 = 0, sweep1 = 0, ph2 = 0;
        uint32_t rng = 1;
    };
    struct Pulse { bool on; int bank; float t, amp, tau, nAmp; bool pop; };
    struct Ev { uint8_t s; float g, p, pan; };

    void startVoice(const Ev& e);
    float noise() { rngs ^= rngs << 13; rngs ^= rngs >> 17; rngs ^= rngs << 5; return (rngs >> 8) * (2.f / 16777216.f) - 1.f; }
    float renderVoice(Voice& v, float dt);
    void renderEngine(float& l, float& r, float dt);
    void firePulse(int bank, float amp, float tau, float nAmp, float delay, bool pop);

    int sr = 48000;
    bool inited = false;
    uint32_t rngs = 0x1234567u;
    Voice voices[MAXV];
    Pulse pulses[MAXP];
    Ev queue[128];
    std::atomic<int> qHead{0}, qTail{0};

    std::mutex cfgMtx;
    EngineAudioConfig cfgPending, cfg;
    std::atomic<bool> cfgDirty{false};

    std::atomic<float> aRpm{0}, aThr{0}, aLoad{0}, aBoost{0}, aKnock{0}, aRattle{0}, aLeak{0}, aMisfire{0};
    std::atomic<bool> aRun{false}, aCrank{false}, aLimiter{false}, engineMute{false};
    std::atomic<float> cylStr[16];
    std::atomic<float> master{0.9f};

    // engine state (audio thread)
    uint32_t firedMask = 0;
    float rpmS = 0, thrS = 0, loadS = 0, boostS = 0, theta = 0, ign = 0, crankEnv = 0;
    float prevCyc[16] = {0};
    float pipeBuf[2][2048] = {{0}};
    int pipeW[2] = {0, 0};
    float pipeLp[2] = {0, 0};
    Biquad body1[2], body2[2], muff[2], dcb[2], combBp[2];
    float ordPh1 = 0, ordPh05 = 0, ordPh2 = 0;
    float cylVar[16] = {0};
    float stereoBuf[64] = {0};
    int stereoW = 0;
    Biquad intakeBp, clickBp, knockBp, dieselBp, rattleBp, turboBp, bovBp, starterLp, leakBp;
    float clickEnv = 0, knockEnv = 0, dieselEnv = 0, rattleEnv = 0, leakEnv = 0, thumpEnv = 0, bovEnv = 0, bovF = 0;
    float thumpPh = 0, whinePh = 0, turboPh = 0, starterPh = 0, knockPh = 0;
    float prevThr = 0;
    float limEnv = 1.f;
    float lastMuffCut = 0;
    float bodyF = 0;
    // reverb
    float combL[4][2400], combR[4][2400];
    int combLen[4], combLenR[4], combIdx[4] = {0, 0, 0, 0}, combIdxR[4] = {0, 0, 0, 0};
    float combLp[8] = {0};
    float apL[2][700], apR[2][700];
    int apLen[2], apIdx[2] = {0, 0};
    float brown = 0;
    // generative ambient music
    std::atomic<float> musicTarget{0.f}, engineGain{1.f};
    float musicS = 0, engGainS = 1.f;
    double musicT = 0;
    int chord = 0;
    float padPh[5][2][4] = {{{0}}};
    float pluckPh = 0, pluckF = 440, pluckEnv = 0, nextPluck = 1.f, subPh = 0;
    float renderMusic(float dt, float& send);
};

}  // namespace ew
