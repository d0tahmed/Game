#include "sim.h"
#include <algorithm>

namespace ew {

static const float RHO0 = 1.184f;

void EngineSim::setup(const EngineSpec& s, const EngineLayout& L) {
    S = s;
    n = s.cylinders;
    Vd = PI * 0.25f * s.bore * s.bore * s.stroke * n;
    rL = L.r / L.Lr;
    rpm = 0; torque = 0; powerKw = 0; boost = 0; running = false; cranking = false; coolant = 22; egt = 0;
    dyno = false; dynoDone = false; curveN = 0; failure = 0; boostState = 0; iacI = 0;
    thetaDeg = 0;
}

float EngineSim::ve(float r) const {
    float x = r / std::max(500.f, S.vePeakRpm);
    float v;
    if (x < 1.f) v = 1.f - 0.30f * (1.f - x) * (1.f - x) - 0.08f * std::max(0.f, 0.35f - x);
    else v = 1.f - 0.45f * (x - 1.f) * (x - 1.f);
    return clampf(v * S.vePeak, 0.35f, 1.08f);
}

float EngineSim::steadyTorque(float r, float thr, const SimHealth& h, float boostBar) const {
    if (r < 1.f) return 0.f;
    bool diesel = S.fuel == Fuel::Diesel;
    float rk = r / 1000.f;
    float v = ve(r) * h.veMul;
    float pr;
    if (diesel) pr = 1.f;
    else {
        float A = 0.0035f + thr * thr * 0.9965f + iac;
        float sflow = A * 16.f / std::max(0.2f, rk * v);
        pr = sflow / std::sqrt(1.f + sflow * sflow);
    }
    float prt = pr * (1.f + boostBar);
    float mAir = v * Vd * RHO0 * prt;
    float fuel, lhv, afrv;
    if (diesel) {
        float pedal = clampf(thr + iac, 0.f, 1.f);
        fuel = pedal * mAir / 21.f;
        lhv = 42.8e6f;
        afrv = fuel > 1e-9f ? mAir / fuel : 99.f;
    } else {
        afrv = (thr > 0.85f || pr > 0.9f) ? 12.8f : 14.7f;
        fuel = mAir / afrv;
        lhv = 44.0e6f;
    }
    float seal = 0, fire = 0;
    for (int i = 0; i < n; ++i) {
        float s = clampf(h.seal[i], 0.f, 1.f);
        seal += std::pow(s, 1.3f);
        fire += clampf(h.ignite[i], 0.f, 1.f) * std::pow(s, 1.3f);
    }
    float frac = fire / n;
    float avgSeal = seal / n;
    float crEff = 1.f + (S.cr - 1.f) * (0.55f + 0.45f * avgSeal);
    float eta = (1.f - std::pow(crEff, -0.3f)) * 0.72f;
    if (diesel) eta *= 1.04f;
    float Wi = fuel * lhv * eta * frac;
    float Ti = Wi / (4.f * PI);
    float pmep = diesel ? 0.05f : (1.f - std::min(1.f, pr)) * 0.95f;
    float fmep = (0.6f + 0.09f * rk + 0.012f * rk * rk) * (diesel ? 1.3f : 1.f) * h.frictionMul;
    float Tl = (pmep + fmep) * 1e5f * Vd / (4.f * PI);
    return Ti - Tl;
}

void EngineSim::theoretical(float& pk, float& pkr, float& pn, float& pnr) const {
    SimHealth h;
    pk = pn = 0; pkr = pnr = 0;
    EngineSim tmp = *this;
    tmp.iac = 0;
    for (float r = 1000; r <= S.redline; r += 100) {
        float spool = S.boostBar > 0 ? smoothstepf(0.2f * S.redline, 0.5f * S.redline, r) : 0.f;
        float t = tmp.steadyTorque(r, 1.f, h, S.boostBar * spool);
        float kw = t * r * TAU / 60.f / 1000.f;
        if (kw > pk) { pk = kw; pkr = r; }
        if (t > pn) { pn = t; pnr = r; }
    }
}

void EngineSim::startDyno() {
    if (!running) return;
    dyno = true;
    dynoDone = false;
    curveN = 0;
    peakKw = peakNm = 0;
    dynoStart = std::max(S.idle * 1.6f, 0.28f * S.redline);
    dynoBin = dynoStart;
    dynoProgress = 0;
}

void EngineSim::step(float dt, const SimInputs& inRaw) {
    SimInputs in = inRaw;
    bool diesel = S.fuel == Fuel::Diesel;
    float omega = rpm * TAU / 60.f;
    if (dyno) in.throttle = 1.f;
    // ---- starting / stalling
    cranking = in.starter && !running && in.ignition;
    if (in.starter && !running) crankTime += dt; else if (!in.starter) crankTime = 0;
    if (cranking && H.interference) {
        failure = 2;
        cranking = false;
    }
    float catchRpm = diesel ? 170.f : 140.f;
    if (cranking && rpm > catchRpm && crankTime > (diesel ? 0.9f : 0.55f) && H.canStart) {
        float fire = 0;
        for (int i = 0; i < n; ++i) fire += H.ignite[i] * H.seal[i];
        if (fire / n > 0.35f) running = true;
    }
    if (!in.ignition) running = false;
    if (running && rpm < 180.f && !in.starter) running = false;
    // ---- idle control & limiter
    if (running) {
        float err = S.idle - rpm;
        float gain = diesel ? 4.f : 1.f;
        iacI = clampf(iacI + err * 0.00004f * gain * dt, -0.02f * gain, 0.03f * gain);
        float p = err * 0.00005f * gain;
        iac = clampf((diesel ? 0.05f : 0.002f) + p + iacI, 0.f, diesel ? 0.3f : 0.05f);
        if (in.throttle > 0.15f) iac *= 0.5f;
    } else { iac = 0; iacI = 0; }
    if (rpm > S.redline) limiter = true;
    else if (rpm < S.redline - 180.f) limiter = false;
    // ---- turbo
    float spool = smoothstepf(0.2f * S.redline, 0.5f * S.redline, rpm);
    float target = S.boostBar > 0 && running ? S.boostBar * spool * clampf(in.throttle * 1.4f - 0.15f, 0.f, 1.f) : 0.f;
    float tau = target > boostState ? 0.55f : 0.22f;
    boostState += (target - boostState) * (1.f - std::exp(-dt / tau));
    boost = boostState;
    // ---- torque
    float Tb = 0;
    float thr = limiter ? 0.f : in.throttle;
    if (running) {
        Tb = steadyTorque(rpm, thr, H, boost);
        if (limiter) Tb = std::min(Tb, -0.15f * std::fabs(steadyTorque(rpm, 0, H, 0)) - 5.f);
    } else {
        float rk = rpm / 1000.f;
        float fmep = (0.6f + 0.09f * rk + 0.012f * rk * rk) * H.frictionMul;
        Tb = -(fmep + 0.6f) * 1e5f * Vd / (4.f * PI) * std::min(1.f, rpm / 200.f + 0.3f);
        if (rpm < 1.f) Tb = 0;
    }
    float Tst = 0, Tcomp = 0;
    if (cranking) {
        Tst = std::max(0.f, (52.f * std::sqrt(Vd * 1000.f) + 12.f) * (1.f - rpm / 330.f));
        float per = Vd * 1000.f / n;
        Tcomp = -std::sin(thetaDeg * DEG * n * 0.5f) * 55.f * std::pow(per, 0.9f) * (S.cr / 10.f) * (n <= 2 ? 1.f : 2.f / std::sqrt((float)n)) *
                (diesel ? 0.8f : 1.f);
    }
    float Tload = 1.5f + 0.25e5f * Vd / (4.f * PI) * std::min(1.f, rpm / 600.f);
    float Jt = S.inertia;
    float domega;
    if (dyno && running) {
        float rate = 450.f + S.redline * 0.03f;  // rpm/s
        float wantDot = rate * TAU / 60.f;
        float tl = Tb - Tload - Jt * wantDot;
        domega = (Tb - Tload - std::max(0.f, tl)) / Jt;
        float wantRpm = std::max(dynoStart, rpm);
        if (rpm < dynoStart - 30.f) { domega = (Tb - Tload) / Jt; }
        (void)wantRpm;
        // log curve
        if (rpm >= dynoBin && curveN < 96) {
            float kw = Tb * omega / 1000.f;
            curveRpm[curveN] = rpm; curveNm[curveN] = Tb; curveKw[curveN] = kw;
            curveN++;
            if (kw > peakKw) { peakKw = kw; peakKwRpm = rpm; }
            if (Tb > peakNm) { peakNm = Tb; peakNmRpm = rpm; }
            dynoBin += 100.f;
        }
        dynoProgress = clampf((rpm - dynoStart) / (S.redline - dynoStart), 0.f, 1.f);
        if (rpm >= S.redline - 40.f) { dyno = false; dynoDone = true; }
    } else {
        domega = (Tb + Tst + Tcomp - Tload) / Jt;
    }
    omega = std::max(0.f, omega + domega * dt);
    rpm = omega * 60.f / TAU;
    if (!running && !cranking && rpm < 25.f) { rpm *= 0.9f; if (rpm < 1.f) rpm = 0; }
    thetaDeg = wrapDeg720(thetaDeg + rpm / 60.f * 360.f * dt);
    // ---- outputs
    torque += (Tb - torque) * (1.f - std::exp(-dt * 12.f));
    powerKw = torque * omega / 1000.f;
    float maxT = std::max(10.f, steadyTorque(std::max(rpm, 1000.f), 1.f, H, S.boostBar * spool));
    float ld = running ? clampf((Tb + 0.12f * maxT) / (maxT * 1.12f), 0.f, 1.f) : 0.f;
    if (limiter) ld = 0;
    load += (ld - load) * (1.f - std::exp(-dt * 15.f));
    float A = 0.0035f + thr * thr * 0.9965f + iac;
    float sflow = A * 16.f / std::max(0.2f, rpm / 1000.f * ve(rpm));
    mapBar = diesel ? 1.f + boost : (sflow / std::sqrt(1.f + sflow * sflow)) * (1.f + boost);
    if (!running) mapBar = 1.f;
    afr = diesel ? (running ? clampf(60.f - 40.f * thr, 18.f, 60.f) : 0.f) : ((thr > 0.85f) ? 12.8f : 14.7f);
    float oilBase = running || rpm > 50 ? (8.f + 52.f * std::min(1.f, rpm / 3000.f)) : 0.f;
    oilPsi += (oilBase * H.oilPressMul * (coolant > 80 ? 0.85f : 1.15f) - oilPsi) * (1.f - std::exp(-dt * 3.f));
    float coolTarget = running ? 90.f + (1.f - H.waterPump) * 38.f + H.coolantLeak * 30.f : 22.f;
    float ctau = running ? 25.f : 120.f;
    if (coolant < 88 || coolTarget > 92) coolant += (coolTarget - coolant) * (1.f - std::exp(-dt / ctau)) * (1.f + load);
    else coolant += (coolTarget - coolant) * (1.f - std::exp(-dt / 6.f));
    float egtT = running ? 0.12f + 0.88f * load * std::pow(rpm / S.redline, 0.6f) : 0.f;
    egt += (egtT - egt) * (1.f - std::exp(-dt / (egtT > egt ? 5.f : 9.f)));
    // roughness from missing cylinders
    float miss = 0;
    for (int i = 0; i < n; ++i) miss += 1.f - clampf(H.ignite[i] * std::pow(H.seal[i], 0.8f), 0.f, 1.f);
    roughness = running ? clampf(miss / n * 3.f + H.knock * 0.3f, 0.f, 1.f) : 0.f;
    // smoke
    if (diesel && in.throttle - prevThrottle > 0.02f) blackPuff = std::min(1.f, blackPuff + (in.throttle - prevThrottle) * 6.f);
    blackPuff *= std::exp(-dt * 1.5f);
    prevThrottle = in.throttle;
    smoke = 0; smokeType = 0;
    if (running) {
        float blue = H.oilBurn, white = H.coolantLeak + (coolant < 45 ? 0.15f : 0.f), black = H.rich + blackPuff + (diesel ? load * 0.08f : 0.f);
        if (blue >= white && blue >= black && blue > 0.05f) { smokeType = 1; smoke = blue; }
        else if (white >= black && white > 0.05f) { smokeType = 2; smoke = white; }
        else if (black > 0.05f) { smokeType = 3; smoke = black; }
        else { smokeType = 0; smoke = 0.08f; }
    }
    // catastrophic failure: weak rod bearing at sustained high rpm
    if (running && H.rodWeakness > 0.2f && rpm > S.redline * (0.95f - H.rodWeakness * 0.35f)) highRpmTime += dt;
    else highRpmTime = std::max(0.f, highRpmTime - dt * 0.5f);
    if (highRpmTime > 1.5f && failure == 0) { failure = 1; running = false; }
    if (running) fuelUsed += dt;
}

float EngineSim::cylVolume(float c) const {
    float a = c * DEG;
    float x = (1.f - std::cos(a)) + (1.f - std::sqrt(std::max(0.f, 1.f - rL * rL * std::sin(a) * std::sin(a)))) / std::max(0.05f, rL);
    float vc = 1.f / (S.cr - 1.f);
    float v = vc + x * 0.5f;
    return v / (vc + 1.f);
}

float EngineSim::cylPressure(float c) const {
    c = wrapDeg720(c);
    float pin = running ? mapBar : 1.f;
    if (!running && rpm < 1.f) return 1.f;
    float vc = 1.f / (S.cr - 1.f);
    float vivc = cylVolume(IVC) * (vc + 1.f);
    auto Vabs = [&](float cc) { return cylVolume(cc) * (vc + 1.f); };
    if (c >= 360.f && c < IVC) return pin;
    if (c >= 180.f && c < 360.f) return 1.1f;
    float cc = c >= IVC ? c - 720.f : c;  // -130 .. 180
    float pm = pin * std::pow(vivc / Vabs(c), 1.32f);
    float k = running ? (S.fuel == Fuel::Diesel ? 2.6f : 3.4f) * (0.2f + 0.8f * load) : 0.f;
    float start = -14.f, dur = 55.f;
    float xb = cc < start ? 0.f : 1.f - std::exp(-5.f * std::pow(std::min(1.f, (cc - start) / dur), 3.f));
    float p = pm * (1.f + k * xb);
    if (cc > EVO) {
        float t = (cc - EVO) / 50.f;
        p = p + (1.1f - p) * std::min(1.f, t);
    }
    return std::max(0.3f, p);
}

}  // namespace ew
