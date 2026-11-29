#include "engine_spec.h"

namespace ew {

static std::vector<EngineSpec> buildCatalog() {
    std::vector<EngineSpec> c;
    {
        EngineSpec e;
        e.id = "thumper450"; e.name = "Thumper 450"; e.tagline = "Single-cylinder 449cc DOHC";
        e.desc = "A high-revving single from the dirt-bike world. Few parts, big lessons: the perfect first build.";
        e.layout = Layout::Single; e.cylinders = 1; e.bore = 0.096f; e.stroke = 0.0621f; e.rod = 0.1055f;
        e.cr = 12.5f; e.valvesPerCyl = 4; e.redline = 10500; e.idle = 1650; e.firing = {1};
        e.vePeak = 1.02f; e.vePeakRpm = 8300; e.inertia = 0.022f; e.kitPrice = 0; e.sellBase = 1900;
        e.repUnlock = 0; e.difficulty = 1; e.finned = true; e.ironBlock = false;
        e.coverColor = {0.72f, 0.05f, 0.02f}; e.exhaustLen = 1.1f; e.mufflerCut = 2600; e.bark = 1.3f;
        e.mainNm = 45; e.rodNm = 35; e.head1Nm = 20; e.head2Nm = 45; e.flywheelNm = 70; e.pulleyNm = 95; e.camBoltNm = 18;
        c.push_back(e);
    }
    {
        EngineSpec e;
        e.id = "street16"; e.name = "Street 1.6"; e.tagline = "Inline-4 1598cc DOHC 16V";
        e.desc = "The world's favourite layout. A free-revving aluminium-head four with a cast-iron block.";
        e.layout = Layout::Inline; e.cylinders = 4; e.bore = 0.079f; e.stroke = 0.0815f; e.rod = 0.133f;
        e.cr = 10.5f; e.redline = 7000; e.idle = 820; e.firing = {1, 3, 4, 2};
        e.vePeak = 0.93f; e.vePeakRpm = 4600; e.inertia = 0.12f; e.kitPrice = 2400; e.sellBase = 4300;
        e.repUnlock = 0; e.difficulty = 2; e.coverColor = {0.04f, 0.04f, 0.045f};
        e.exhaustLen = 2.4f; e.mufflerCut = 1200; e.bark = 0.9f;
        e.mainNm = 70; e.rodNm = 43; e.head1Nm = 30; e.head2Nm = 80; e.flywheelNm = 88; e.pulleyNm = 145;
        c.push_back(e);
    }
    {
        EngineSpec e;
        e.id = "city10t"; e.name = "City 1.0 Turbo"; e.tagline = "Inline-3 999cc DOHC turbo";
        e.desc = "A tiny three-pot with a big turbo. Uneven-sounding, punchy and full of modern tricks.";
        e.layout = Layout::Inline; e.cylinders = 3; e.bore = 0.0719f; e.stroke = 0.082f; e.rod = 0.1376f;
        e.cr = 10.0f; e.boostBar = 1.05f; e.redline = 6500; e.idle = 780; e.firing = {1, 2, 3};
        e.vePeak = 0.90f; e.vePeakRpm = 3800; e.inertia = 0.085f; e.kitPrice = 2900; e.sellBase = 5200;
        e.repUnlock = 3; e.difficulty = 2; e.ironBlock = false; e.coverColor = {0.05f, 0.14f, 0.45f};
        e.exhaustLen = 2.6f; e.mufflerCut = 1000; e.bark = 0.85f;
        e.mainNm = 65; e.rodNm = 40; e.head1Nm = 28; e.head2Nm = 75; e.flywheelNm = 80; e.pulleyNm = 140;
        c.push_back(e);
    }
    {
        EngineSpec e;
        e.id = "boxer20"; e.name = "Boxer 2.0"; e.tagline = "Flat-4 1994cc DOHC 16V";
        e.desc = "Horizontally opposed pistons punch at each other. Low centre of gravity and that famous rumble.";
        e.layout = Layout::Boxer; e.cylinders = 4; e.bore = 0.084f; e.stroke = 0.090f; e.rod = 0.130f;
        e.cr = 10.2f; e.redline = 6800; e.idle = 750; e.firing = {1, 3, 2, 4};
        e.vePeak = 0.92f; e.vePeakRpm = 4400; e.inertia = 0.13f; e.kitPrice = 3800; e.sellBase = 6600;
        e.repUnlock = 6; e.difficulty = 3; e.ironBlock = false; e.coverColor = {0.55f, 0.02f, 0.03f};
        e.exhaustLen = 2.5f; e.mufflerCut = 1100; e.unequalHeaders = 1.f; e.bark = 1.0f;
        e.mainNm = 50; e.rodNm = 45; e.head1Nm = 30; e.head2Nm = 90; e.flywheelNm = 75; e.pulleyNm = 125;
        c.push_back(e);
    }
    {
        EngineSpec e;
        e.id = "v6_35"; e.name = "Tourer 3.5 V6"; e.tagline = "60-degree V6 3456cc DOHC 24V";
        e.desc = "Smooth 60-degree vee with split-pin crankshaft. Two heads, four camshafts, twenty-four valves.";
        e.layout = Layout::Vee; e.cylinders = 6; e.vAngleDeg = 60; e.bore = 0.094f; e.stroke = 0.083f; e.rod = 0.152f;
        e.cr = 10.8f; e.redline = 6800; e.idle = 700; e.firing = {1, 2, 3, 4, 5, 6};
        e.vePeak = 0.95f; e.vePeakRpm = 4700; e.inertia = 0.18f; e.kitPrice = 5400; e.sellBase = 9400;
        e.repUnlock = 10; e.difficulty = 3; e.ironBlock = false; e.coverColor = {0.62f, 0.62f, 0.64f};
        e.exhaustLen = 2.6f; e.mufflerCut = 1250; e.bark = 1.0f;
        e.mainNm = 80; e.rodNm = 50; e.head1Nm = 40; e.head2Nm = 95; e.flywheelNm = 95; e.pulleyNm = 160;
        c.push_back(e);
    }
    {
        EngineSpec e;
        e.id = "i6_30"; e.name = "Straight Six 3.0"; e.tagline = "Inline-6 2998cc DOHC 24V";
        e.desc = "Perfect primary and secondary balance. Silky smooth and a howl that hardens toward redline.";
        e.layout = Layout::Inline; e.cylinders = 6; e.bore = 0.084f; e.stroke = 0.0902f; e.rod = 0.135f;
        e.cr = 10.2f; e.redline = 7000; e.idle = 700; e.firing = {1, 5, 3, 6, 2, 4};
        e.vePeak = 0.94f; e.vePeakRpm = 4500; e.inertia = 0.2f; e.kitPrice = 6200; e.sellBase = 10800;
        e.repUnlock = 14; e.difficulty = 4; e.coverColor = {0.07f, 0.09f, 0.10f};
        e.exhaustLen = 2.7f; e.mufflerCut = 1500; e.bark = 1.05f;
        e.mainNm = 75; e.rodNm = 48; e.head1Nm = 35; e.head2Nm = 90; e.flywheelNm = 105; e.pulleyNm = 165;
        c.push_back(e);
    }
    {
        EngineSpec e;
        e.id = "diesel25"; e.name = "Workhorse 2.5 TD"; e.tagline = "Inline-4 2494cc turbo-diesel";
        e.desc = "Compression-ignition torque monster. No spark plugs: heat of compression lights the fuel.";
        e.layout = Layout::Inline; e.cylinders = 4; e.bore = 0.092f; e.stroke = 0.094f; e.rod = 0.155f;
        e.cr = 16.5f; e.fuel = Fuel::Diesel; e.boostBar = 1.3f; e.redline = 4500; e.idle = 760;
        e.firing = {1, 3, 4, 2}; e.vePeak = 0.90f; e.vePeakRpm = 2600; e.inertia = 0.30f;
        e.kitPrice = 5000; e.sellBase = 8600; e.repUnlock = 18; e.difficulty = 4;
        e.coverColor = {0.10f, 0.10f, 0.10f}; e.blockPaint = {0.06f, 0.10f, 0.20f};
        e.exhaustLen = 2.9f; e.mufflerCut = 900; e.bark = 0.8f;
        e.mainNm = 100; e.rodNm = 60; e.head1Nm = 50; e.head2Nm = 120; e.flywheelNm = 120; e.pulleyNm = 190;
        c.push_back(e);
    }
    {
        EngineSpec e;
        e.id = "v8_62"; e.name = "Muscle 6.2 V8"; e.tagline = "90-degree V8 6162cc OHV 16V";
        e.desc = "Cross-plane crank, pushrods and a single cam in the block. The burble is the point.";
        e.layout = Layout::Vee; e.cylinders = 8; e.vAngleDeg = 90; e.bore = 0.10325f; e.stroke = 0.092f; e.rod = 0.15405f;
        e.cr = 10.5f; e.vt = Valvetrain::OHV; e.valvesPerCyl = 2; e.redline = 6600; e.idle = 650;
        e.firing = {1, 8, 7, 2, 6, 5, 4, 3}; e.vePeak = 0.93f; e.vePeakRpm = 4600; e.inertia = 0.26f;
        e.kitPrice = 8200; e.sellBase = 14500; e.repUnlock = 22; e.difficulty = 5;
        e.coverColor = {0.05f, 0.05f, 0.055f}; e.blockPaint = {0.75f, 0.22f, 0.02f};
        e.exhaustLen = 2.2f; e.mufflerCut = 1050; e.bark = 1.35f;
        e.mainNm = 110; e.rodNm = 55; e.head1Nm = 40; e.head2Nm = 100; e.flywheelNm = 100; e.pulleyNm = 320;
        c.push_back(e);
    }
    {
        EngineSpec e;
        e.id = "v12_60"; e.name = "Grand 6.0 V12"; e.tagline = "60-degree V12 5998cc DOHC 48V";
        e.desc = "Twelve cylinders, four cams, forty-eight valves. Overlapping power strokes and a scream to 8200.";
        e.layout = Layout::Vee; e.cylinders = 12; e.vAngleDeg = 60; e.numbering = Numbering::Sequential;
        e.bore = 0.089f; e.stroke = 0.080f; e.rod = 0.1435f; e.cr = 11.2f; e.redline = 8200; e.idle = 900;
        e.firing = {1, 7, 5, 11, 3, 9, 6, 12, 2, 8, 4, 10}; e.vePeak = 0.97f; e.vePeakRpm = 5600;
        e.inertia = 0.28f; e.kitPrice = 15500; e.sellBase = 27000; e.repUnlock = 30; e.difficulty = 5;
        e.ironBlock = false; e.coverColor = {0.70f, 0.02f, 0.01f};
        e.exhaustLen = 2.4f; e.mufflerCut = 1900; e.bark = 1.1f;
        e.mainNm = 85; e.rodNm = 50; e.head1Nm = 40; e.head2Nm = 95; e.flywheelNm = 110; e.pulleyNm = 180;
        c.push_back(e);
    }
    return c;
}

const std::vector<EngineSpec>& engineCatalog() {
    static std::vector<EngineSpec> cat = buildCatalog();
    return cat;
}

const EngineSpec* findEngine(const std::string& id) {
    for (const EngineSpec& e : engineCatalog())
        if (e.id == id) return &e;
    return nullptr;
}

static float angDiff360(float a, float b) {
    float d = std::fabs(wrapDeg360(a - b));
    return d > 180.f ? 360.f - d : d;
}

EngineLayout computeLayout(const EngineSpec& s) {
    EngineLayout L{};
    L.B = s.bore; L.S = s.stroke; L.r = s.stroke * 0.5f; L.Lr = s.rod;
    L.CH = (s.layout == Layout::Single ? 0.30f : 0.36f) * s.bore;
    L.deck = L.r + L.Lr + L.CH + 0.0008f;
    L.pitch = s.bore + std::max(0.011f, 0.17f * s.bore);
    bool paired = s.layout == Layout::Vee || s.layout == Layout::Boxer;
    L.stagger = paired ? 0.25f * s.bore : 0.f;
    L.Rm = 0.29f * s.bore; L.Rp = 0.245f * s.bore;
    L.wMain = 0.22f * s.bore;
    L.wRod = paired ? L.stagger * 0.92f : 0.25f * s.bore;
    bool dohc = s.vt == Valvetrain::DOHC;
    L.headH = (dohc ? 1.05f : 0.92f) * s.bore;
    L.headW = (dohc ? 2.1f : 1.85f) * s.bore;
    L.blockW = 1.62f * s.bore;
    L.gasketT = 0.0012f;
    L.camR = 0.17f * s.bore;
    if (s.valvesPerCyl >= 4) { L.valveR_in = 0.2f * s.bore; L.valveR_ex = 0.17f * s.bore; }
    else { L.valveR_in = 0.25f * s.bore; L.valveR_ex = 0.2f * s.bore; }
    L.valveLift = 0.11f * s.bore;

    int nb = (s.layout == Layout::Single || s.layout == Layout::Inline) ? 1 : 2;
    int n = s.cylinders;
    L.cylPerBank = n / nb;
    int cpb = L.cylPerBank;

    // cylinders
    L.cyl.resize(n);
    for (int k = 1; k <= n; ++k) {
        CylLayout& c = L.cyl[k - 1];
        c.number = k;
        if (nb == 1) { c.bank = 0; c.pos = k - 1; }
        else if (s.numbering == Numbering::OddEven) { c.bank = (k - 1) % 2; c.pos = (k - 1) / 2; }
        else { c.bank = (k - 1) / cpb; c.pos = (k - 1) % cpb; }
        c.x = ((cpb - 1) * 0.5f - c.pos) * L.pitch + (nb == 2 ? (c.bank == 0 ? L.stagger * 0.5f : -L.stagger * 0.5f) : 0.f);
    }
    for (size_t i = 0; i < s.firing.size(); ++i) {
        int cn = s.firing[i];
        if (cn >= 1 && cn <= n) L.cyl[cn - 1].fireDeg = 720.f * i / n;
    }
    // banks
    float half = s.layout == Layout::Boxer ? 90.f : s.vAngleDeg * 0.5f;
    float sign = 1.f;
    if (nb == 2) {
        float best = 1e9f;
        for (float sg : {1.f, -1.f}) {
            float cost = 0;
            for (int p = 0; p < cpb; ++p) {
                float a0 = 0, a1 = 0;
                for (const CylLayout& c : L.cyl) {
                    if (c.pos != p) continue;
                    float beta = (c.bank == 0 ? sg : -sg) * half;
                    float al = wrapDeg360(beta - c.fireDeg);
                    if (c.bank == 0) a0 = al; else a1 = al;
                }
                float d = angDiff360(a0, a1);
                if (s.layout == Layout::Boxer) d = std::fabs(180.f - d);
                cost += d;
            }
            if (cost < best - 1e-3f) { best = cost; sign = sg; }
        }
    }
    L.banks.resize(nb);
    for (int b = 0; b < nb; ++b) {
        BankLayout& bk = L.banks[b];
        bk.betaDeg = nb == 1 ? 0.f : (b == 0 ? sign : -sign) * half;
        float be = bk.betaDeg * DEG;
        bk.u = {0, std::cos(be), std::sin(be)};
        bk.w = {0, -std::sin(be), std::cos(be)};
        bk.frame = basis({1, 0, 0}, bk.u, bk.w, {0, 0, 0});
    }
    for (int i = 0; i < n; ++i) {
        CylLayout& c = L.cyl[i];
        L.banks[c.bank].cyls.push_back(i);
        c.alphaDeg = wrapDeg360(L.banks[c.bank].betaDeg - c.fireDeg);
    }
    // mains & throws
    for (int k = 0; k <= cpb; ++k) L.mainX.push_back(((cpb - 1) * 0.5f - k + 0.5f) * L.pitch);
    for (int p = 0; p < cpb; ++p) L.throwX.push_back(((cpb - 1) * 0.5f - p) * L.pitch);
    L.xFront = cpb * L.pitch * 0.5f + L.stagger * 0.5f + 0.06f * s.bore;
    L.xRear = -L.xFront;
    L.blockLen = L.xFront - L.xRear;
    L.railY = s.layout == Layout::Boxer ? -L.blockW * 0.5f : -(L.r + 0.30f * s.bore);
    L.panDepth = 1.0f * s.bore;
    L.camBlockY = L.r + 0.62f * s.bore;
    float tall = L.deck + L.headH + 0.4f * s.bore;
    L.size = std::max(L.blockLen * 0.62f, tall * 0.85f);
    return L;
}

static float bump(float c, float o, float cl) {
    if (c < o || c > cl) return 0.f;
    float s = (c - o) / (cl - o);
    float v = std::sin(PI * s);
    return v * v;
}
float valveLiftIntake(float c) { return bump(wrapDeg720(c), IVO, IVC); }
float valveLiftExhaust(float c) { return bump(wrapDeg720(c), EVO, EVC); }

}  // namespace ew
