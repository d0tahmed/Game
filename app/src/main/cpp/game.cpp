#include "game.h"
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <sstream>
#include "platform.h"

namespace ew {

static const float kWorkFrame = 0.7f, kHeroFrame = 0.7f;

// ------------------------------------------------------------------ json helpers
static std::string jstr(const std::string& s) {
    std::string o = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if (c == '\n') o += "\\n";
        else if ((unsigned char)c < 0x20) o += ' ';
        else o += c;
    }
    o += '"';
    return o;
}
static std::string jnum(float v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.4g", std::isfinite(v) ? v : 0.f);
    return b;
}
static const char* fastenName(Fasten f) {
    switch (f) {
        case Fasten::Snug: return "snug";
        case Fasten::Torque: return "torque";
        case Fasten::AlignRing: return "ring";
        case Fasten::AlignTiming: return "timing";
        default: return "none";
    }
}
static bool isVirtual(int kind) { return kind == PK_PISTON_INSERT || kind == PK_HEAD_INSTALL; }
static bool isShellKind(int k) {
    return k == PK_BLOCK || k == PK_HEAD || k == PK_VALVE_COVER || k == PK_TIMING_COVER || k == PK_OIL_PAN || k == PK_INTAKE_MANIFOLD ||
           k == PK_HEAD_GASKET || k == PK_VC_GASKET || k == PK_TIMING_COVER_GASKET || k == PK_PAN_GASKET || k == PK_CAM_CAP;
}
static bool isBearing(int k) { return k == PK_MAIN_SHELL_UP || k == PK_MAIN_SHELL_LO || k == PK_ROD_SHELL_UP || k == PK_ROD_SHELL_LO; }

Game::Game() { audio.init(48000); }
Game::~Game() = default;

std::string Game::catalogJson() {
    std::string o = "[";
    bool first = true;
    for (const EngineSpec& s : engineCatalog()) {
        EngineLayout L = computeLayout(s);
        EngineSim sim;
        sim.setup(s, L);
        float pk, pkr, pn, pnr;
        sim.theoretical(pk, pkr, pn, pnr);
        float disp = PI * 0.25f * s.bore * s.bore * s.stroke * s.cylinders * 1e6f;
        if (!first) o += ",";
        first = false;
        o += "{\"id\":" + jstr(s.id) + ",\"name\":" + jstr(s.name) + ",\"tag\":" + jstr(s.tagline) + ",\"desc\":" + jstr(s.desc) +
             ",\"cyl\":" + std::to_string(s.cylinders) + ",\"cc\":" + jnum(disp) + ",\"bore\":" + jnum(s.bore * 1000) +
             ",\"stroke\":" + jnum(s.stroke * 1000) + ",\"cr\":" + jnum(s.cr) + ",\"redline\":" + jnum(s.redline) +
             ",\"kw\":" + jnum(pk) + ",\"kwRpm\":" + jnum(pkr) + ",\"nm\":" + jnum(pn) + ",\"nmRpm\":" + jnum(pnr) +
             ",\"price\":" + jnum(s.kitPrice) + ",\"sell\":" + jnum(s.sellBase) + ",\"rep\":" + std::to_string(s.repUnlock) +
             ",\"diff\":" + std::to_string(s.difficulty) + ",\"diesel\":" + (s.fuel == Fuel::Diesel ? "true" : "false") +
             ",\"turbo\":" + (s.boostBar > 0 ? "true" : "false") + ",\"ohv\":" + (s.vt == Valvetrain::OHV ? "true" : "false") +
             ",\"banks\":" + std::to_string((int)L.banks.size()) + "}";
    }
    return o + "]";
}

std::string Game::planSummaryJson(const std::string& id) {
    const EngineSpec* s = findEngine(id);
    if (!s) return "{}";
    Plan p = buildPlan(*s);
    int n = 0, bolts = 0, gaskets = 0;
    for (const PartInst& pi : p.parts) {
        if (isVirtual(pi.kind)) continue;
        n++;
        Fasten f = kindInfo(pi.kind).fasten;
        if (f == Fasten::Snug || f == Fasten::Torque) bolts++;
        if (std::strstr(kindInfo(pi.kind).name, "Gasket") || std::strstr(kindInfo(pi.kind).name, "Seal")) gaskets++;
    }
    return "{\"parts\":" + std::to_string(n) + ",\"fasteners\":" + std::to_string(bolts) + ",\"seals\":" + std::to_string(gaskets) + "}";
}

// ------------------------------------------------------------------ GL lifecycle
void Game::onSurfaceCreated() {
    if (glReady) R.onContextLost();
    R.init();
    glReady = true;
    if (plan && !meshesUploaded) uploadMeshes();
}

void Game::onSurfaceChanged(int w, int h) {
    width = std::max(1, w);
    height = std::max(1, h);
    R.resize(width, height);
}

void Game::uploadMeshes() {
    R.releaseMeshes();
    gpuMesh.clear();
    for (const MeshData& md : plan->meshes) gpuMesh.push_back(R.upload(md));
    MeshData fl;
    MeshBuilder mb(fl);
    std::vector<vec2> prof = {{7.f, -0.86f}, {0, -0.86f}};
    mb.lathe(prof, 64);
    fl.computeBounds();
    floorMesh = R.upload(fl);
    unitCylMesh = plan->findMesh("unit_cyl");
    unitSphereMesh = plan->findMesh("unit_sphere");
    meshesUploaded = true;
}

void Game::applyMaterials() {
    auto M = [&](int id, vec3 a, float metal, float rough, int surf, vec3 e = {0, 0, 0}) {
        MaterialDef d;
        d.albedo = a; d.metal = metal; d.rough = rough; d.surf = surf; d.emissive = e;
        R.setMaterial(id, d);
    };
    M(M_IRON, {0.30f, 0.30f, 0.31f}, 0.85f, 0.6f, 1);
    M(M_ALU_CAST, {0.66f, 0.66f, 0.67f}, 1.f, 0.48f, 1);
    M(M_ALU_MACH, {0.86f, 0.86f, 0.87f}, 1.f, 0.26f, 2);
    M(M_STEEL, {0.46f, 0.46f, 0.48f}, 1.f, 0.38f, 2);
    M(M_STEEL_POLISH, {0.88f, 0.88f, 0.9f}, 1.f, 0.14f, 2);
    M(M_BOLT_BLACK, {0.05f, 0.05f, 0.055f}, 0.75f, 0.36f, 0);
    M(M_BOLT_ZINC, {0.78f, 0.72f, 0.5f}, 1.f, 0.3f, 0);
    M(M_BEARING, {0.84f, 0.79f, 0.7f}, 1.f, 0.2f, 2);
    M(M_MLS, {0.6f, 0.6f, 0.62f}, 1.f, 0.36f, 3);
    M(M_FIBER, {0.42f, 0.34f, 0.24f}, 0.f, 0.85f, 3);
    M(M_RUBBER, {0.03f, 0.03f, 0.03f}, 0.f, 0.72f, 3);
    vec3 cc = plan ? plan->spec.coverColor : vec3(0.6f, 0.05f, 0.04f);
    M(M_PAINT_COVER, cc, 0.15f, 0.38f, 3);
    vec3 bp = plan ? plan->spec.blockPaint : vec3(0, 0, 0);
    if (bp.x + bp.y + bp.z < 0.01f) bp = {0.08f, 0.08f, 0.085f};
    M(M_PAINT_BLOCK, bp, 0.05f, 0.45f, 1);
    M(M_CERAMIC, {0.9f, 0.9f, 0.88f}, 0.f, 0.18f, 0);
    M(M_COPPER, {0.95f, 0.62f, 0.5f}, 1.f, 0.3f, 2);
    M(M_CHROME, {0.95f, 0.95f, 0.97f}, 1.f, 0.07f, 0);
    M(M_PLASTIC, {0.03f, 0.03f, 0.035f}, 0.f, 0.5f, 3);
    M(M_EXHAUST, {0.38f, 0.32f, 0.28f}, 1.f, 0.5f, 1);
    M(M_STAND, {0.085f, 0.09f, 0.1f}, 0.75f, 0.34f, 3);
    M(M_FLOOR, {0.26f, 0.25f, 0.24f}, 0.f, 0.6f, 5);
    M(M_BENCH, {0.16f, 0.18f, 0.22f}, 0.6f, 0.42f, 3);
    M(M_MATT, {0.04f, 0.045f, 0.05f}, 0.f, 0.9f, 3);
    M(M_RING, {0.2f, 0.2f, 0.22f}, 1.f, 0.3f, 2);
    M(M_BRASS, {0.9f, 0.7f, 0.35f}, 1.f, 0.3f, 2);
    M(M_FILTER, {0.02f, 0.11f, 0.42f}, 0.2f, 0.3f, 0);
    M(M_SPRING, {0.22f, 0.24f, 0.3f}, 1.f, 0.32f, 0);
    M(M_MARK, {0.95f, 0.85f, 0.1f}, 0.f, 0.4f, 0, {0.7f, 0.55f, 0.05f});
    M(M_TOOL, {0.92f, 0.92f, 0.94f}, 1.f, 0.1f, 0);
    M(M_GRIP, {0.55f, 0.04f, 0.02f}, 0.f, 0.55f, 3);
}

void Game::configureAudio() {
    EngineAudioConfig c;
    const EngineSpec& s = plan->spec;
    const EngineLayout& L = plan->L;
    c.cyl = s.cylinders;
    c.banks = (int)L.banks.size();
    c.diesel = s.fuel == Fuel::Diesel;
    c.ohv = s.vt == Valvetrain::OHV;
    c.boostMax = s.boostBar;
    c.exhaustLen = s.exhaustLen;
    c.muffler = s.mufflerCut;
    c.bark = s.bark;
    c.redline = s.redline;
    c.rumble = (s.layout == Layout::Boxer) ? 0.9f : (s.vt == Valvetrain::OHV && s.cylinders == 8) ? 1.f
             : (s.cylinders == 3 || s.cylinders == 1) ? 0.7f : (s.cylinders >= 12 ? 0.1f : 0.25f);
    for (int i = 0; i < c.cyl && i < 16; ++i) {
        c.fireDeg[i] = L.cyl[i].fireDeg;
        c.bank[i] = L.cyl[i].bank;
        float d = 0.0006f + L.cyl[i].pos * 0.00018f;
        if (s.unequalHeaders > 0.5f) d += (L.cyl[i].pos % 2) * 0.0016f;
        c.runnerDelay[i] = d;
    }
    audio.configure(c);
}

// ------------------------------------------------------------------ session
void Game::loadSession(const std::string& id, Mode m, const std::string& faults, const std::string& resume) {
    const EngineSpec* s = findEngine(id);
    if (!s) { toast("Unknown engine", "bad"); return; }
    plan.reset(new Plan(buildPlan(*s)));
    engineId = id;
    mode = m;
    buildMode = m == Mode::Repair ? Mode::Repair : Mode::Build;
    meshesUploaded = false;
    selKind = -1; removeMode = false; inspectMode = false; explode = explodeGoal = 0; xray = false;
    activeTorque = activeAlign = -1;
    partsCost = 0; sessionTime = 0; snapped = 0; outOfSeq = 0; completeEmitted = false;
    ignition = starter = false;
    particles.clear();
    faultsStr = faults;
    const EngineLayout& L = plan->L;
    pistonM.assign(L.cyl.size(), mat4());
    rodM.assign(L.cyl.size(), mat4());
    camM.assign(plan->cams.size(), mat4());
    valveLift.assign(plan->valves.size(), 0.f);
    camErr.assign(L.banks.size(), 0.f);
    bool full = m == Mode::Repair || m == Mode::Showcase;
    for (PartInst& p : plan->parts) {
        Fasten f = kindInfo(p.kind).fasten;
        p.installed = full;
        p.fastened = full || f == Fasten::None;
        p.torque = full && p.stages ? p.torqueStages[p.stages - 1] : 0;
        p.stage = full ? p.stages : 0;
        p.align = (f == Fasten::AlignRing) ? p.alignTarget : 0;
        p.animDir = 0;
        p.animT = isVirtual(p.kind) ? (full ? 1.f : 0.f) : 1.f;
        p.lubed = full;
        p.quality = 1;
    }
    plan->parts[plan->block].installed = true;
    plan->parts[plan->block].fastened = true;
    if (!resume.empty()) deserialize(resume);
    if (m == Mode::Repair && resume.empty()) applyFaults(faults);
    sim.setup(*s, L);
    computeHealth();
    configureAudio();
    audio.setEngineMute(false);
    standRoll = standRollGoal = 0;
    assemblyCrank = assemblyCrankGoal = 0;
    thetaVis = 0;
    if (glReady) { uploadMeshes(); }
    applyMaterials();
    computeEngineBounds();
    if (m == Mode::Showcase) heroCamera(true); else resetCamera(true);
    int total = 0;
    for (const PartInst& p : plan->parts) if (!isVirtual(p.kind)) total++;
    const char* mn = m == Mode::Build ? "build" : m == Mode::Repair ? "repair" : m == Mode::Showcase ? "showcase" : "run";
    emit("{\"t\":\"loaded\",\"mode\":" + jstr(mn) + ",\"engine\":" + jstr(id) + ",\"name\":" + jstr(s->name) +
         ",\"total\":" + std::to_string(total) + "}");
    trayDirty = true;
    if (m == Mode::Showcase) {
        mode = Mode::Showcase;
        ignition = true;
        sim.running = true;
        sim.rpm = s->idle;
    }
}

void Game::applyFaults(const std::string& faults) {
    auto& P = plan->parts;
    auto setKind = [&](int kind, int cyl, int bank, uint8_t cond) {
        for (PartInst& p : P) {
            if (p.kind != kind) continue;
            int pc = p.cyl;
            if (p.parent == P_PISTON || p.parent == P_ROD) pc = p.pid;
            if (p.parent == P_VALVE || p.parent == P_SPRING) pc = plan->valves[p.pid].cyl;
            if (cyl >= 0 && pc != cyl) continue;
            if (bank >= 0 && p.bank >= 0 && p.bank != bank) continue;
            p.cond = std::max(p.cond, cond);
        }
    };
    std::stringstream ss(faults);
    std::string tok;
    int n = plan->spec.cylinders;
    while (std::getline(ss, tok, ',')) {
        if (tok.empty()) continue;
        std::string k = tok, a1, a2;
        size_t c1 = tok.find(':');
        if (c1 != std::string::npos) {
            k = tok.substr(0, c1);
            std::string rest = tok.substr(c1 + 1);
            size_t c2 = rest.find(':');
            a1 = rest.substr(0, c2);
            if (c2 != std::string::npos) a2 = rest.substr(c2 + 1);
        }
        int v1 = a1.empty() ? 0 : std::atoi(a1.c_str());
        int v2 = a2.empty() ? 0 : std::atoi(a2.c_str());
        v1 = std::max(0, v1);
        int cyl = std::min(v1, n - 1);
        int bank = std::min(v1, (int)plan->L.banks.size() - 1);
        if (k == "plug") setKind(PK_SPARK_PLUG, cyl, -1, 2);
        else if (k == "coil") setKind(PK_COIL, cyl, -1, 2);
        else if (k == "injector") setKind(PK_INJECTOR, cyl, -1, 2);
        else if (k == "glow") setKind(PK_GLOW_PLUG, cyl, -1, 2);
        else if (k == "vcgasket") setKind(PK_VC_GASKET, -1, bank, 2);
        else if (k == "pangasket") setKind(PK_PAN_GASKET, -1, -1, 2);
        else if (k == "exhgasket") setKind(PK_EXH_GASKET, -1, bank, 2);
        else if (k == "waterpump") { setKind(PK_WATER_PUMP, -1, -1, 2); setKind(PK_WATER_PUMP_GASKET, -1, -1, 2); }
        else if (k == "chain") { setKind(PK_TIMING_CHAIN, -1, plan->spec.vt == Valvetrain::OHV ? -1 : bank, 2); setKind(PK_TENSIONER, -1, -1, 1); }
        else if (k == "headgasket") {
            setKind(PK_HEAD_GASKET, -1, bank, 2);
            for (PartInst& p : P) if (p.kind == PK_HEAD_GASKET && p.bank == bank) p.seqIndex = std::min(v2, n - 1);
        } else if (k == "valves") {
            setKind(PK_VALVE_IN, cyl, -1, 2);
            setKind(PK_VALVE_EX, cyl, -1, 2);
        } else if (k == "rings") {
            setKind(PK_RING_TOP, cyl, -1, 2);
            setKind(PK_RING_2ND, cyl, -1, 2);
            setKind(PK_RING_OIL, cyl, -1, 1);
            setKind(PK_PISTON, cyl, -1, 1);
        } else if (k == "rodbearing") {
            setKind(PK_ROD_SHELL_UP, cyl, -1, 2);
            setKind(PK_ROD_SHELL_LO, cyl, -1, 2);
        } else if (k == "mainbearings") {
            setKind(PK_MAIN_SHELL_UP, -1, -1, 2);
            setKind(PK_MAIN_SHELL_LO, -1, -1, 2);
        } else if (k == "oilpump") setKind(PK_OIL_PUMP, -1, -1, 2);
        else if (k == "piston") setKind(PK_PISTON, cyl, -1, 2);
    }
}

bool Game::engineComplete() const {
    for (const PartInst& p : plan->parts) {
        if (!p.installed) return false;
        if (!p.fastened) return false;
        if (p.animDir != 0) return false;
    }
    return true;
}

void Game::computeHealth() {
    SimHealth h;
    const auto& P = plan->parts;
    int n = plan->spec.cylinders;
    bool hasLubeTool = tools & TOOL_LUBE;
    std::vector<float> headQ(plan->L.banks.size(), 1.f);
    std::vector<int> headSeq(plan->L.banks.size(), 0);
    for (const PartInst& p : P) {
        if (p.kind == PK_HEAD_BOLT && p.bank >= 0) {
            headQ[p.bank] = std::min(headQ[p.bank], p.quality);
            if (p.outOfSeq) headSeq[p.bank]++;
        }
    }
    float rodQ[16];
    for (int i = 0; i < 16; ++i) rodQ[i] = 1;
    for (const PartInst& p : P) {
        int c = p.cyl;
        if (p.parent == P_PISTON || p.parent == P_ROD) c = p.pid;
        if (p.parent == P_VALVE || p.parent == P_SPRING) c = plan->valves[p.pid].cyl;
        float bad = p.cond == 2 ? 1.f : p.cond == 1 ? 0.4f : 0.f;
        switch (p.kind) {
            case PK_RING_TOP: case PK_RING_2ND: case PK_RING_OIL: {
                if (c < 0 || c >= n) break;
                float err = std::fabs(wrapPi(p.align - p.alignTarget)) / PI;
                h.seal[c] *= (1.f - 0.55f * bad) * (1.f - 0.22f * err) * (p.used ? 0.88f : 1.f);
                h.oilBurn += bad * (p.kind == PK_RING_OIL ? 0.35f : 0.18f) + (p.used ? 0.05f : 0.f);
                break;
            }
            case PK_PISTON: if (c >= 0 && c < n) { h.seal[c] *= 1.f - 0.6f * bad; h.knock += bad * 0.2f; } break;
            case PK_VALVE_IN: case PK_VALVE_EX: if (c >= 0 && c < n) h.seal[c] *= 1.f - 0.75f * bad; break;
            case PK_HEAD_GASKET: {
                int b = std::max(0, (int)p.bank);
                float q = headQ[b];
                for (int ci : plan->L.banks[b].cyls) {
                    float leak = 0;
                    if (p.cond == 2 && (ci == p.seqIndex || ci == p.seqIndex + 1)) leak = 0.5f;
                    if (p.used) leak = std::max(leak, 0.12f);
                    if (q < 0.85f) leak = std::max(leak, (0.85f - q) * 0.9f);
                    if (headSeq[b] > 2) leak = std::max(leak, 0.06f);
                    h.seal[ci] *= 1.f - leak;
                    h.coolantLeak += leak * 0.6f;
                }
                break;
            }
            case PK_SPARK_PLUG: if (c >= 0 && c < n) h.ignite[c] *= 1.f - 0.8f * bad; break;
            case PK_COIL: if (c >= 0 && c < n) h.ignite[c] *= 1.f - 0.95f * bad; break;
            case PK_INJECTOR: if (c >= 0 && c < n) { h.ignite[c] *= 1.f - 0.55f * bad; h.rich += bad * 0.35f; } break;
            case PK_GLOW_PLUG: if (c >= 0 && c < n) h.ignite[c] *= 1.f - 0.15f * bad; break;
            case PK_ROD_SHELL_UP: case PK_ROD_SHELL_LO:
                h.knock += bad * 0.45f;
                h.oilPressMul *= 1.f - 0.25f * bad;
                h.frictionMul += 0.06f * bad + (hasLubeTool && !p.lubed ? 0.008f : 0.f);
                if (bad > 0.5f && c >= 0) { h.rodWeakness = std::max(h.rodWeakness, 0.4f); h.weakRodCyl = c; }
                break;
            case PK_MAIN_SHELL_UP: case PK_MAIN_SHELL_LO:
                h.knock += bad * 0.12f;
                h.oilPressMul *= 1.f - 0.12f * bad;
                h.frictionMul += 0.04f * bad + (hasLubeTool && !p.lubed ? 0.006f : 0.f);
                break;
            case PK_ROD_BOLT:
                if (c >= 0 && c < 16) rodQ[c] = std::min(rodQ[c], p.quality);
                break;
            case PK_MAIN_BOLT: h.frictionMul += (1.f - p.quality) * 0.05f; break;
            case PK_TIMING_CHAIN: {
                h.rattle += bad * 0.7f;
                h.veMul *= 1.f - 0.07f * bad;
                float teeth = std::fabs(p.align);
                h.veMul *= 1.f - 0.07f * std::min(4.f, teeth);
                if (teeth >= 3.f) h.interference = true;
                break;
            }
            case PK_TENSIONER: h.rattle += bad * 0.4f; break;
            case PK_WATER_PUMP: case PK_WATER_PUMP_GASKET: h.waterPump = std::min(h.waterPump, 1.f - 0.7f * bad); break;
            case PK_EXH_GASKET: case PK_EXH_MANIFOLD: h.exhLeak += bad * 0.6f; break;
            case PK_VC_GASKET: h.oilBurn += bad * 0.15f; break;
            case PK_OIL_PUMP: h.oilPressMul *= 1.f - 0.6f * bad; break;
            case PK_CAM_IN: case PK_CAM_EX: case PK_CAM_BLOCK: h.veMul *= 1.f - 0.1f * bad; break;
            default: break;
        }
    }
    for (int c = 0; c < n; ++c)
        if (rodQ[c] < 0.72f) { h.rodWeakness = std::max(h.rodWeakness, (0.72f - rodQ[c]) * 2.f + 0.25f); h.weakRodCyl = c; }
    h.knock = std::min(1.f, h.knock);
    h.canStart = engineComplete();
    sim.setHealth(h);
}

// ------------------------------------------------------------------ camera
void Game::computeEngineBounds() { computeBounds(false); }

void Game::computeBounds(bool installedOnly) {
    if (!plan) return;
    float savedRoll = standRoll;
    float savedCrank = assemblyCrank;
    standRoll = 0;
    assemblyCrank = 0;
    Mode savedMode = mode;
    if (mode == Mode::Run || mode == Mode::Showcase) mode = Mode::Build;
    computeFrames();
    vec3 mn(1e9f, 1e9f, 1e9f), mx(-1e9f, -1e9f, -1e9f);
    for (size_t i = 0; i < plan->parts.size(); ++i) {
        const PartInst& p = plan->parts[i];
        if (p.mesh < 0) continue;
        if (installedOnly && !p.installed) continue;
        if (installedOnly && p.group >= 0 && groupAtBench(p.group)) continue;
        const MeshData& md = plan->meshes[p.mesh];
        mat4 w = parentFrame((int)i, false) * p.pose.matrix();
        for (int k = 0; k < 8; ++k) {
            vec3 c((k & 1) ? md.bmax.x : md.bmin.x, (k & 2) ? md.bmax.y : md.bmin.y, (k & 4) ? md.bmax.z : md.bmin.z);
            vec3 wc = w.point(c);
            mn = vmin(mn, wc);
            mx = vmax(mx, wc);
        }
    }
    mode = savedMode;
    standRoll = savedRoll;
    assemblyCrank = savedCrank;
    vec3 ctr = (mn + mx) * 0.5f;
    vec3 ext = (mx - mn) * 0.5f;
    // weighted radius: long axis counts less (we frame mostly from 3/4 angles)
    float rad = std::max(0.1f, std::sqrt(ext.x * ext.x * 0.8f + ext.y * ext.y + ext.z * ext.z * 0.8f));
    if (installedOnly) {
        // frame what is on the stand, but never zoom in so far that the engine jumps around
        focusRadius = std::max(rad, engRadius * 0.62f);
        focusCenter = lerp(engCenter, ctr, clampf(1.f - rad / engRadius, 0.f, 1.f) * 0.8f + 0.2f);
        return;
    }
    engCenter = ctr;
    engRadius = rad;
    focusCenter = ctr;
    focusRadius = rad;
    if (std::getenv("EW_DEBUG")) EW_LOGI("bounds %s mn(%.2f %.2f %.2f) mx(%.2f %.2f %.2f) r=%.2f", engineId.c_str(), mn.x, mn.y, mn.z, mx.x, mx.y, mx.z, engRadius);
}

float Game::frameDist(float radius) const {
    float th = std::min(tanHalfV * (1.f - safeT - safeB), tanHalfH * (1.f - safeL - safeR));
    th = std::max(0.08f, th);
    float s = std::sin(std::atan(th));
    return radius / s;
}

void Game::aimFrom(const vec3& d, float maxPitch) {
    vec3 n = normalize(d);
    yawGoal = std::atan2(n.x, n.z);
    pitchGoal = clampf(std::asin(clampf(n.y, -1.f, 1.f)), -0.05f, maxPitch);
}

void Game::resetCamera(bool instant) {
    if (!plan) return;
    camFollow = true;
    vYaw = vPitch = 0;
    computeBounds(true);
    camTargetGoal = root.point(focusCenter);
    distGoal = frameDist(focusRadius) * kWorkFrame;
    yawGoal = 0.72f;
    pitchGoal = 0.22f;
    if (instant) { camTarget = camTargetGoal; dist = distGoal; yaw = yawGoal; pitch = pitchGoal; }
}

void Game::heroCamera(bool instant) {
    if (!plan) return;
    camFollow = true;
    camTargetGoal = root.point(engCenter);
    distGoal = frameDist(engRadius) * kHeroFrame;
    yawGoal = 0.95f;
    pitchGoal = 0.14f;
    if (instant) { camTarget = camTargetGoal; dist = distGoal; yaw = yawGoal; pitch = pitchGoal; }
}

void Game::updateCamera(float dt) {
    // inertia after a fling
    if (userTouchT > 0.06f && (std::fabs(vYaw) > 0.001f || std::fabs(vPitch) > 0.001f)) {
        yawGoal += vYaw * dt;
        pitchGoal = clampf(pitchGoal + vPitch * dt, -0.12f, 1.3f);
        float k = std::exp(-dt * 3.5f);
        vYaw *= k;
        vPitch *= k;
    }
    lastDragAge += dt;
    bool runLike = mode == Mode::Run || mode == Mode::Showcase;
    // x-ray: frame the focused cylinder from the side
    if (runLike && xray && focusCyl >= 0 && focusCyl < (int)plan->L.cyl.size() && xrayFramedCyl != focusCyl) {
        xrayFramedCyl = focusCyl;
        const EngineLayout& L = plan->L;
        const CylLayout& cy = L.cyl[focusCyl];
        const BankLayout& bk = L.banks[cy.bank];
        mat4 bf = root * bk.frame;
        float s = plan->L.banks.size() > 1 ? (bk.betaDeg > 0 ? 1.f : -1.f) : 1.f;
        camTargetGoal = bf.point({cy.x, L.deck - L.S * 0.4f, 0});
        vec3 side = normalize(bf.dir({0, 0, s}));
        vec3 dir = side * 1.f + vec3(0.35f, 0.42f, 0.f);
        aimFrom(dir, 0.9f);
        distGoal = std::max(0.28f, L.B * 5.2f + 0.12f);
        camFollow = false;
    }
    if (!xray) xrayFramedCyl = -2;
    if (camFollow) camTargetGoal = root.point(runLike ? engCenter : focusCenter);
    if (mode == Mode::Showcase && userTouchT > 4.f) yawGoal += dt * 0.1f;
    userTouchT += dt;
    float k = 1.f - std::exp(-dt * 4.5f);
    camTarget = lerp(camTarget, camTargetGoal, k);
    dist = lerpf(dist, distGoal, 1.f - std::exp(-dt * 5.f));
    float dy = wrapPi(yawGoal - yaw);
    yaw += dy * (1.f - std::exp(-dt * 10.f));
    pitch = lerpf(pitch, pitchGoal, 1.f - std::exp(-dt * 10.f));
    vec3 dir(std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch));
    vec3 eye = camTarget + dir * dist;
    const float floorY = -0.86f;
    if (eye.y < floorY + 0.06f) eye.y = floorY + 0.06f;
    camState.pos = eye;
    camState.view = lookAt(eye, camTarget, {0, 1, 0});
    float aspect = (float)width / std::max(1, height);
    float fovV = aspect < 1.3f ? 52.f * DEG : 40.f * DEG;
    tanHalfV = std::tan(fovV * 0.5f);
    tanHalfH = tanHalfV * aspect;
    mat4 P = perspective(fovV, aspect, 0.02f, 30.f);
    // lens shift: centre the subject inside the area not covered by the HUD
    float cx = safeL - safeR, cy = safeB - safeT;
    for (int c = 0; c < 4; ++c) {
        P.at(0, c) += cx * P.at(3, c);
        P.at(1, c) += cy * P.at(3, c);
    }
    camState.proj = P;
    viewProj = camState.proj * camState.view;
}

void Game::focusOn(const std::vector<int>& ids, bool zoom) {
    if (ids.empty() || !plan) return;
    vec3 mn(1e9f, 1e9f, 1e9f), mx(-1e9f, -1e9f, -1e9f);
    vec3 dirSum(0, 0, 0);
    int cnt = 0;
    bool bench = false;
    for (int i : ids) {
        const PartInst& p = plan->parts[i];
        vec3 c;
        float r = 0.03f;
        if (p.mesh >= 0) {
            const MeshData& md = plan->meshes[p.mesh];
            PartInst& pm = plan->parts[i];
            int8_t ad = pm.animDir;
            float ex = explode;
            pm.animDir = 0;
            explode = 0;
            mat4 w = partWorld(i);
            pm.animDir = ad;
            explode = ex;
            c = w.point((md.bmin + md.bmax) * 0.5f);
            r = length(md.bmax - md.bmin) * 0.5f;
            bool atBench = p.group >= 0 && groupAtBench(p.group);
            bench |= atBench;
            mat4 pf = parentFrame(i, atBench);
            dirSum += normalize(pf.dir(p.installDir));
        } else {
            int g = -1;
            for (size_t k = 0; k < plan->groups.size(); ++k) if (plan->groups[k].transfer == i) g = (int)k;
            c = root.point(engCenter);
            r = engRadius * 0.7f;
            (void)g;
        }
        mn = vmin(mn, c - vec3(r, r, r));
        mx = vmax(mx, c + vec3(r, r, r));
        cnt++;
    }
    if (!cnt) return;
    camFollow = false;
    camTargetGoal = (mn + mx) * 0.5f;
    float rad = length(mx - mn) * 0.5f;
    if (zoom) {
        float minR = bench ? 0.16f : engRadius * 0.42f;
        distGoal = clampf(frameDist(std::max(rad, minR)), 0.3f, 4.f);
    }
    // swing round to the side the parts go in from, if we're looking from a poor angle
    if (length(dirSum) > 0.3f) {
        vec3 want = normalize(normalize(dirSum) + vec3(0, 0.55f, 0));
        vec3 cur(std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch));
        if (dot(want, cur) < 0.35f) {
            vec3 blend = normalize(want * 0.75f + cur * 0.25f);
            if (std::fabs(blend.y) > 0.92f) blend = normalize(vec3(cur.x, blend.y > 0 ? 0.9f : -0.2f, cur.z));
            aimFrom(blend, 1.15f);
        }
    }
}

void Game::setStandRoll(float target) {
    if (!autoFlip) return;
    if (std::fabs(target - standRollGoal) > 0.1f) {
        standRollGoal = target;
        audio.trigger(SFX_STAND, 0.6f);
    }
}

// ------------------------------------------------------------------ kinematics
float Game::camErrDeg(int bank) const {
    if (bank < 0 || bank >= (int)camErr.size()) return 0;
    return camErr[bank];
}

void Game::computeFrames() {
    const EngineLayout& L = plan->L;
    float th = (mode == Mode::Run || mode == Mode::Showcase) ? thetaVis : assemblyCrank;
    float shake = 0;
    if ((mode == Mode::Run || mode == Mode::Showcase) && sim.running) {
        float fireHz = sim.rpm / 120.f * plan->spec.cylinders;
        shake = std::sin(shakeT * TAU * std::min(fireHz, 40.f)) * (0.0012f + sim.roughness * 0.006f) + sim.torque * 0.000012f;
    }
    root = rotX(standRoll + shake);
    for (size_t c = 0; c < L.cyl.size(); ++c) {
        const CylLayout& cy = L.cyl[c];
        const BankLayout& bk = L.banks[cy.bank];
        float g = (th + cy.alphaDeg - bk.betaDeg) * DEG;
        vec3 pin(cy.x, L.r * std::cos(g), L.r * std::sin(g));
        float s2 = L.r * std::sin(g);
        vec3 pp(cy.x, L.r * std::cos(g) + std::sqrt(std::max(0.f, L.Lr * L.Lr - s2 * s2)), 0);
        pistonM[c] = bk.frame * translate(pp);
        vec3 ey = normalize(pp - pin), ex(1, 0, 0), ez = cross(ex, ey);
        rodM[c] = bk.frame * basis(ex, ey, ez, pin);
    }
    for (size_t k = 0; k < plan->cams.size(); ++k) {
        const CamInfo& ci = plan->cams[k];
        float ce = ci.inBlock ? camErrDeg(0) : camErrDeg(ci.bank);
        mat4 base = ci.inBlock ? mat4() : L.banks[ci.bank].frame;
        camM[k] = base * translate(ci.pos) * rotX((th * 0.5f + ce) * DEG);
    }
    // valve lift only if the cam drives it
    bool dohc = plan->spec.vt == Valvetrain::DOHC;
    for (size_t v = 0; v < plan->valves.size(); ++v) valveLift[v] = 0;
    for (size_t i = 0; i < plan->parts.size(); ++i) {
        const PartInst& p = plan->parts[i];
        if (!p.installed) continue;
        if (dohc && (p.kind == PK_CAM_IN || p.kind == PK_CAM_EX)) {
            const CamInfo& ci = plan->cams[p.pid];
            for (size_t v = 0; v < plan->valves.size(); ++v) {
                const ValveInfo& vi = plan->valves[v];
                if (vi.bank == ci.bank && vi.intake == ci.intake)
                    valveLift[v] = valveLiftAt(*plan, (int)v, th, camErrDeg(ci.bank)) * L.valveLift;
            }
        }
        if (!dohc && p.kind == PK_ROCKER) valveLift[p.pid] = valveLiftAt(*plan, p.pid, th, camErrDeg(0)) * L.valveLift;
    }
}

mat4 Game::groupEngineFrame(const Group& g) const {
    if (g.type == 0) return root * pistonM[g.cyl];
    return root * plan->L.banks[g.bank].frame;
}
mat4 Game::groupBenchFrame(const Group& g) const { return g.bench.matrix(); }

bool Game::groupAtBench(int g) const {
    const PartInst& tp = plan->parts[plan->groups[g].transfer];
    return !tp.installed && tp.animDir == 0;
}

mat4 Game::parentFrame(int i, bool atBench) const {
    const PartInst& p = plan->parts[i];
    const EngineLayout& L = plan->L;
    float th = (mode == Mode::Run || mode == Mode::Showcase) ? thetaVis : assemblyCrank;
    const Group* g = p.group >= 0 ? &plan->groups[p.group] : nullptr;
    switch (p.parent) {
        case P_ENGINE: return root;
        case P_CRANK: return root * rotX(th * DEG);
        case P_PISTON:
            if (atBench && g) return groupBenchFrame(*g);
            return root * pistonM[p.pid];
        case P_ROD:
            if (atBench && g) return groupBenchFrame(*g) * translate({0, -L.Lr, 0});
            return root * rodM[p.pid];
        case P_CAM: return root * camM[p.pid];
        case P_BANK: {
            int b = std::max(0, (int)p.bank);
            if (atBench && g) return groupBenchFrame(*g);
            return root * L.banks[b].frame;
        }
        case P_VALVE: case P_SPRING: {
            const ValveInfo& vi = plan->valves[p.pid];
            mat4 hf = (atBench && g) ? groupBenchFrame(*g) : root * L.banks[vi.bank].frame;
            if (p.parent == P_VALVE && !(atBench && g)) hf = hf * translate(vi.axis * -valveLift[p.pid]);
            return hf;
        }
        case P_LIFTER: case P_PUSHROD: {
            const ValveInfo& vi = plan->valves[p.pid];
            float lift = valveLiftAt(*plan, p.pid, th, camErrDeg(0)) * L.valveLift;
            bool camIn = false;
            for (const PartInst& q : plan->parts) if (q.kind == PK_CAM_BLOCK && q.installed) camIn = true;
            if (!camIn) lift = 0;
            vec3 d = L.banks[vi.bank].u;
            if (p.parent == P_PUSHROD) d = p.pose.matrix().col(1);
            return root * translate(d * lift);
        }
        case P_ROCKER: return root;
        case P_PULLEY: {
            const PulleyInfo& pi = plan->pulleys[std::max(0, (int)p.pid)];
            return root * translate(p.pose.p) * rotX(th * DEG * pi.ratio) * translate(-p.pose.p);
        }
        default: return root;
    }
}

mat4 Game::partWorld(int i) {
    PartInst& p = plan->parts[i];
    mat4 poseM = p.pose.matrix();
    mat4 local;
    if (p.kind == PK_RING_TOP || p.kind == PK_RING_2ND || p.kind == PK_RING_OIL) local = rotY(p.align);
    if (p.parent == P_SPRING) {
        float len = plan->valves[p.pid].springLen;
        local = scale({1, std::max(0.4f, (len - valveLift[p.pid]) / len), 1});
    }
    if (p.parent == P_ROCKER) {
        float arm = std::max(0.005f, plan->valves[p.pid].rockerArm);
        local = rotX(-valveLift[p.pid] / arm);
    }
    mat4 world;
    float blend = 1.f;
    bool inG = p.group >= 0;
    if (inG) {
        const PartInst& tp = plan->parts[plan->groups[p.group].transfer];
        blend = tp.animDir != 0 ? easeInOutCubic(tp.animT) : (tp.installed ? 1.f : 0.f);
    }
    mat4 pf;
    if (inG && blend > 0.f && blend < 1.f) {
        // move piston assemblies: travel up over the deck before dropping into the bore
        mat4 a = parentFrame(i, true) * poseM, b = parentFrame(i, false) * poseM;
        Pose pa = Pose::fromMatrix(a), pb = Pose::fromMatrix(b);
        Pose m = lerpPose(pa, pb, blend);
        float lift = std::sin(blend * PI) * 0.12f;
        if (blend > 0.6f) {
            float k = (blend - 0.6f) / 0.4f;
            vec3 up = normalize(b.col(1));
            Pose over = pb;
            over.p = pb.p + up * (0.09f * (1.f - k));
            m.p = lerp(m.p, over.p, k);
            lift *= (1.f - k);
        }
        m.p.y += lift;
        world = m.matrix() * local;
        pf = parentFrame(i, false);
    } else {
        pf = parentFrame(i, inG && blend <= 0.f);
        world = pf * poseM * local;
    }
    if (p.animDir != 0 && p.animDelay <= 0.f) {
        float e = easeOutCubic(p.animT);
        vec3 dW = normalize(pf.dir(p.installDir));
        float off = (1.f - e) * p.installDist;
        world = translate(dW * off) * world;
        if (p.spin > 0) world = world * rotY((1.f - e) * p.spin * TAU);
    } else if (p.animDir != 0) {
        vec3 dW = normalize(pf.dir(p.installDir));
        world = translate(dW * (p.animDir > 0 ? p.installDist : 0.f)) * world;
    }
    if (explode > 0.001f && p.installed && !(inG && blend <= 0.f)) {
        vec3 dW = normalize(pf.dir(p.installDir));
        float off = explode * (0.3f * std::min(p.installDist, 0.25f) + 0.006f * std::min(p.depth, 30));
        world = translate(dW * off) * world;
    }
    return world;
}

// ------------------------------------------------------------------ rules
bool Game::isFastenKind(int i) const { return kindInfo(plan->parts[i].kind).fasten != Fasten::None; }

bool Game::satisfied(int i) const {
    const PartInst& p = plan->parts[i];
    if (!p.installed || !p.fastened) return false;
    if (isVirtual(p.kind) && p.animDir != 0) return false;
    return true;
}

bool Game::canInstall(int i) const {
    const PartInst& p = plan->parts[i];
    if (p.installed || p.animDir != 0) return false;
    for (int r : p.req) if (!satisfied(r)) return false;
    if (p.group >= 0 && !groupAtBench(p.group)) return false;
    return true;
}

bool Game::canRemove(int i) const {
    const PartInst& p = plan->parts[i];
    if (!p.installed || i == plan->block || p.animDir != 0) return false;
    for (int d : plan->dependents[i]) {
        const PartInst& q = plan->parts[d];
        if (q.installed || q.animDir != 0) return false;
    }
    if (p.group >= 0 && !groupAtBench(p.group)) return false;
    return true;
}

// ------------------------------------------------------------------ sounds
void Game::soundForPart(int i, bool start) {
    const PartInst& p = plan->parts[i];
    const KindInfo& ki = kindInfo(p.kind);
    float size = 0.05f;
    if (p.mesh >= 0) size = length(plan->meshes[p.mesh].bmax - plan->meshes[p.mesh].bmin);
    float pitch = clampf(0.12f / std::max(0.02f, size), 0.6f, 1.6f);
    if (start) {
        if (ki.fasten == Fasten::Snug || ki.fasten == Fasten::Torque) audio.trigger(SFX_THREAD, 0.5f, 1.f + rng.bip() * 0.1f);
        else if (ki.snd == PS_SLIDE) audio.trigger(SFX_SLIDE, 0.6f, pitch);
        return;
    }
    switch (ki.snd) {
        case PS_HEAVY: audio.trigger(size > 0.25f ? SFX_HEAVY : SFX_CLUNK, 0.9f, size > 0.25f ? 1.f : pitch * 0.9f); break;
        case PS_GASKET: audio.trigger(SFX_GASKET, 0.7f); break;
        case PS_BEARING: audio.trigger(SFX_BEARING, 0.7f, pitch); break;
        case PS_BOLT: audio.trigger(SFX_CLINK, 0.35f, 1.3f); break;
        case PS_RING: audio.trigger(SFX_RING, 0.6f, 1.f + rng.bip() * 0.05f); break;
        case PS_SLIDE: audio.trigger(SFX_CLINK, 0.5f, pitch); break;
        case PS_SPRING: audio.trigger(SFX_SPRING, 0.6f); break;
        case PS_RUBBER: audio.trigger(SFX_RUBBER, 0.6f); break;
        case PS_PLASTIC: audio.trigger(SFX_PLASTIC, 0.6f); break;
        default: audio.trigger(size > 0.12f ? SFX_CLUNK : SFX_CLINK, 0.7f, pitch); break;
    }
}

// ------------------------------------------------------------------ actions
void Game::install(int i, float delay, bool batch) {
    PartInst& p = plan->parts[i];
    const KindInfo& ki = kindInfo(p.kind);
    bool rep = buildMode == Mode::Repair;
    if ((rep && newParts && (p.cond > 0 || p.used)) || (!rep && (p.used || p.cond > 0))) {
        if (ki.price > 0) partsCost += ki.price;
        p.cond = 0; p.used = false; p.bought = true;
    }
    p.installed = true;
    p.fastened = ki.fasten == Fasten::None;
    p.torque = 0; p.stage = 0; p.quality = 1; p.outOfSeq = false;
    p.lubed = lube && (tools & TOOL_LUBE) && isBearing(p.kind);
    if (ki.fasten == Fasten::AlignRing) p.align = p.alignTarget + (rng.uni() < 0.5f ? 1.f : -1.f) * rng.range(55.f, 170.f) * DEG;
    if (ki.fasten == Fasten::AlignTiming) {
        float r = rng.uni();
        p.align = r < 0.25f ? 0.f : (float)rng.irange(-2, 2);
        if (p.align == 0 && r >= 0.25f) p.align = 1;
        int b = plan->spec.vt == Valvetrain::OHV ? 0 : std::max(0, (int)p.bank);
        camErr[b] = p.align * (360.f / plan->chainTeeth);
        assemblyCrankGoal = 0;
    }
    p.animDir = 1;
    p.animT = 0;
    p.animDelay = delay;
    if (isVirtual(p.kind)) {
        setStandRoll(0);
        if (std::fabs(standRoll) > 0.2f) p.animDelay += 1.0f;
        if (p.kind == PK_PISTON_INSERT) {
            int g = -1;
            for (size_t k = 0; k < plan->groups.size(); ++k) if (plan->groups[k].transfer == i) g = (int)k;
            if (g >= 0) {
                const CylLayout& cy = plan->L.cyl[plan->groups[g].cyl];
                float want = 180.f + plan->L.banks[cy.bank].betaDeg - cy.alphaDeg;
                float d = wrapDeg360(want - assemblyCrank + 180.f) - 180.f;
                assemblyCrankGoal = assemblyCrank + d;
                p.animDelay += 0.6f;
            }
            audio.trigger(SFX_SLIDE, 0.5f, 0.8f);
        } else {
            audio.trigger(SFX_WHOOSH, 0.5f);
        }
    } else {
        setStandRoll(p.bottom ? PI : 0.f);
        if (p.animDelay <= 0) soundForPart(i, true);
    }
    (void)batch;
    trayDirty = true;
}

void Game::remove(int i, float delay, bool batch) {
    PartInst& p = plan->parts[i];
    const KindInfo& ki = kindInfo(p.kind);
    if (ki.singleUse && p.installed) p.used = true;
    bool wasTight = p.fastened && (ki.fasten == Fasten::Snug || ki.fasten == Fasten::Torque);
    p.installed = false;
    p.fastened = false;
    p.torque = 0;
    p.stage = 0;
    p.animDir = -1;
    p.animT = 1;
    p.animDelay = delay;
    if (activeTorque == i) { activeTorque = -1; emit("{\"t\":\"torque\",\"on\":false}"); }
    if (activeAlign == i) { activeAlign = -1; emit("{\"t\":\"align\",\"on\":false}"); }
    if (isVirtual(p.kind)) {
        setStandRoll(0);
        audio.trigger(SFX_SLIDE, 0.5f, 0.7f);
    } else {
        setStandRoll(p.bottom ? PI : 0.f);
        if (wasTight) {
            if ((tools & TOOL_IMPACT) && batch) audio.trigger(SFX_IMPACT, 0.5f, 1.1f);
            else { audio.trigger(SFX_TORQUE_CLICK, 0.35f, 0.7f); audio.trigger(SFX_RATCHET, 0.6f); }
        } else soundForPart(i, false);
    }
    if (buildMode == Mode::Repair && !isVirtual(p.kind)) {
        p.inspected = true;
        if (p.cond == 2) toast(p.label + ": DAMAGED - replace it", "bad");
        else if (p.cond == 1) toast(p.label + ": worn", "warn");
    }
    trayDirty = true;
}

void Game::installKind(int kind, bool all) {
    std::vector<int> cands;
    for (size_t i = 0; i < plan->parts.size(); ++i)
        if (plan->parts[i].kind == kind && canInstall((int)i)) cands.push_back((int)i);
    if (cands.empty()) { audio.trigger(SFX_ERROR, 0.5f); toast("Nothing of that kind can go on yet", "warn"); return; }
    // torque bolts: order by sequence
    std::sort(cands.begin(), cands.end(), [&](int a, int b) {
        const PartInst& A = plan->parts[a];
        const PartInst& Bp = plan->parts[b];
        if (A.seqGroup != Bp.seqGroup) return A.seqGroup < Bp.seqGroup;
        if (A.seqIndex != Bp.seqIndex) return A.seqIndex < Bp.seqIndex;
        return a < b;
    });
    if (!all) cands.resize(1);
    float d = 0;
    bool fast = (tools & TOOL_IMPACT) != 0;
    for (int c : cands) {
        install(c, d, all);
        d += all ? (fast ? 0.08f : 0.16f) : 0.f;
    }
    focusOn(cands, true);
}

void Game::removeKind(int kind, bool all) {
    std::vector<int> cands;
    for (size_t i = 0; i < plan->parts.size(); ++i)
        if (plan->parts[i].kind == kind && canRemove((int)i)) cands.push_back((int)i);
    if (cands.empty()) { audio.trigger(SFX_ERROR, 0.5f); return; }
    if (!all) cands.resize(1);
    float d = 0;
    bool fast = (tools & TOOL_IMPACT) != 0;
    for (int c : cands) {
        remove(c, d, all);
        d += all ? (fast ? 0.07f : 0.15f) : 0.f;
    }
    focusOn(cands, true);
}

void Game::selectKind(int kind) {
    selKind = kind;
    std::vector<int> c;
    bool bottom = false;
    for (size_t i = 0; i < plan->parts.size(); ++i) {
        const PartInst& p = plan->parts[i];
        if ((int)p.kind != kind) continue;
        if (removeMode ? canRemove((int)i) : canInstall((int)i)) { c.push_back((int)i); bottom |= p.bottom; }
    }
    if (!c.empty()) {
        if (!isVirtual(kind)) setStandRoll(bottom ? PI : 0.f);
        focusOn(c, true);
    }
    emitHint();
}

void Game::onInstallAnimDone(int i) {
    PartInst& p = plan->parts[i];
    const KindInfo& ki = kindInfo(p.kind);
    if (isVirtual(p.kind)) {
        if (p.kind == PK_PISTON_INSERT) { audio.trigger(SFX_HAMMER, 0.8f); audio.trigger(SFX_HAMMER, 0.6f, 1.1f); }
        else audio.trigger(SFX_HEAVY, 1.f);
        trayDirty = true;
        return;
    }
    soundForPart(i, false);
    if (ki.fasten == Fasten::Snug) {
        if (tools & TOOL_IMPACT) audio.trigger(SFX_IMPACT, 0.45f, 1.f + rng.bip() * 0.05f);
        else audio.trigger(SFX_RATCHET, 0.55f, 1.f + rng.bip() * 0.08f);
        p.fastened = true;
        p.torque = 1;
    } else if (ki.fasten == Fasten::Torque) {
        if (activeTorque < 0) pickNextTorque(p.seqGroup);
    } else if (ki.fasten == Fasten::AlignRing || ki.fasten == Fasten::AlignTiming) {
        if (activeAlign < 0) activateAlign(i);
    }
    trayDirty = true;
}

void Game::updateParts(float dt) {
    auto& P = plan->parts;
    for (size_t i = 0; i < P.size(); ++i) {
        PartInst& p = P[i];
        if (p.animDir == 0) continue;
        if (p.animDelay > 0) {
            p.animDelay -= dt;
            if (p.animDelay <= 0 && p.animDir > 0 && !isVirtual(p.kind)) soundForPart((int)i, true);
            continue;
        }
        float dur = p.animDur;
        if (p.animDir < 0) dur *= 0.7f;
        p.animT += p.animDir * dt / dur;
        if (p.animDir > 0 && p.animT >= 1.f) { p.animT = 1.f; p.animDir = 0; onInstallAnimDone((int)i); }
        else if (p.animDir < 0 && p.animT <= 0.f) {
            p.animT = isVirtual(p.kind) ? 0.f : 1.f;
            p.animDir = 0;
            if (isVirtual(p.kind)) audio.trigger(SFX_CLUNK, 0.6f, 0.8f);
            trayDirty = true;
        }
    }
    standRoll = damp(standRoll, standRollGoal, 3.f, dt);
    float dc = assemblyCrankGoal - assemblyCrank;
    float step = 260.f * dt;
    assemblyCrank += clampf(dc, -step, step);
    explode = damp(explode, explodeGoal, 4.f, dt);
}

// ------------------------------------------------------------------ torque game
void Game::activateTorque(int i) {
    activeTorque = i;
    holdLock = false;
    wasHolding = false;
    if (i < 0) { emit("{\"t\":\"torque\",\"on\":false}"); return; }
    PartInst& p = plan->parts[i];
    int seqN = 0;
    for (const PartInst& q : plan->parts) if (q.seqGroup == p.seqGroup && p.seqGroup >= 0) seqN++;
    float target = p.torqueStages[std::min(p.stage, std::max(0, p.stages - 1))];
    emit("{\"t\":\"torque\",\"on\":true,\"name\":" + jstr(p.label) + ",\"target\":" + jnum(target) + ",\"stage\":" + std::to_string(p.stage + 1) +
         ",\"stages\":" + std::to_string(std::max(1, p.stages)) + ",\"seq\":" + std::to_string(p.seqIndex + 1) + ",\"seqN\":" + std::to_string(seqN) +
         ",\"click\":" + ((tools & TOOL_CLICK) ? "true" : "false") + ",\"now\":" + jnum(p.torque) + "}");
    std::vector<int> f = {i};
    focusOn(f, true);
    distGoal = std::max(distGoal, 0.42f);
    setStandRoll(p.bottom ? PI : 0.f);
}

void Game::pickNextTorque(int group) {
    int best = -1;
    auto better = [&](int a, int b) {
        const PartInst& A = plan->parts[a];
        const PartInst& Bp = plan->parts[b];
        if (A.stage != Bp.stage) return A.stage < Bp.stage;
        return A.seqIndex < Bp.seqIndex;
    };
    for (int pass = 0; pass < 2 && best < 0; ++pass)
        for (size_t i = 0; i < plan->parts.size(); ++i) {
            const PartInst& p = plan->parts[i];
            if (kindInfo(p.kind).fasten != Fasten::Torque || !p.installed || p.fastened || p.animDir != 0) continue;
            if (pass == 0 && p.seqGroup != group) continue;
            if (best < 0 || (pass == 0 ? better((int)i, best) : (int)i < best)) best = (int)i;
        }
    activateTorque(best);
}

void Game::finishTorqueStage(int i) {
    PartInst& p = plan->parts[i];
    float target = p.torqueStages[std::min(p.stage, p.stages - 1)];
    float ratio = p.torque / std::max(1.f, target);
    const char* grade;
    if (ratio < 0.94f) {
        grade = "under";
        audio.trigger(SFX_RATCHET, 0.3f);
        emit("{\"t\":\"torqueResult\",\"grade\":\"under\",\"value\":" + jnum(p.torque) + ",\"target\":" + jnum(target) + "}");
        return;
    }
    float err = std::fabs(ratio - 1.f);
    grade = err < 0.04f ? "perfect" : err < 0.1f ? "good" : "over";
    p.quality = std::min(p.quality, 1.f - clampf((err - 0.03f) * 2.2f, 0.f, 0.85f));
    if (ratio > 1.15f && kindInfo(p.kind).singleUse) { p.cond = std::max<uint8_t>(p.cond, 1); }
    // sequence check
    for (const PartInst& q : plan->parts)
        if (&q != &p && q.seqGroup == p.seqGroup && p.seqGroup >= 0 && q.installed && q.stage < p.stage + 1 && q.seqIndex < p.seqIndex && !q.fastened) {
            if (!p.outOfSeq) { p.outOfSeq = true; outOfSeq++; toast("Out of sequence! Uneven clamping can warp parts.", "warn"); }
            break;
        }
    p.stage++;
    if (p.stage >= p.stages) p.fastened = true;
    emit("{\"t\":\"torqueResult\",\"grade\":" + jstr(grade) + ",\"value\":" + jnum(p.torque) + ",\"target\":" + jnum(target) + "}");
    if (std::strcmp(grade, "perfect") == 0) audio.trigger(SFX_SUCCESS, 0.25f);
    trayDirty = true;
    pickNextTorque(p.seqGroup);
}

void Game::updateTorque(float dt) {
    if (activeTorque < 0) { wasHolding = false; return; }
    PartInst& p = plan->parts[activeTorque];
    if (!p.installed || p.fastened) { pickNextTorque(p.seqGroup); return; }
    bool h = holding.load() && !holdLock;
    float target = p.torqueStages[std::min(p.stage, p.stages - 1)];
    if (h) {
        if (!wasHolding && p.torque > 0.25f * target) p.torque += target * rng.range(0.01f, 0.06f);
        float rate = target * (0.32f + 1.05f * (p.torque / target));
        p.torque += rate * dt;
        wrenchSwing += dt * 2.2f * swingDir;
        if (wrenchSwing > 1.f) { wrenchSwing = 1.f; swingDir = -1; audio.trigger(SFX_RATCHET, 0.45f); }
        if (wrenchSwing < 0.f) { wrenchSwing = 0.f; swingDir = 1; }
        ratchetTimer += dt;
        if ((tools & TOOL_CLICK) && p.torque >= target * 0.995f) {
            p.torque = target * rng.range(0.995f, 1.012f);
            audio.trigger(SFX_TORQUE_CLICK, 1.f);
            emit("{\"t\":\"haptic\"}");
            holdLock = true;
            finishTorqueStage(activeTorque);
            wasHolding = false;
            return;
        }
        if (p.torque > target * 1.42f) {
            audio.trigger(SFX_SNAP, 1.f);
            audio.trigger(SFX_CLINK, 0.5f, 0.7f);
            emit("{\"t\":\"haptic\"}");
            toast(p.label + " SNAPPED! Over-torqued. A new bolt is needed.", "bad");
            snapped++;
            int i = activeTorque;
            p.used = true;
            p.cond = 2;
            remove(i, 0, false);
            activeTorque = -1;
            emit("{\"t\":\"torque\",\"on\":false}");
            emit("{\"t\":\"torqueResult\",\"grade\":\"snapped\",\"value\":0,\"target\":" + jnum(target) + "}");
            holdLock = true;
            return;
        }
    } else {
        if (wasHolding) {
            if (p.torque >= target * 0.9f) audio.trigger(SFX_TORQUE_CLICK, 0.6f, 0.9f);
            finishTorqueStage(activeTorque);
        }
        wrenchSwing = damp(wrenchSwing, 0.f, 6.f, dt);
        if (!holding.load()) holdLock = false;
    }
    wasHolding = h;
}

void Game::activateAlign(int i) {
    activeAlign = i;
    if (i < 0) { emit("{\"t\":\"align\",\"on\":false}"); return; }
    PartInst& p = plan->parts[i];
    std::vector<int> f = {i};
    focusOn(f, true);
    if (kindInfo(p.kind).fasten == Fasten::AlignRing) {
        emit("{\"t\":\"align\",\"on\":true,\"kind\":\"ring\",\"name\":" + jstr(p.label) + ",\"value\":" + jnum(wrapDeg360(p.align / DEG)) +
             ",\"target\":" + jnum(wrapDeg360(p.alignTarget / DEG)) + "}");
    } else {
        setStandRoll(0);
        distGoal = std::max(distGoal, 0.6f);
        emit("{\"t\":\"align\",\"on\":true,\"kind\":\"timing\",\"name\":" + jstr(p.label) + ",\"teeth\":" + jnum(p.align) +
             ",\"light\":" + ((tools & TOOL_TIMING) ? "true" : "false") + "}");
    }
}

// ------------------------------------------------------------------ run mode
void Game::updateRun(float dt) {
    SimInputs in;
    float thr = throttle.load();
    if (mode == Mode::Showcase) {
        float ph = std::fmod(t, 7.f);
        thr = (ph > 5.2f && ph < 5.55f) ? 0.42f : 0.f;
        ignition = true;
    }
    in.throttle = thr;
    in.ignition = ignition;
    in.starter = starter;
    bool wasRunning = sim.running;
    int steps = std::max(1, std::min(10, (int)std::ceil(dt * 240.f)));
    for (int k = 0; k < steps; ++k) sim.step(dt / steps, in);
    const SimHealth& h = sim.health();
    float effThr = sim.dyno ? 1.f : thr;
    audio.setEngine(sim.rpm, effThr, sim.load, sim.running, sim.cranking, sim.boost);
    float mis = 0;
    for (int c = 0; c < plan->spec.cylinders && c < 16; ++c) {
        float s = clampf(h.ignite[c] * std::pow(h.seal[c], 1.5f), 0.f, 1.f);
        audio.setCylStrength(c, s);
    }
    audio.setFaults(h.knock, h.rattle, h.exhLeak, mis, sim.limiter);
    if (sim.running != wasRunning) emit(std::string("{\"t\":\"run\",\"running\":") + (sim.running ? "true" : "false") + "}");
    float visRpm = xray ? sim.rpm * slowmo : std::min(sim.rpm, 620.f);
    thetaVis = wrapDeg720(thetaVis + visRpm / 60.f * 360.f * dt);
    if (sim.dynoDone) {
        sim.dynoDone = false;
        emit("{\"t\":\"dyno\",\"peakKw\":" + jnum(sim.peakKw) + ",\"peakKwRpm\":" + jnum(sim.peakKwRpm) + ",\"peakNm\":" + jnum(sim.peakNm) +
             ",\"peakNmRpm\":" + jnum(sim.peakNmRpm) + "}");
        audio.trigger(SFX_SUCCESS, 0.5f);
        throttle.store(0);
    }
    if (sim.failure != lastFailure) {
        lastFailure = sim.failure;
        if (sim.failure == 1) {
            int c = std::max(0, h.weakRodCyl);
            for (PartInst& p : plan->parts) if ((p.kind == PK_ROD_SHELL_LO || p.kind == PK_ROD_SHELL_UP) && p.pid == c) p.cond = 2;
            audio.trigger(SFX_SNAP, 1.f, 0.6f);
            audio.trigger(SFX_HEAVY, 1.f, 1.3f);
            emit("{\"t\":\"failure\",\"text\":" + jstr("Rod bearing SPUN on cylinder " + std::to_string(plan->L.cyl[c].number) +
                                                        "! Loose rod bolts let the cap flex at high rpm. Tear down and replace the bearings.") + "}");
            ignition = false;
        } else if (sim.failure == 2) {
            int c = rng.irange(0, plan->spec.cylinders - 1);
            for (PartInst& p : plan->parts)
                if ((p.kind == PK_VALVE_IN || p.kind == PK_VALVE_EX) && plan->valves[p.pid].cyl == c) p.cond = 2;
            audio.trigger(SFX_SNAP, 0.8f, 0.8f);
            audio.trigger(SFX_CLUNK, 1.f, 0.7f);
            emit("{\"t\":\"failure\",\"text\":" + jstr("CLANK! Cam timing was off by 3+ teeth: valves hit the pistons on cylinder " +
                                                        std::to_string(plan->L.cyl[c].number) + ". They're bent now.") + "}");
            starter = false;
            ignition = false;
        }
        computeHealth();
        sim.failure = 0;
        lastFailure = 0;
    }
}

void Game::emitCombustion(float dt) {
    const EngineLayout& L = plan->L;
    bool diesel = plan->spec.fuel == Fuel::Diesel;
    float visSpeed = xray ? std::max(1.f, sim.rpm * slowmo) : std::min(sim.rpm, 620.f);
    for (size_t c = 0; c < L.cyl.size(); ++c) {
        bool focus = (int)c == focusCyl || L.cyl.size() <= 4;
        if (!focus) continue;
        const CylLayout& cy = L.cyl[c];
        const BankLayout& bk = L.banks[cy.bank];
        float cyc = wrapDeg720(thetaVis - cy.fireDeg);
        mat4 bf = root * bk.frame;
        float crown = pistonM[c].translation().y;  // not used directly
        (void)crown;
        float rate = visSpeed / 60.f * 2.f;
        // intake charge
        for (size_t v = 0; v < plan->valves.size(); ++v) {
            const ValveInfo& vi = plan->valves[v];
            if (vi.cyl != (int)c) continue;
            float lift = vi.intake ? valveLiftIntake(cyc) : valveLiftExhaust(cyc);
            if (lift < 0.15f || !sim.running) continue;
            int count = (int)(rate * dt * 30.f * lift + rng.uni());
            for (int k = 0; k < count && particles.size() < 2400; ++k) {
                Particle p;
                vec3 seat = vi.seat + vi.axis * (0.04f * L.B);
                vec3 side(0, 0, vi.seat.z > 0 ? 1.f : -1.f);
                vec3 lp = vi.intake ? seat + side * (0.25f * L.B) + vec3(rng.bip() * 0.15f * L.B, 0.1f * L.B, rng.bip() * 0.05f * L.B)
                                    : vec3(cy.x + rng.bip() * 0.3f * L.B, P_deckY() - 0.01f, rng.bip() * 0.3f * L.B);
                vec3 dir = vi.intake ? normalize(vec3(rng.bip() * 0.3f, -1.f, -side.z * 0.6f)) : normalize(vec3(rng.bip() * 0.3f, 0.6f, side.z * 1.f));
                p.p = bf.point(lp);
                p.v = bf.dir(dir) * (0.06f + 0.05f * rng.uni()) * (visSpeed / 300.f);
                if (vi.intake) { p.c = {0.25f, 0.6f, 1.f, 0.55f}; p.additive = 1; p.size = 0.006f; }
                else { p.c = {0.45f, 0.4f, 0.36f, 0.45f}; p.additive = 0; p.size = 0.01f; }
                p.life = 0; p.maxLife = 0.5f * std::max(0.4f, 300.f / std::max(60.f, visSpeed)); p.grow = 1.2f;
                particles.push_back(p);
            }
        }
        // spark / injection
        if (sim.running && cyc > 700.f && cyc < 712.f && c < plan->plugTip.size()) {
            vec3 tip = bf.point(plan->plugTip[c] - vec3(0, 0.006f, 0));
            int count = diesel ? 3 : 4;
            for (int k = 0; k < count && particles.size() < 2400; ++k) {
                Particle p;
                p.p = tip;
                vec3 d = diesel ? normalize(vec3(rng.bip(), -1.4f, rng.bip())) : normalize(vec3(rng.bip(), rng.bip(), rng.bip()));
                p.v = bf.dir(d) * (diesel ? 0.12f : 0.05f) * (visSpeed / 300.f + 0.3f);
                p.c = diesel ? vec4(0.9f, 0.8f, 0.4f, 0.7f) : vec4(0.7f, 0.85f, 1.f, 1.f);
                p.additive = 1; p.size = diesel ? 0.004f : 0.005f; p.life = 0; p.maxLife = 0.12f * std::max(0.4f, 300.f / std::max(60.f, visSpeed)); p.grow = 0.5f;
                particles.push_back(p);
            }
        }
    }
}

float Game::P_deckY() const { return plan->L.deck; }

void Game::updateParticles(float dt) {
    for (Particle& p : particles) {
        p.life += dt;
        p.p += p.v * dt;
        p.v.y += (p.additive ? 0.f : 0.04f) * dt;
        p.v *= std::exp(-dt * 1.2f);
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& p) { return p.life >= p.maxLife; }), particles.end());
    // exhaust smoke
    if ((mode == Mode::Run || mode == Mode::Showcase) && sim.running && !xray) {
        float rateK = (sim.rpm / 60.f) * plan->spec.cylinders * 0.5f * 0.08f * (0.3f + sim.smoke * 3.f);
        smokeAcc += rateK * dt;
        vec4 col(0.75f, 0.75f, 0.78f, 0.05f);
        if (sim.smokeType == 1) col = {0.45f, 0.55f, 0.85f, 0.18f};
        if (sim.smokeType == 2) col = {0.92f, 0.92f, 0.95f, 0.22f};
        if (sim.smokeType == 3) col = {0.06f, 0.06f, 0.06f, 0.35f};
        if (sim.coolant < 50 && sim.smokeType == 0) col = {0.9f, 0.9f, 0.92f, 0.1f};
        while (smokeAcc > 1.f && particles.size() < 2400) {
            smokeAcc -= 1.f;
            const vec3& o = plan->exhaustOutlet[rng.irange(0, (int)plan->exhaustOutlet.size() - 1)];
            Particle p;
            p.p = root.point(o);
            p.v = vec3(-0.25f - sim.rpm * 0.00005f, 0.05f, rng.bip() * 0.05f) + vec3(rng.bip(), rng.bip(), rng.bip()) * 0.04f;
            p.c = col;
            p.c.w *= 0.6f + 0.8f * sim.smoke;
            p.additive = 0;
            p.size = 0.03f + 0.02f * rng.uni();
            p.life = 0; p.maxLife = 1.6f + rng.uni(); p.grow = 4.f;
            particles.push_back(p);
        }
    }
    if (xray && (mode == Mode::Run || mode == Mode::Showcase)) emitCombustion(dt);
}

// ------------------------------------------------------------------ frame
void Game::frame(double now) {
    if (!glReady) return;
    float dt = lastTime > 0 ? (float)(now - lastTime) : 1.f / 60.f;
    lastTime = now;
    dt = clampf(dt, 0.0005f, 0.05f);
    fps = lerpf(fps, 1.f / dt, 0.05f);
    t += dt;
    shakeT += dt;
    if (!plan) {
        R.begin(camState, t);
        R.render();
        return;
    }
    if (!meshesUploaded) uploadMeshes();
    sessionTime += (mode == Mode::Build || mode == Mode::Repair) ? dt : 0.f;
    updateParts(dt);
    updateTorque(dt);
    if (mode == Mode::Run || mode == Mode::Showcase) updateRun(dt);
    else audio.setEngine(0, 0, 0, false, false, 0);
    computeFrames();
    updateParticles(dt);
    updateCamera(dt);
    if (trayDirty) {
        trayDirty = false;
        if (camFollow && (mode == Mode::Build || mode == Mode::Repair)) {
            computeBounds(true);
            distGoal = frameDist(focusRadius) * kWorkFrame;
        }
        emitTray();
        emitHint();
        if ((mode == Mode::Build || mode == Mode::Repair) && engineComplete() && !completeEmitted) {
            completeEmitted = true;
            audio.trigger(SFX_SUCCESS, 0.7f);
            emit("{\"t\":\"complete\"}");
        } else if (!engineComplete()) completeEmitted = false;
    }
    render();
    updateTelemetry(dt);
}

vec3 Game::project(const vec3& w, bool& vis) const {
    vec4 c = viewProj.mul(vec4(w, 1.f));
    vis = c.w > 0.01f;
    if (!vis) return {0, 0, 0};
    float x = c.x / c.w, y = c.y / c.w;
    vis = std::fabs(x) < 1.2f && std::fabs(y) < 1.2f;
    return {x * 0.5f + 0.5f, 0.5f - y * 0.5f, c.z / c.w};
}

void Game::render() {
    R.begin(camState, t);
    const Plan& P = *plan;
    // frustum planes
    vec4 planes[6];
    const mat4& m = viewProj;
    auto row = [&](int r) { return vec4(m.at(r, 0), m.at(r, 1), m.at(r, 2), m.at(r, 3)); };
    vec4 r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
    auto addp = [](vec4 a, vec4 b, float s) { return vec4(a.x + s * b.x, a.y + s * b.y, a.z + s * b.z, a.w + s * b.w); };
    planes[0] = addp(r3, r0, 1); planes[1] = addp(r3, r0, -1); planes[2] = addp(r3, r1, 1);
    planes[3] = addp(r3, r1, -1); planes[4] = addp(r3, r2, 1); planes[5] = addp(r3, r2, -1);
    auto visible = [&](const vec3& c, float rad) {
        for (const vec4& pl : planes) {
            float l = std::sqrt(pl.x * pl.x + pl.y * pl.y + pl.z * pl.z);
            if ((pl.x * c.x + pl.y * c.y + pl.z * c.z + pl.w) / l < -rad) return false;
        }
        return true;
    };
    float pxScale = camState.proj.m[5] * height * 0.5f;
    // environment
    DrawCmd d;
    d.mesh = floorMesh; d.mat = M_FLOOR; d.shadow = false; d.model = mat4();
    R.draw(d);
    if (P.meshFloorId >= 0) { DrawCmd s; s.mesh = gpuMesh[P.meshFloorId]; s.mat = M_STAND; R.draw(s); }
    if (P.meshStandId >= 0) { DrawCmd s; s.mesh = gpuMesh[P.meshStandId]; s.mat = M_STAND; s.model = root; R.draw(s); }
    if (P.meshBenchId >= 0) { DrawCmd s; s.mesh = gpuMesh[P.meshBenchId]; s.mat = M_BENCH; R.draw(s); }
    if (P.meshGasId >= 0) { DrawCmd s; s.mesh = gpuMesh[P.meshGasId]; s.mat = M_MATT; s.shadow = false; R.draw(s); }
    float pulse = 0.5f + 0.5f * std::sin(t * 6.f);
    bool showRun = mode == Mode::Run || mode == Mode::Showcase;
    for (size_t i = 0; i < P.parts.size(); ++i) {
        const PartInst& p = P.parts[i];
        if (p.mesh < 0) continue;
        bool anim = p.animDir != 0;
        bool vis = p.installed || anim;
        bool ghost = false;
        if (!vis) {
            if (!showRun && !removeMode && selKind == (int)p.kind && canInstall((int)i)) ghost = true;
            else continue;
        }
        mat4 w = ghost ? mat4() : partWorld((int)i);
        if (ghost) {
            // ghost at final pose (no animation offsets)
            PartInst& pm = plan->parts[i];
            int8_t ad = pm.animDir;
            float ex = explode;
            pm.animDir = 0;
            explode = 0;
            w = partWorld((int)i);
            pm.animDir = ad;
            explode = ex;
        }
        const MeshData& md = P.meshes[p.mesh];
        vec3 lc = (md.bmin + md.bmax) * 0.5f;
        float rad = length(md.bmax - md.bmin) * 0.5f;
        vec3 wc = w.point(lc);
        if (!visible(wc, rad * 1.3f)) continue;
        vec4 cw = viewProj.mul(vec4(wc, 1));
        float projR = rad * pxScale / std::max(0.05f, cw.w);
        if (projR < 0.6f && !ghost) continue;
        DrawCmd c;
        c.mesh = gpuMesh[p.mesh];
        c.mat = p.mat;
        c.model = w;
        c.shadow = p.shadow && projR > 3.f;
        c.params = {0, 0, 1, 0};
        if (ghost) {
            c.pass = PASS_GHOST;
            c.color = {0.25f, 0.85f, 1.f, 1.f};
            c.shadow = false;
        } else {
            if ((int)i == activeTorque) { c.params.x = 0.6f + 0.4f * pulse; c.color = {1.f, 0.55f, 0.1f, 1}; }
            else if ((int)i == activeAlign) { c.params.x = 0.5f + 0.4f * pulse; c.color = {0.3f, 1.f, 0.5f, 1}; }
            else if (removeMode && canRemove((int)i) && (selKind < 0 || selKind == (int)p.kind)) { c.params.x = 0.25f + 0.2f * pulse; c.color = {1.f, 0.25f, 0.2f, 1}; }
            else if (kindInfo(p.kind).fasten == Fasten::Torque && p.installed && !p.fastened && !anim) { c.params.x = 0.35f; c.color = {1.f, 0.75f, 0.2f, 1}; }
            if (p.kind == PK_EXH_MANIFOLD || p.kind == PK_TURBO) c.params.y = showRun ? sim.egt : 0.f;
            if (p.cond == 2 && (p.inspected || inspectMode)) c.params.w = 0.35f + 0.25f * pulse;
            else if (p.cond == 1 && (p.inspected || inspectMode)) c.params.w = 0.15f;
            if (xray && isShellKind(p.kind)) {
                c.pass = PASS_XRAY;
                c.params.z = p.kind == PK_BLOCK ? 0.55f : 0.7f;
                c.shadow = false;
            }
            if (c.params.x > 0) c.shadow = c.shadow;
        }
        R.draw(c);
        if (p.mesh2 >= 0 && !ghost) {
            DrawCmd c2 = c;
            c2.mesh = gpuMesh[p.mesh2];
            c2.mat = p.mat2;
            c2.model = w * translate(p.mesh2Off);
            c2.pass = c.pass == PASS_XRAY ? PASS_OPAQUE : c.pass;
            c2.shadow = false;
            R.draw(c2);
        }
    }
    // torque wrench on the active bolt
    if (activeTorque >= 0 && plan->parts[activeTorque].installed && P.meshWrenchId >= 0) {
        mat4 bw = partWorld(activeTorque);
        float sw = (wrenchSwing - 0.5f) * 0.9f;
        mat4 tool = bw * translate({0, 0.02f, 0}) * rotY(sw + plan->parts[activeTorque].torque * 0.002f);
        DrawCmd c;
        c.mesh = gpuMesh[P.meshWrenchId]; c.mat = M_TOOL; c.model = tool * translate({0, 0.02f, 0});
        R.draw(c);
        DrawCmd s;
        s.mesh = gpuMesh[P.meshSocketId]; s.mat = M_TOOL; s.model = tool * translate({0, 0.012f, 0});
        R.draw(s);
    }
    // timing reference marks
    if (activeAlign >= 0 && kindInfo(plan->parts[activeAlign].kind).fasten == Fasten::AlignTiming) {
        for (size_t i = 0; i < P.parts.size(); ++i) {
            const PartInst& p = P.parts[i];
            if ((p.kind != PK_CAM_SPROCKET && p.kind != PK_CRANK_SPROCKET) || !p.installed) continue;
            mat4 base = p.parent == P_CAM ? root * (plan->cams[p.pid].inBlock ? mat4() : plan->L.banks[plan->cams[p.pid].bank].frame) *
                                                translate(plan->cams[p.pid].pos)
                                          : root;
            DrawCmd c;
            c.mesh = gpuMesh[P.meshMarkerId]; c.mat = M_MARK; c.shadow = false;
            vec3 off = p.mesh2Off + vec3(0.004f, 0.012f, 0);
            c.model = base * translate(p.pose.p) * translate(off) * scale({0.6f, 1.6f, 0.6f});
            R.draw(c);
        }
    }
    // combustion glow volumes
    if (xray && showRun && unitCylMesh >= 0) {
        const EngineLayout& L = plan->L;
        for (size_t c = 0; c < L.cyl.size(); ++c) {
            const CylLayout& cy = L.cyl[c];
            const BankLayout& bk = L.banks[cy.bank];
            float cyc = wrapDeg720(thetaVis - cy.fireDeg);
            float pinY = (bk.frame.dir({0, 1, 0}), 0.f);
            (void)pinY;
            mat4 pm = pistonM[c];
            // piston pin position along bank axis in bank-local coords
            float g = (thetaVis + cy.alphaDeg - bk.betaDeg) * DEG;
            float s2 = L.r * std::sin(g);
            float tp = L.r * std::cos(g) + std::sqrt(std::max(0.f, L.Lr * L.Lr - s2 * s2));
            float crown = tp + L.CH;
            float top = L.deck + 0.06f * L.B;
            float h = std::max(0.002f, top - crown);
            vec3 col;
            float a;
            if (cyc < 180.f) { float k = cyc / 180.f; col = lerp(vec3(1.f, 0.55f, 0.12f), vec3(0.6f, 0.12f, 0.04f), k); a = 1.2f * (1.f - k * 0.7f); }
            else if (cyc < 360.f) { float k = (cyc - 180.f) / 180.f; col = vec3(0.35f, 0.28f, 0.22f); a = 0.5f * (1.f - k); }
            else if (cyc < 540.f) { float k = (cyc - 360.f) / 180.f; col = vec3(0.15f, 0.45f, 1.f); a = 0.25f + 0.35f * k; }
            else { float k = (cyc - 540.f) / 180.f; col = lerp(vec3(0.15f, 0.45f, 1.f), vec3(0.8f, 0.7f, 0.3f), k * k); a = 0.6f + 0.6f * k; }
            if (!sim.running) a *= 0.25f;
            DrawCmd dc;
            dc.mesh = gpuMesh[unitCylMesh];
            dc.pass = PASS_GLOW;
            dc.shadow = false;
            float R0 = L.B * 0.5f - 0.0008f;
            dc.model = root * bk.frame * translate({cy.x, crown, 0}) * scale({R0, h, R0});
            dc.color = {col.x, col.y, col.z, a * 0.55f};
            dc.params = {0, 0, 1, 0};
            R.draw(dc);
            // flame front
            float fc = cyc > 690.f ? cyc - 720.f : cyc;
            if (sim.running && fc > -18.f && fc < 45.f && unitSphereMesh >= 0) {
                float k = clampf((fc + 18.f) / 50.f, 0.f, 1.f);
                float rf = L.B * (0.08f + 0.75f * k);
                vec3 tipL = c < plan->plugTip.size() ? plan->plugTip[c] : vec3(cy.x, L.deck, 0);
                DrawCmd fl;
                fl.mesh = gpuMesh[unitSphereMesh];
                fl.pass = PASS_GLOW;
                fl.shadow = false;
                fl.model = root * bk.frame * translate({tipL.x, top - 0.01f * L.B, tipL.z}) * scale({rf, rf * 0.8f, rf});
                vec3 fcol = lerp(vec3(1.f, 0.95f, 0.75f), vec3(1.f, 0.45f, 0.08f), k);
                fl.color = {fcol.x, fcol.y, fcol.z, 1.4f * (1.f - k * 0.6f)};
                mat4 bw = root * bk.frame;
                vec3 base = bw.point({cy.x, crown, 0});
                vec3 ax = normalize(bw.dir({0, 1, 0}));
                fl.clipA = {base.x, base.y, base.z, R0};
                fl.clipB = {ax.x, ax.y, ax.z, h};
                fl.params = {0, 0, 1, 0};
                R.draw(fl);
            }
            (void)pm;
        }
    }
    R.setParticles(particles);
    // shadow bounds cover engine + bench
    vec3 sc = lerp(vec3(0, -0.2f, 0), plan->benchCenter, 0.45f);
    R.setShadowBounds(sc, 0.75f + plan->benchLen * 0.6f + plan->L.size * 0.5f);
    R.render();
    // labels
    labelWork.clear();
    if (activeTorque >= 0) {
        int grp = plan->parts[activeTorque].seqGroup;
        if (grp >= 0)
            for (size_t i = 0; i < P.parts.size(); ++i) {
                const PartInst& p = P.parts[i];
                if (p.seqGroup != grp || !p.installed || p.mesh < 0) continue;
                bool vis = false;
                vec3 s = project(partWorld((int)i).point({0, 0.012f, 0}), vis);
                if (!vis) continue;
                float state = p.fastened ? 1.f : ((int)i == activeTorque ? 2.f : 0.f);
                labelWork.push_back({s.x, s.y, 0.f, (float)(p.seqIndex + 1), state, (float)p.stage});
            }
    }
    if (xray && showRun) {
        const EngineLayout& L = plan->L;
        for (size_t c = 0; c < L.cyl.size(); ++c) {
            const CylLayout& cy = L.cyl[c];
            float cyc = wrapDeg720(thetaVis - cy.fireDeg);
            int stroke = cyc < 180 ? 2 : cyc < 360 ? 3 : cyc < 540 ? 0 : 1;
            bool vis = false;
            vec3 s = project((root * L.banks[cy.bank].frame).point({cy.x, L.deck + L.headH + 0.3f * L.B, 0}), vis);
            if (vis) labelWork.push_back({s.x, s.y, 1.f, (float)stroke, (int)c == focusCyl ? 1.f : 0.f, (float)cy.number});
        }
    }
    {
        std::lock_guard<std::mutex> lk(snapMtx);
        labelSnap = labelWork;
    }
}

// ------------------------------------------------------------------ picking
void Game::pick(float x, float y) {
    if (!plan) return;
    mat4 inv = inverse(viewProj);
    float nx = x * 2.f - 1.f, ny = 1.f - y * 2.f;
    vec4 a = inv.mul(vec4(nx, ny, -1.f, 1.f)), b = inv.mul(vec4(nx, ny, 1.f, 1.f));
    vec3 ro = a.xyz() / a.w, rf = b.xyz() / b.w;
    vec3 rd = normalize(rf - ro);
    bool showRun = mode == Mode::Run || mode == Mode::Showcase;
    if (showRun) {
        // tap a cylinder to focus combustion view
        float best = 1e9f;
        int bc = -1;
        for (size_t c = 0; c < plan->L.cyl.size(); ++c) {
            bool vis = false;
            const CylLayout& cy = plan->L.cyl[c];
            vec3 s = project((root * plan->L.banks[cy.bank].frame).point({cy.x, plan->L.deck, 0}), vis);
            if (!vis) continue;
            float d = std::hypot(s.x - x, (s.y - y) * height / std::max(1, width) * 1.f);
            if (d < best) { best = d; bc = (int)c; }
        }
        if (bc >= 0 && best < 0.08f) { focusCyl = bc; audio.trigger(SFX_UI, 0.4f); }
        return;
    }
    struct Cand { int i; float t; float sd; };
    int bestHit = -1;
    float bestT = 1e9f, bestSd = 1e9f;
    int bestNear = -1;
    for (size_t i = 0; i < plan->parts.size(); ++i) {
        const PartInst& p = plan->parts[i];
        if (p.mesh < 0) continue;
        bool cand;
        if (removeMode) cand = canRemove((int)i);
        else if (selKind >= 0 && (int)p.kind == selKind && canInstall((int)i)) cand = true;
        else cand = p.installed || p.animDir != 0;
        if (!cand) continue;
        mat4 w;
        if (!p.installed && p.animDir == 0) {
            PartInst& pm = plan->parts[i];
            float ex = explode;
            explode = 0;
            w = partWorld((int)i);
            explode = ex;
            (void)pm;
        } else w = partWorld((int)i);
        const MeshData& md = plan->meshes[p.mesh];
        mat4 iw = inverse(w);
        vec3 lo = iw.point(ro), ld = normalize(iw.dir(rd));
        float t0 = 0, t1 = 1e9f;
        bool hit = true;
        vec3 pad(0.002f, 0.002f, 0.002f);
        vec3 bmin = md.bmin - pad, bmax = md.bmax + pad;
        for (int k = 0; k < 3; ++k) {
            if (std::fabs(ld[k]) < 1e-8f) { if (lo[k] < bmin[k] || lo[k] > bmax[k]) { hit = false; break; } continue; }
            float ta = (bmin[k] - lo[k]) / ld[k], tb = (bmax[k] - lo[k]) / ld[k];
            if (ta > tb) std::swap(ta, tb);
            t0 = std::max(t0, ta);
            t1 = std::min(t1, tb);
            if (t0 > t1) { hit = false; break; }
        }
        bool isTarget = removeMode || (selKind >= 0 && (int)p.kind == selKind && !p.installed);
        vec3 wc = w.point((md.bmin + md.bmax) * 0.5f);
        bool vis = false;
        vec3 sc = project(wc, vis);
        float sd = vis ? std::hypot(sc.x - x, (sc.y - y) * (float)height / std::max(1, width)) : 1e9f;
        if (hit) {
            float wt = length(w.point(lo + ld * t0) - ro);
            float bias = isTarget ? 0.f : 0.05f;  // prefer actionable parts
            if (wt + bias < bestT) { bestT = wt + bias; bestHit = (int)i; }
        }
        if (isTarget && sd < bestSd) { bestSd = sd; bestNear = (int)i; }
    }
    int choice = -1;
    if (bestNear >= 0 && bestSd < 0.05f) choice = bestNear;
    if (choice < 0) choice = bestHit;
    if (choice < 0 && bestNear >= 0 && bestSd < 0.09f) choice = bestNear;
    if (choice < 0) return;
    PartInst& p = plan->parts[choice];
    if (removeMode) {
        if (canRemove(choice)) remove(choice, 0, false);
        else { audio.trigger(SFX_ERROR, 0.4f); emitInfo(choice); }
        return;
    }
    if (!p.installed && canInstall(choice)) {
        install(choice, 0, false);
        return;
    }
    if (p.installed) {
        if (kindInfo(p.kind).fasten == Fasten::Torque && !p.fastened) activateTorque(choice);
        else if ((kindInfo(p.kind).fasten == Fasten::AlignRing || kindInfo(p.kind).fasten == Fasten::AlignTiming) && !p.fastened) activateAlign(choice);
        if (inspectMode) { p.inspected = true; }
        emitInfo(choice);
        audio.trigger(SFX_UI, 0.3f);
    }
}

void Game::touch(int type, float x, float y, float a, float b) {
    switch (type) {
        case 0: {  // orbit drag (dx, dy normalized by height)
            float dyaw = -x * 3.4f, dpitch = y * 2.6f;
            yawGoal += dyaw;
            pitchGoal = clampf(pitchGoal + dpitch, -0.12f, 1.3f);
            yaw = lerpf(yaw, yaw + wrapPi(yawGoal - yaw), 0.65f);
            pitch = lerpf(pitch, pitchGoal, 0.65f);
            float age = std::max(1.f / 120.f, lastDragAge);
            vYaw = dyaw / age;
            vPitch = dpitch / age;
            vYaw = clampf(vYaw, -9.f, 9.f);
            vPitch = clampf(vPitch, -6.f, 6.f);
            lastDragAge = 0;
            userTouchT = 0;
            break;
        }
        case 1:  // pinch scale
            if (x > 0.01f) {
                float mn = plan ? engRadius * 0.55f : 0.22f, mxD = plan ? frameDist(engRadius) * 2.4f : 4.5f;
                distGoal = clampf(distGoal / x, mn, mxD);
                dist = lerpf(dist, distGoal, 0.6f);
            }
            userTouchT = 0;
            vYaw = vPitch = 0;
            break;
        case 2: {  // pan
            vec3 fw = normalize(camTarget - camState.pos);
            vec3 rt = normalize(cross(fw, {0, 1, 0}));
            vec3 up = cross(rt, fw);
            camFollow = false;
            camTargetGoal = camTargetGoal - rt * (x * dist * 1.1f) + up * (y * dist * 1.1f);
            if (plan) {
                vec3 c = root.point(engCenter);
                vec3 d = camTargetGoal - c;
                float lim = engRadius * 1.6f + 0.3f;
                if (length(d) > lim) camTargetGoal = c + normalize(d) * lim;
            }
            camTarget = lerp(camTarget, camTargetGoal, 0.6f);
            userTouchT = 0;
            vYaw = vPitch = 0;
            break;
        }
        case 3: pick(x, y); break;
        case 4: if (mode == Mode::Run || mode == Mode::Showcase) heroCamera(false); else resetCamera(false); break;
        case 5:  // finger down: stop inertia
            vYaw = vPitch = 0;
            userTouchT = 0;
            break;
        case 6:  // finger up: keep fling only if the last drag was recent
            if (lastDragAge > 0.08f) vYaw = vPitch = 0;
            userTouchT = 0.07f;
            break;
        default: break;
    }
    (void)a; (void)b;
}

// ------------------------------------------------------------------ events
void Game::emit(const std::string& json) { events.push_back(json); }
void Game::toast(const std::string& text, const char* style) { emit("{\"t\":\"toast\",\"text\":" + jstr(text) + ",\"style\":" + jstr(style) + "}"); }

std::vector<std::string> Game::drainEvents() {
    std::vector<std::string> out;
    out.swap(events);
    return out;
}

void Game::emitTray() {
    if (!plan || mode == Mode::Showcase) return;
    struct E { int kind, n, left, dmg; int first; };
    std::vector<E> items;
    auto find = [&](int k) -> E* { for (E& e : items) if (e.kind == k) return &e; return nullptr; };
    for (size_t i = 0; i < plan->parts.size(); ++i) {
        const PartInst& p = plan->parts[i];
        bool ok = removeMode ? canRemove((int)i) : canInstall((int)i);
        if (!removeMode && !p.installed) {
            E* e = find(p.kind);
            if (!e) { items.push_back({p.kind, 0, 0, 0, (int)i}); e = &items.back(); }
            e->left++;
            if (ok) e->n++;
            if (p.cond > 0 || p.used) e->dmg++;
        } else if (removeMode && ok) {
            E* e = find(p.kind);
            if (!e) { items.push_back({p.kind, 0, 0, 0, (int)i}); e = &items.back(); }
            e->n++;
            e->left++;
            if (p.cond > 0) e->dmg++;
        }
    }
    std::stable_sort(items.begin(), items.end(), [](const E& a, const E& b) {
        if ((a.n > 0) != (b.n > 0)) return a.n > 0;
        return a.first < b.first;
    });
    std::string o = "{\"t\":\"tray\",\"mode\":" + jstr(removeMode ? "remove" : "install") + ",\"sel\":" + std::to_string(selKind) + ",\"items\":[";
    bool first = true;
    int shown = 0;
    for (const E& e : items) {
        if (e.n == 0 && shown > 40) continue;
        const KindInfo& ki = kindInfo(e.kind);
        if (!first) o += ",";
        first = false;
        shown++;
        o += "{\"k\":" + std::to_string(e.kind) + ",\"name\":" + jstr(ki.name) + ",\"cat\":" + jstr(ki.cat) + ",\"n\":" + std::to_string(e.n) +
             ",\"left\":" + std::to_string(e.left) + ",\"fasten\":" + jstr(fastenName(ki.fasten)) + ",\"dmg\":" + std::to_string(e.dmg) +
             ",\"price\":" + jnum(ki.price) + ",\"virt\":" + (isVirtual(e.kind) ? "true" : "false") + "}";
    }
    o += "]}";
    emit(o);
    // keep selection valid
    if (selKind >= 0) {
        bool any = false;
        for (const E& e : items) if (e.kind == selKind && e.n > 0) any = true;
        if (!any) selKind = -1;
    }
}

void Game::emitHint() {
    if (!plan) return;
    std::string h;
    if (activeTorque >= 0) {
        const PartInst& p = plan->parts[activeTorque];
        float target = p.torqueStages[std::min(p.stage, std::max(0, p.stages - 1))];
        char b[200];
        std::snprintf(b, sizeof b, "Torque %s to %.0f Nm%s. Hold to pull the wrench, release on target.", p.label.c_str(), target,
                      p.stages > 1 ? (p.stage == 0 ? " (stage 1)" : " (final stage)") : "");
        h = b;
    } else if (activeAlign >= 0) {
        const PartInst& p = plan->parts[activeAlign];
        h = kindInfo(p.kind).fasten == Fasten::AlignRing ? "Rotate the ring so its gap sits on the marked position. Staggered gaps stop blow-by."
                                                          : "Line up the yellow timing marks on the sprockets with the reference marks, then lock it.";
    } else if (selKind >= 0) {
        const KindInfo& ki = kindInfo(selKind);
        h = std::string(ki.name) + ": " + ki.desc;
    } else if (removeMode) {
        h = "Teardown: tap a highlighted part to remove it. Parts with nothing on top of them come off first.";
    } else {
        h = "Pick the next part from the tray. Glowing outlines show where it goes.";
    }
    emit("{\"t\":\"hint\",\"text\":" + jstr(h) + "}");
}

void Game::emitInfo(int i) {
    const PartInst& p = plan->parts[i];
    const KindInfo& ki = kindInfo(p.kind);
    std::string spec;
    char b[160];
    if (ki.fasten == Fasten::Torque) {
        if (p.stages > 1) std::snprintf(b, sizeof b, "Torque: %.0f Nm then %.0f Nm (now %.0f)", p.torqueStages[0], p.torqueStages[1], p.torque);
        else std::snprintf(b, sizeof b, "Torque: %.0f Nm (now %.0f)", p.torqueStages[0], p.torque);
        spec = b;
    } else if (ki.fasten == Fasten::Snug) spec = "Snug fit with a ratchet or impact gun";
    else if (ki.fasten == Fasten::AlignRing) { std::snprintf(b, sizeof b, "Gap position: %.0f deg (target %.0f)", wrapDeg360(p.align / DEG), wrapDeg360(p.alignTarget / DEG)); spec = b; }
    else if (ki.fasten == Fasten::AlignTiming) { std::snprintf(b, sizeof b, "Cam timing offset: %+.0f teeth", p.align); spec = b; }
    const char* cond = (!p.inspected && !inspectMode && buildMode == Mode::Repair) ? "Not inspected" : p.cond == 2 ? "DAMAGED" : p.cond == 1 ? "Worn" : (p.used ? "Used (single-use part)" : "Good");
    emit("{\"t\":\"info\",\"name\":" + jstr(p.label) + ",\"desc\":" + jstr(ki.desc) + ",\"cat\":" + jstr(ki.cat) + ",\"spec\":" + jstr(spec) +
         ",\"cond\":" + jstr(cond) + ",\"price\":" + jnum(ki.price) + ",\"removable\":" + (canRemove(i) ? "true" : "false") + "}");
}

// ------------------------------------------------------------------ diagnostics & report
void Game::diag(const std::string& kind) {
    computeHealth();
    const SimHealth& h = sim.health();
    int n = plan->spec.cylinders;
    if (kind == "compression") {
        if (!(tools & TOOL_COMPRESSION)) { toast("You need a Compression Tester (Tool Shop).", "warn"); return; }
        std::string o = "{\"t\":\"diag\",\"kind\":\"compression\",\"unit\":\"psi\",\"values\":[";
        for (int c = 0; c < n; ++c) {
            float psi = 14.7f * std::pow(plan->spec.cr, 1.1f) * 0.9f * std::pow(clampf(h.seal[c], 0.05f, 1.f), 1.3f) * (0.97f + 0.06f * rng.uni());
            o += (c ? "," : "") + jnum(psi);
        }
        emit(o + "]}");
        audio.trigger(SFX_AIR, 0.6f);
    } else if (kind == "leakdown") {
        if (!(tools & TOOL_LEAKDOWN)) { toast("You need a Leak-Down Tester (Tool Shop).", "warn"); return; }
        std::string o = "{\"t\":\"diag\",\"kind\":\"leakdown\",\"unit\":\"%\",\"values\":[";
        std::string where = "[";
        for (int c = 0; c < n; ++c) {
            float leak = (1.f - clampf(h.seal[c], 0.f, 1.f)) * 85.f + 4.f + rng.uni() * 2.f;
            o += (c ? "," : "") + jnum(leak);
            std::string w = "-";
            for (const PartInst& p : plan->parts) {
                int pc = p.cyl;
                if (p.parent == P_PISTON || p.parent == P_ROD) pc = p.pid;
                if (p.parent == P_VALVE) pc = plan->valves[p.pid].cyl;
                if (p.cond != 2) continue;
                if ((p.kind == PK_RING_TOP || p.kind == PK_RING_2ND || p.kind == PK_PISTON) && pc == c) w = "Hissing at oil filler (rings)";
                if (p.kind == PK_VALVE_EX && pc == c) w = "Hissing at tailpipe (exhaust valve)";
                if (p.kind == PK_VALVE_IN && pc == c && w == "-") w = "Hissing at throttle body (intake valve)";
                if (p.kind == PK_HEAD_GASKET && (c == p.seqIndex || c == p.seqIndex + 1)) w = "Bubbles in coolant (head gasket)";
            }
            where += (c ? "," : "") + jstr(w);
        }
        emit(o + "],\"where\":" + where + "]}");
        audio.trigger(SFX_AIR, 0.8f, 0.8f);
    } else if (kind == "oil") {
        std::string txt = "Oil level OK, amber and clean.";
        if (h.coolantLeak > 0.2f) txt = "Milky, chocolate-milk oil on the dipstick: coolant is mixing into the oil.";
        else if (h.knock > 0.3f) txt = "Glittering metal flakes in the oil. Something is eating a bearing.";
        else if (h.oilBurn > 0.25f) txt = "Oil level is two litres low and the plugs are oily. It is burning oil.";
        else if (h.rich > 0.2f) txt = "Oil smells of petrol: fuel is washing past the rings.";
        emit("{\"t\":\"diag\",\"kind\":\"oil\",\"text\":" + jstr(txt) + "}");
        audio.trigger(SFX_CLINK, 0.4f, 1.4f);
    }
}

void Game::report() {
    computeHealth();
    int faults = 0, worn = 0, used = 0;
    float q = 0;
    int qn = 0;
    for (const PartInst& p : plan->parts) {
        if (p.cond == 2) faults++;
        else if (p.cond == 1) worn++;
        if (p.used) used++;
        if (kindInfo(p.kind).fasten == Fasten::Torque) { q += p.quality; qn++; }
        if (kindInfo(p.kind).fasten == Fasten::AlignRing) { q += 1.f - std::fabs(wrapPi(p.align - p.alignTarget)) / PI * 0.8f; qn++; }
        if (kindInfo(p.kind).fasten == Fasten::AlignTiming) { q += 1.f - std::min(1.f, std::fabs(p.align) * 0.35f); qn++; }
    }
    float quality = qn ? q / qn : 1.f;
    quality *= 1.f - std::min(0.3f, outOfSeq * 0.03f);
    float pk, pkr, pn, pnr;
    sim.theoretical(pk, pkr, pn, pnr);
    float dynoKw = sim.peakKw > 0 ? sim.peakKw : 0.f;
    emit("{\"t\":\"report\",\"engine\":" + jstr(engineId) + ",\"quality\":" + jnum(quality) + ",\"faults\":" + std::to_string(faults) +
         ",\"worn\":" + std::to_string(worn) + ",\"used\":" + std::to_string(used) + ",\"partsCost\":" + jnum(partsCost) +
         ",\"snapped\":" + std::to_string(snapped) + ",\"outOfSeq\":" + std::to_string(outOfSeq) + ",\"time\":" + jnum(sessionTime) +
         ",\"complete\":" + (engineComplete() ? "true" : "false") + ",\"peakKw\":" + jnum(dynoKw) + ",\"peakNm\":" + jnum(sim.peakNm) +
         ",\"theoKw\":" + jnum(pk) + ",\"theoNm\":" + jnum(pn) + "}");
}

std::string Game::serialize() const {
    std::string o = engineId + "|" + std::to_string((int)buildMode) + "|" + jnum(partsCost) + "|" + jnum(sessionTime) + "|";
    char b[96];
    for (const PartInst& p : plan->parts) {
        std::snprintf(b, sizeof b, "%d,%d,%.1f,%d,%d,%d,%d,%.3f,%.2f,%d;", p.installed ? 1 : 0, p.fastened ? 1 : 0, p.torque, p.stage, p.cond,
                      p.used ? 1 : 0, p.lubed ? 1 : 0, p.align, p.quality, p.inspected ? 1 : 0);
        o += b;
    }
    return o;
}

void Game::deserialize(const std::string& s) {
    std::vector<std::string> f;
    size_t pos = 0;
    for (int k = 0; k < 4; ++k) {
        size_t q = s.find('|', pos);
        if (q == std::string::npos) return;
        f.push_back(s.substr(pos, q - pos));
        pos = q + 1;
    }
    partsCost = (float)std::atof(f[2].c_str());
    sessionTime = (float)std::atof(f[3].c_str());
    std::string rest = s.substr(pos);
    size_t i = 0, st = 0;
    while (i < plan->parts.size() && st < rest.size()) {
        size_t e = rest.find(';', st);
        if (e == std::string::npos) break;
        std::string item = rest.substr(st, e - st);
        st = e + 1;
        int inst, fas, stage, cond, used, lubed, insp;
        float tq, al, ql;
        if (std::sscanf(item.c_str(), "%d,%d,%f,%d,%d,%d,%d,%f,%f,%d", &inst, &fas, &tq, &stage, &cond, &used, &lubed, &al, &ql, &insp) == 10) {
            PartInst& p = plan->parts[i];
            p.installed = inst; p.fastened = fas; p.torque = tq; p.stage = stage; p.cond = (uint8_t)cond; p.used = used; p.lubed = lubed;
            p.align = al; p.quality = ql; p.inspected = insp;
            p.animT = isVirtual(p.kind) ? (p.installed ? 1.f : 0.f) : 1.f;
            if (kindInfo(p.kind).fasten == Fasten::AlignTiming) {
                int b = plan->spec.vt == Valvetrain::OHV ? 0 : std::max(0, (int)p.bank);
                camErr[b] = p.installed ? p.align * (360.f / plan->chainTeeth) : 0.f;
            }
        }
        ++i;
    }
}

// ------------------------------------------------------------------ telemetry
void Game::updateTelemetry(float dt) {
    (void)dt;
    float T[T_COUNT] = {0};
    T[T_RPM] = sim.rpm; T[T_TORQUE] = sim.torque; T[T_KW] = sim.powerKw; T[T_BOOST] = sim.boost; T[T_OIL] = sim.oilPsi;
    T[T_COOLANT] = sim.coolant; T[T_RUNNING] = sim.running; T[T_CRANKING] = sim.cranking; T[T_EGT] = sim.egt; T[T_LOAD] = sim.load;
    T[T_AFR] = sim.afr; T[T_THROTTLE] = sim.dyno ? 1.f : throttle.load(); T[T_DYNO] = sim.dyno; T[T_DYNO_PROG] = sim.dynoProgress;
    int inst = 0, tot = 0;
    for (const PartInst& p : plan->parts) {
        if (isVirtual(p.kind)) continue;
        tot++;
        if (p.installed && p.fastened && p.animDir == 0) inst++;
    }
    T[T_INSTALLED] = inst; T[T_TOTAL] = tot;
    if (activeTorque >= 0) {
        const PartInst& p = plan->parts[activeTorque];
        T[T_TQ_ACTIVE] = 1; T[T_TQ_NOW] = p.torque; T[T_TQ_TARGET] = p.torqueStages[std::min(p.stage, std::max(0, p.stages - 1))];
        T[T_TQ_STAGE] = p.stage + 1; T[T_TQ_STAGES] = std::max(1, p.stages);
    }
    if (activeAlign >= 0) {
        const PartInst& p = plan->parts[activeAlign];
        bool ring = kindInfo(p.kind).fasten == Fasten::AlignRing;
        T[T_ALIGN] = ring ? 1 : 2;
        T[T_ALIGN_VAL] = ring ? wrapDeg360(p.align / DEG) : p.align;
        T[T_ALIGN_TGT] = ring ? wrapDeg360(p.alignTarget / DEG) : 0;
    }
    T[T_MODE] = (float)(int)mode; T[T_XRAY] = xray; T[T_SLOWMO] = slowmo; T[T_FOCUS_CYL] = focusCyl;
    if (focusCyl >= 0 && focusCyl < (int)plan->L.cyl.size()) {
        float cyc = wrapDeg720(thetaVis - plan->L.cyl[focusCyl].fireDeg);
        T[T_FOCUS_STROKE] = cyc < 180 ? 2 : cyc < 360 ? 3 : cyc < 540 ? 0 : 1;
        T[T_FOCUS_DEG] = cyc;
        T[T_FOCUS_P] = sim.cylPressure(cyc);
        T[T_FOCUS_V] = sim.cylVolume(cyc);
        T[T_EXPLODE] = plan->L.cyl[focusCyl].number;
    }
    T[T_SMOKE] = sim.smokeType; T[T_LIMITER] = sim.limiter; T[T_ROLL] = standRoll; T[T_FPS] = fps; T[T_CALLS] = R.drawCalls();
    T[T_TRIS] = R.triangles(); T[T_COST] = partsCost; T[T_REMOVE] = removeMode; T[T_COMPLETE] = engineComplete();
    T[T_THETA] = thetaVis; T[T_MAP] = sim.mapBar; T[T_REDLINE] = plan->spec.redline; T[T_IDLE] = plan->spec.idle; T[T_HOLDING] = holding.load();
    T[T_TIME] = sessionTime;
    std::vector<float> cv;
    for (int i = 0; i < sim.curveN; ++i) { cv.push_back(sim.curveRpm[i]); cv.push_back(sim.curveNm[i]); cv.push_back(sim.curveKw[i]); }
    std::vector<float> pv;
    for (int k = 0; k < 72; ++k) { float c = k * 10.f; pv.push_back(sim.cylVolume(c)); pv.push_back(sim.cylPressure(c)); }
    std::lock_guard<std::mutex> lk(snapMtx);
    std::memcpy(tel, T, sizeof tel);
    curveSnap.swap(cv);
    pvSnap.swap(pv);
}

int Game::telemetry(float* out, int max) {
    std::lock_guard<std::mutex> lk(snapMtx);
    int n = std::min(max, (int)T_COUNT);
    std::memcpy(out, tel, n * sizeof(float));
    return n;
}
int Game::labels(float* out, int max) {
    std::lock_guard<std::mutex> lk(snapMtx);
    int n = std::min((int)labelSnap.size(), max / 6);
    for (int i = 0; i < n; ++i) std::memcpy(out + i * 6, &labelSnap[i], 6 * sizeof(float));
    return n;
}
int Game::curve(float* out, int max) {
    std::lock_guard<std::mutex> lk(snapMtx);
    int n = std::min((int)curveSnap.size(), max);
    std::memcpy(out, curveSnap.data(), n * sizeof(float));
    return n / 3;
}
int Game::pvLoop(float* out, int max) {
    std::lock_guard<std::mutex> lk(snapMtx);
    int n = std::min((int)pvSnap.size(), max);
    std::memcpy(out, pvSnap.data(), n * sizeof(float));
    return n / 2;
}

// ------------------------------------------------------------------ commands
void Game::command(const std::string& cmd, const std::string& arg, float v) {
    auto split = [](const std::string& s) {
        std::vector<std::string> o;
        size_t p = 0;
        while (true) {
            size_t q = s.find('|', p);
            o.push_back(s.substr(p, q == std::string::npos ? std::string::npos : q - p));
            if (q == std::string::npos) break;
            p = q + 1;
        }
        return o;
    };
    if (cmd == "showcase") { loadSession(arg.empty() ? "v8_62" : arg, Mode::Showcase, "", ""); return; }
    if (cmd == "load") {
        std::vector<std::string> a = split(arg);
        if (a.size() >= 2 && a[0] == "build") loadSession(a[1], Mode::Build, "", "");
        else if (a.size() >= 3 && a[0] == "repair") loadSession(a[1], Mode::Repair, a[2], "");
        return;
    }
    if (cmd == "resume") {
        std::vector<std::string> a = split(arg);
        if (a.size() >= 2) loadSession(a[0], std::atoi(a[1].c_str()) == (int)Mode::Repair ? Mode::Repair : Mode::Build, "", arg);
        return;
    }
    if (cmd == "tools") { tools = (int)v; return; }
    if (cmd == "volume") { audio.setMaster(clampf(v, 0.f, 1.5f)); return; }
    if (cmd == "quality") { R.setShadowSize(v < 0.5f ? 1024 : v < 1.5f ? 2048 : 2048); return; }
    if (cmd == "ui") { audio.trigger(v > 0.5f ? SFX_CASH : SFX_UI, 0.45f); return; }
    if (cmd == "sfx") { audio.trigger((Sfx)clampf(v, 0, SFX_COUNT - 1), 0.7f); return; }
    if (cmd == "music") { audio.setMusic(clampf(v, 0.f, 1.f)); return; }
    if (cmd == "safe") {
        float l, tt, r, bb;
        if (std::sscanf(arg.c_str(), "%f,%f,%f,%f", &l, &tt, &r, &bb) == 4) {
            safeL = clampf(l, 0, 0.48f); safeT = clampf(tt, 0, 0.45f); safeR = clampf(r, 0, 0.45f); safeB = clampf(bb, 0, 0.45f);
            if (plan && camFollow) distGoal = (mode == Mode::Run || mode == Mode::Showcase) ? frameDist(engRadius) * kHeroFrame : frameDist(focusRadius) * kWorkFrame;
        }
        return;
    }
    if (cmd == "engineGain") { audio.setEngineGain(clampf(v, 0.f, 1.5f)); return; }
    if (!plan) return;
    if (cmd == "select") { selKind = (int)v; selectKind((int)v); trayDirty = true; return; }
    if (cmd == "install") { if (removeMode) removeKind((int)v, false); else installKind((int)v, false); selKind = (int)v; return; }
    if (cmd == "installAll") { if (removeMode) removeKind((int)v, true); else installKind((int)v, true); selKind = (int)v; return; }
    if (cmd == "removeMode") { removeMode = v > 0.5f; selKind = -1; trayDirty = true; return; }
    if (cmd == "inspect") { inspectMode = v > 0.5f; return; }
    if (cmd == "explode") { explodeGoal = clampf(v, 0.f, 1.f); audio.trigger(SFX_WHOOSH, 0.4f); return; }
    if (cmd == "xray") { xray = v > 0.5f; return; }
    if (cmd == "slowmo") { slowmo = clampf(v, 0.005f, 1.f); return; }
    if (cmd == "flip") { autoFlip = true; setStandRoll(standRollGoal > 1.f ? 0.f : PI); return; }
    if (cmd == "autoflip") { autoFlip = v > 0.5f; return; }
    if (cmd == "focus") { resetCamera(false); return; }
    if (cmd == "camera") {
        vYaw = vPitch = 0;
        if (arg == "front") { camFollow = true; yawGoal = PI * 0.5f; pitchGoal = 0.12f; distGoal = frameDist(focusRadius) * kWorkFrame; }
        else if (arg == "side") { camFollow = true; yawGoal = 0.f; pitchGoal = 0.1f; distGoal = frameDist(focusRadius) * kWorkFrame; }
        else if (arg == "top") { camFollow = true; pitchGoal = 1.22f; distGoal = frameDist(focusRadius) * kWorkFrame; }
        else if (arg == "iso") { resetCamera(false); }
        else if (arg == "bench") {
            camFollow = false;
            camTargetGoal = plan->benchCenter + vec3(0, 0.1f, 0);
            distGoal = frameDist(plan->benchLen * 0.5f);
            vec3 d = normalize(cross(normalize(plan->benchAxis), {0, 1, 0}) * -1.f + vec3(0, 0.9f, 0));
            aimFrom(d, 1.1f);
        }
        return;
    }

    if (cmd == "lube") { lube = v > 0.5f; return; }
    if (cmd == "newParts") { newParts = v > 0.5f; return; }
    if (cmd == "ringAngle" && activeAlign >= 0) {
        PartInst& p = plan->parts[activeAlign];
        if (kindInfo(p.kind).fasten == Fasten::AlignRing) {
            float prev = p.align;
            p.align = v * DEG;
            if (std::fabs(wrapPi(prev - p.align)) > 0.2f) audio.trigger(SFX_RING, 0.15f, 1.3f);
        }
        return;
    }
    if (cmd == "ringSet" && activeAlign >= 0) {
        PartInst& p = plan->parts[activeAlign];
        float err = std::fabs(wrapPi(p.align - p.alignTarget)) / DEG;
        p.fastened = true;
        p.quality = 1.f - std::min(0.8f, err / 120.f);
        emit("{\"t\":\"alignResult\",\"err\":" + jnum(err) + "}");
        audio.trigger(SFX_RING, 0.5f);
        activeAlign = -1;
        for (size_t i = 0; i < plan->parts.size(); ++i) {
            const PartInst& q = plan->parts[i];
            if (q.installed && !q.fastened && q.animDir == 0 && (kindInfo(q.kind).fasten == Fasten::AlignRing || kindInfo(q.kind).fasten == Fasten::AlignTiming)) {
                activateAlign((int)i);
                break;
            }
        }
        if (activeAlign < 0) emit("{\"t\":\"align\",\"on\":false}");
        trayDirty = true;
        return;
    }
    if (cmd == "timingShift" && activeAlign >= 0) {
        PartInst& p = plan->parts[activeAlign];
        if (kindInfo(p.kind).fasten != Fasten::AlignTiming) return;
        p.align = clampf(p.align + (v > 0 ? 1.f : -1.f), -4.f, 4.f);
        int b = plan->spec.vt == Valvetrain::OHV ? 0 : std::max(0, (int)p.bank);
        camErr[b] = p.align * (360.f / plan->chainTeeth);
        audio.trigger(SFX_CLINK, 0.4f, 1.2f);
        emit("{\"t\":\"align\",\"on\":true,\"kind\":\"timing\",\"name\":" + jstr(p.label) + ",\"teeth\":" + jnum(p.align) +
             ",\"light\":" + ((tools & TOOL_TIMING) ? "true" : "false") + "}");
        return;
    }
    if (cmd == "timingSet" && activeAlign >= 0) {
        PartInst& p = plan->parts[activeAlign];
        p.fastened = true;
        p.quality = 1.f - std::min(1.f, std::fabs(p.align) * 0.35f);
        emit("{\"t\":\"alignResult\",\"teeth\":" + jnum(p.align) + "}");
        audio.trigger(SFX_CLUNK, 0.5f, 1.2f);
        activeAlign = -1;
        emit("{\"t\":\"align\",\"on\":false}");
        trayDirty = true;
        return;
    }
    if (cmd == "torqueNext") { if (activeTorque >= 0) { int g = plan->parts[activeTorque].seqGroup; activeTorque = -1; pickNextTorque(g); } return; }
    if (cmd == "run") {
        if (!engineComplete()) { toast("The engine isn't finished: every part must be fitted and tightened.", "warn"); audio.trigger(SFX_ERROR, 0.5f); return; }
        computeHealth();
        mode = Mode::Run;
        xray = false;
        explodeGoal = 0;
        removeMode = false;
        setStandRoll(0);
        ignition = false;
        sim.setup(plan->spec, plan->L);
        computeHealth();
        thetaVis = 0;
        heroCamera(false);
        emit("{\"t\":\"mode\",\"mode\":\"run\"}");
        return;
    }
    if (cmd == "workshop") {
        if (mode == Mode::Run) {
            sim.running = false;
            ignition = false;
            starter = false;
            throttle.store(0);
        }
        mode = buildMode;
        xray = false;
        resetCamera(false);
        emit(std::string("{\"t\":\"mode\",\"mode\":") + (buildMode == Mode::Repair ? "\"repair\"" : "\"build\"") + "}");
        trayDirty = true;
        return;
    }
    if (cmd == "ignition") { ignition = v > 0.5f; if (!ignition) { starter = false; } return; }
    if (cmd == "starter") { starter = v > 0.5f; if (starter) ignition = true; return; }
    if (cmd == "dyno") { if (sim.running) { sim.startDyno(); audio.trigger(SFX_UI, 0.5f); } else toast("Start the engine first.", "warn"); return; }
    if (cmd == "focusCyl") { focusCyl = v < 0 ? (focusCyl + 1) % plan->spec.cylinders : std::min((int)v, plan->spec.cylinders - 1); return; }
    if (cmd == "diag") { diag(arg); return; }
    if (cmd == "finish") { report(); return; }
    if (cmd == "save") { emit("{\"t\":\"save\",\"data\":" + jstr(serialize()) + "}"); return; }
    if (cmd == "info" && v >= 0 && v < plan->parts.size()) { emitInfo((int)v); return; }
    if (cmd == "refresh") { trayDirty = true; return; }
}

}  // namespace ew
