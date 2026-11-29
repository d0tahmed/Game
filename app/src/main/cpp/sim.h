// Enginewright - engine physics: mean-value thermodynamics, crank dynamics, dyno, faults
#pragma once
#include "engine_spec.h"

namespace ew {

struct SimHealth {
    float seal[16];       // compression seal per cylinder (rings, valves, head gasket)
    float ignite[16];     // probability the cylinder fires (plug, coil, injector)
    float veMul = 1;      // cam timing / breathing
    float frictionMul = 1;
    float oilPressMul = 1;
    float knock = 0;      // rod/main bearing knock
    float rattle = 0;     // timing chain rattle
    float exhLeak = 0;
    float coolantLeak = 0;  // white smoke + overheat
    float oilBurn = 0;      // blue smoke
    float rich = 0;         // black smoke
    float waterPump = 1;    // cooling capacity
    bool canStart = true;
    bool interference = false;  // valves hit pistons when cranked
    float rodWeakness = 0;      // risk of spinning a bearing at high rpm (0..1)
    int weakRodCyl = -1;
    SimHealth() { for (int i = 0; i < 16; ++i) { seal[i] = 1; ignite[i] = 1; } }
};

struct SimInputs {
    float throttle = 0;
    bool ignition = false;
    bool starter = false;
};

class EngineSim {
public:
    void setup(const EngineSpec& s, const EngineLayout& L);
    void setHealth(const SimHealth& h) { H = h; }
    const SimHealth& health() const { return H; }
    void step(float dt, const SimInputs& in);
    void startDyno();
    void stopDyno() { dyno = false; }
    void stopEngine() { running = false; }

    // steady-state brake torque at WOT (for curves)
    float steadyTorque(float rpm, float throttle, const SimHealth& h, float boostBar) const;
    void theoretical(float& peakKw, float& peakKwRpm, float& peakNm, float& peakNmRpm) const;

    // cylinder pressure (bar) and volume fraction for a cycle angle (0 = TDC compression)
    float cylPressure(float cycleDeg) const;
    float cylVolume(float cycleDeg) const;  // 0..1 of max

    // outputs
    float rpm = 0, torque = 0, powerKw = 0, boost = 0, mapBar = 0, oilPsi = 0, coolant = 20, egt = 0, load = 0, afr = 14.7f;
    float thetaDeg = 0;
    bool running = false, cranking = false, limiter = false;
    float roughness = 0, smoke = 0;
    int smokeType = 0;  // 0 none/vapour, 1 blue, 2 white, 3 black
    bool dyno = false;
    float dynoProgress = 0;
    int curveN = 0;
    float curveRpm[96], curveNm[96], curveKw[96];
    float peakKw = 0, peakKwRpm = 0, peakNm = 0, peakNmRpm = 0;
    bool dynoDone = false;
    int failure = 0;  // 1 = bearing spun, 2 = valves bent
    float crankTime = 0;
    float fuelUsed = 0;

private:
    float ve(float r) const;
    EngineSpec S;
    float Vd = 0.0016f;
    int n = 4;
    SimHealth H;
    float iac = 0.0f, iacI = 0.f;
    float boostState = 0;
    float dynoStart = 0, dynoBin = 0;
    float highRpmTime = 0;
    float prevThrottle = 0;
    float blackPuff = 0;
    float lastLoad = 0;
    float rL = 0, CHr = 0;
};

}  // namespace ew
