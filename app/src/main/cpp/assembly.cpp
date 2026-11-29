#include "assembly.h"
#include <algorithm>
#include <cstdio>
#include <functional>

namespace ew {

// ---------------------------------------------------------------- kind table
static const KindInfo KINDS[] = {
    {"block", "Engine Block", "Block", "The foundation. Cast bores, water jackets, oil galleries and main bearing saddles carry every other part.", M_IRON, 1200, Fasten::None, false, PS_HEAVY},
    {"main_shell_up", "Main Bearing Shell (Upper)", "Bottom End", "Steel-backed bearing half seated in the block saddle. The upper shell has the oil hole and groove that feed the crank journal.", M_BEARING, 12, Fasten::None, false, PS_BEARING},
    {"crankshaft", "Crankshaft", "Bottom End", "Forged steel shaft turning the pistons' up-and-down motion into rotation. Counterweights balance each throw.", M_STEEL, 650, Fasten::None, false, PS_HEAVY},
    {"main_shell_lo", "Main Bearing Shell (Lower)", "Bottom End", "Lower bearing half seated in the main cap. Plain face, no oil hole.", M_BEARING, 12, Fasten::None, false, PS_BEARING},
    {"main_cap", "Main Bearing Cap", "Bottom End", "Line-bored cap clamping the crank into the block. Caps are numbered and directional: original position only.", M_IRON, 60, Fasten::None, false, PS_HEAVY},
    {"main_bolt", "Main Cap Bolt", "Fasteners", "High-tensile bolt clamping a main cap. Torqued from the centre cap outward so the crank still turns freely.", M_BOLT_BLACK, 8, Fasten::Torque, false, PS_BOLT},
    {"rear_main_seal", "Rear Main Seal", "Seals", "Lip seal keeping oil inside where the crankshaft exits the back of the block.", M_RUBBER, 18, Fasten::None, true, PS_RUBBER},
    {"piston", "Piston", "Pistons & Rods", "Forged-aluminium piston. The crown takes 70+ bar of combustion pressure; three grooves carry the rings.", M_ALU_MACH, 85, Fasten::None, false, PS_SMALL},
    {"conrod", "Connecting Rod", "Pistons & Rods", "Forged I-beam rod. Small end rides the wrist pin, big end wraps the crank pin.", M_STEEL, 120, Fasten::None, false, PS_SMALL},
    {"wrist_pin", "Wrist Pin", "Pistons & Rods", "Hardened hollow pin joining piston and rod. Fully floating: it turns in both.", M_STEEL_POLISH, 15, Fasten::None, false, PS_SLIDE},
    {"circlip", "Wrist Pin Circlip", "Pistons & Rods", "Spring clip locking the wrist pin. A missing clip lets the pin walk out and gouge the cylinder wall.", M_STEEL_POLISH, 2, Fasten::None, true, PS_RING},
    {"ring_oil", "Oil Control Ring", "Pistons & Rods", "Three-piece ring (two rails and an expander) scraping oil off the bore. Goes in the bottom groove first.", M_CHROME, 9, Fasten::AlignRing, true, PS_RING},
    {"ring_second", "Second Compression Ring", "Pistons & Rods", "Taper-faced ring backing up the top ring and wiping oil. Its gap must be staggered from the others.", M_RING, 9, Fasten::AlignRing, true, PS_RING},
    {"ring_top", "Top Compression Ring", "Pistons & Rods", "Moly-faced ring sealing combustion pressure. Line the gaps up and you get blow-by and lost compression.", M_RING, 9, Fasten::AlignRing, true, PS_RING},
    {"piston_insert", "Install Piston into Bore", "Pistons & Rods", "Squeeze the rings with a ring compressor and tap the assembly down the bore with a hammer handle, crank pin at bottom dead centre.", M_STEEL, 0, Fasten::None, false, PS_SLIDE},
    {"rod_shell_up", "Rod Bearing Shell (Upper)", "Pistons & Rods", "Bearing half in the rod big end. A spun rod bearing is the classic deep knock.", M_BEARING, 10, Fasten::None, false, PS_BEARING},
    {"rod_shell_lo", "Rod Bearing Shell (Lower)", "Pistons & Rods", "Bearing half seated in the rod cap.", M_BEARING, 10, Fasten::None, false, PS_BEARING},
    {"rod_cap", "Connecting Rod Cap", "Pistons & Rods", "Fracture-split cap bolted around the crank pin. Only its own rod fits it.", M_STEEL, 30, Fasten::None, false, PS_SMALL},
    {"rod_bolt", "Rod Bolt", "Fasteners", "Torque-to-yield bolt holding the rod cap. Under-torqued rod bolts are how engines throw rods.", M_BOLT_BLACK, 9, Fasten::Torque, true, PS_BOLT},
    {"oil_pump", "Oil Pump", "Lubrication", "Crank-driven gerotor pump pushing oil through the galleries at 3-5 bar.", M_ALU_CAST, 140, Fasten::None, false, PS_HEAVY},
    {"oil_pump_bolt", "Oil Pump Bolt", "Fasteners", "Flange bolt securing the oil pump housing.", M_BOLT_ZINC, 2, Fasten::Snug, false, PS_BOLT},
    {"pickup", "Oil Pickup Tube", "Lubrication", "Tube and mesh screen drawing oil from the bottom of the sump.", M_STEEL, 35, Fasten::None, false, PS_SMALL},
    {"pan_gasket", "Oil Pan Gasket", "Seals", "Rubber gasket sealing the sump to the block rail.", M_RUBBER, 22, Fasten::None, true, PS_GASKET},
    {"oil_pan", "Oil Pan (Sump)", "Lubrication", "Reservoir for the engine oil. Baffles stop oil sloshing away from the pickup.", M_ALU_CAST, 120, Fasten::None, false, PS_HEAVY},
    {"pan_bolt", "Oil Pan Bolt", "Fasteners", "M6 flange bolt. Snug only: overtightening crushes the gasket.", M_BOLT_ZINC, 1, Fasten::Snug, false, PS_BOLT},
    {"drain_washer", "Drain Plug Crush Washer", "Seals", "Soft copper washer that crushes to seal the drain plug. Always replace it.", M_COPPER, 1, Fasten::None, true, PS_SMALL},
    {"drain_plug", "Oil Drain Plug", "Lubrication", "Magnetic drain plug. The fuzz on the magnet tells a story.", M_BOLT_ZINC, 6, Fasten::Snug, false, PS_BOLT},
    {"dipstick", "Dipstick & Tube", "Lubrication", "Checks oil level. Milky oil on the stick means coolant is getting in.", M_STEEL, 12, Fasten::None, false, PS_SMALL},
    {"oil_filter", "Oil Filter", "Lubrication", "Full-flow spin-on filter. Hand-tight plus three quarters of a turn.", M_FILTER, 14, Fasten::Snug, true, PS_PLASTIC},
    {"head_gasket", "Head Gasket (MLS)", "Seals", "Multi-layer steel gasket sealing combustion, coolant and oil between head and block. One use only.", M_MLS, 75, Fasten::None, true, PS_GASKET},
    {"cylinder_head", "Cylinder Head", "Cylinder Head", "Aluminium head with combustion chambers, ports, valve guides and cam journals.", M_ALU_CAST, 900, Fasten::None, false, PS_HEAVY},
    {"valve_intake", "Intake Valve", "Valvetrain", "Large poppet valve letting the air-fuel charge into the cylinder.", M_STEEL_POLISH, 18, Fasten::None, false, PS_SLIDE},
    {"valve_exhaust", "Exhaust Valve", "Valvetrain", "Heat-resistant valve releasing burnt gas at up to 850 C.", M_STEEL, 22, Fasten::None, false, PS_SLIDE},
    {"valve_spring", "Valve Spring", "Valvetrain", "Snaps the valve shut and keeps the follower on the lobe. Weak springs cause valve float near redline.", M_SPRING, 8, Fasten::None, false, PS_SPRING},
    {"retainer", "Spring Retainer", "Valvetrain", "Cap holding the compressed spring on the valve stem.", M_STEEL, 4, Fasten::None, false, PS_SMALL},
    {"keepers", "Valve Keepers", "Valvetrain", "Tiny split collets locking the retainer to the valve-stem groove.", M_STEEL_POLISH, 2, Fasten::None, false, PS_SMALL},
    {"bucket", "Bucket Tappet", "Valvetrain", "Hardened cup between cam lobe and valve. Shim thickness sets the valve clearance.", M_STEEL_POLISH, 9, Fasten::None, false, PS_SMALL},
    {"head_install", "Set Head on Block", "Cylinder Head", "Lower the assembled head straight down onto the dowels and a new gasket.", M_ALU_CAST, 0, Fasten::None, false, PS_HEAVY},
    {"head_bolt", "Head Bolt (TTY)", "Fasteners", "Torque-to-yield bolt. Spiral sequence from the centre out, in two stages. Never reuse.", M_BOLT_BLACK, 7, Fasten::Torque, true, PS_BOLT},
    {"cam_intake", "Intake Camshaft", "Valvetrain", "Ground lobes open the intake valves. Lobe shape sets lift, duration and the engine's character.", M_STEEL_POLISH, 260, Fasten::None, false, PS_HEAVY},
    {"cam_exhaust", "Exhaust Camshaft", "Valvetrain", "Opens the exhaust valves 40-50 degrees before bottom dead centre to blow the cylinder down.", M_STEEL_POLISH, 260, Fasten::None, false, PS_HEAVY},
    {"cam_cap", "Camshaft Bearing Cap", "Valvetrain", "Line-bored cap clamping a cam journal. Numbered and directional.", M_ALU_CAST, 25, Fasten::None, false, PS_SMALL},
    {"cam_cap_bolt", "Cam Cap Bolt", "Fasteners", "Tightened in small steps so the cam is pulled down evenly.", M_BOLT_ZINC, 2, Fasten::Snug, false, PS_BOLT},
    {"camshaft", "Camshaft (In-Block)", "Valvetrain", "A single cam in the vee of the block works every valve through lifters and pushrods.", M_STEEL_POLISH, 320, Fasten::None, false, PS_SLIDE},
    {"lifter", "Hydraulic Roller Lifter", "Valvetrain", "Roller follower riding the cam that pumps up with oil to take up valve lash.", M_STEEL_POLISH, 14, Fasten::None, false, PS_SMALL},
    {"pushrod", "Pushrod", "Valvetrain", "Hollow steel tube carrying cam motion up to the rocker.", M_STEEL, 8, Fasten::None, false, PS_SLIDE},
    {"rocker", "Rocker Arm", "Valvetrain", "Lever multiplying pushrod motion to open the valve.", M_STEEL, 22, Fasten::None, false, PS_SMALL},
    {"rocker_bolt", "Rocker Pivot Bolt", "Fasteners", "Holds the rocker on its pivot.", M_BOLT_BLACK, 3, Fasten::Snug, false, PS_BOLT},
    {"crank_sprocket", "Crank Sprocket", "Timing", "Drives the timing chain. Half the teeth of a cam sprocket: cams turn at half crank speed.", M_STEEL, 30, Fasten::None, false, PS_SMALL},
    {"cam_sprocket", "Cam Sprocket", "Timing", "Its timing mark must line up with the reference mark at TDC.", M_STEEL, 45, Fasten::None, false, PS_SMALL},
    {"cam_sprocket_bolt", "Cam Sprocket Bolt", "Fasteners", "Clamps the sprocket to the cam nose. Hold the cam on its flats while torquing.", M_BOLT_BLACK, 5, Fasten::Torque, true, PS_BOLT},
    {"timing_chain", "Timing Chain", "Timing", "Roller chain keeping cams and crank in sync. One tooth off costs power; three off and valves hit pistons.", M_STEEL, 90, Fasten::AlignTiming, false, PS_SMALL},
    {"tensioner", "Chain Tensioner", "Timing", "Oil-fed plunger keeping tension on the slack side of the chain.", M_ALU_CAST, 55, Fasten::None, false, PS_SMALL},
    {"tensioner_bolt", "Tensioner Bolt", "Fasteners", "Secures the chain tensioner.", M_BOLT_ZINC, 2, Fasten::Snug, false, PS_BOLT},
    {"chain_guide", "Chain Guide", "Timing", "Nylon-faced rail on the tight side of the chain.", M_PLASTIC, 30, Fasten::None, false, PS_PLASTIC},
    {"timing_cover_gasket", "Timing Cover Gasket", "Seals", "Seals the timing cover to the block and head.", M_FIBER, 15, Fasten::None, true, PS_GASKET},
    {"timing_cover", "Timing Cover", "Timing", "Encloses the chain drive and carries the front crank seal.", M_ALU_CAST, 160, Fasten::None, false, PS_HEAVY},
    {"timing_cover_bolt", "Timing Cover Bolt", "Fasteners", "M6 flange bolt around the timing cover.", M_BOLT_ZINC, 1, Fasten::Snug, false, PS_BOLT},
    {"front_seal", "Front Crank Seal", "Seals", "Lip seal around the crank snout.", M_RUBBER, 12, Fasten::None, true, PS_RUBBER},
    {"crank_pulley", "Harmonic Balancer", "Accessories", "Pulley with a rubber-bonded inertia ring that damps crankshaft torsional vibration.", M_IRON, 110, Fasten::None, false, PS_HEAVY},
    {"pulley_bolt", "Crank Pulley Bolt", "Fasteners", "The highest torque on the engine. Lock the flywheel to tighten it.", M_BOLT_BLACK, 12, Fasten::Torque, true, PS_BOLT},
    {"flywheel", "Flywheel", "Bottom End", "Heavy disc storing energy between power strokes. Its ring gear meshes with the starter.", M_STEEL, 230, Fasten::None, false, PS_HEAVY},
    {"flywheel_bolt", "Flywheel Bolt", "Fasteners", "Torqued in a star pattern with thread locker. Single use.", M_BOLT_BLACK, 6, Fasten::Torque, true, PS_BOLT},
    {"vc_gasket", "Valve Cover Gasket", "Seals", "Moulded rubber gasket sealing the valve cover.", M_RUBBER, 20, Fasten::None, true, PS_RUBBER},
    {"valve_cover", "Valve Cover", "Cylinder Head", "Keeps oil in and dirt out of the valvetrain.", M_PAINT_COVER, 120, Fasten::None, false, PS_HEAVY},
    {"vc_bolt", "Valve Cover Bolt", "Fasteners", "Shouldered bolt with a rubber grommet.", M_BOLT_ZINC, 1, Fasten::Snug, false, PS_BOLT},
    {"spark_plug", "Spark Plug", "Ignition", "Fires a 40 kV spark across a 0.8 mm gap to light the mixture. Torque to 25 Nm.", M_CERAMIC, 9, Fasten::Torque, false, PS_SMALL},
    {"coil", "Ignition Coil", "Ignition", "Steps 12 V up to tens of kilovolts. One per cylinder, fired by the ECU.", M_PLASTIC, 55, Fasten::None, false, PS_PLASTIC},
    {"glow_plug", "Glow Plug", "Ignition", "Pre-heats the chamber for cold starts. Diesels have no spark: compression heat ignites the fuel.", M_STEEL, 18, Fasten::Snug, false, PS_SMALL},
    {"injector", "Fuel Injector", "Fuel", "Solenoid valve spraying atomised fuel in precise millisecond pulses.", M_STEEL, 70, Fasten::None, false, PS_SMALL},
    {"fuel_rail", "Fuel Rail", "Fuel", "Pressurised manifold feeding every injector.", M_ALU_MACH, 60, Fasten::None, false, PS_SMALL},
    {"fuel_rail_bolt", "Fuel Rail Bolt", "Fasteners", "Holds the fuel rail and seats the injector O-rings.", M_BOLT_ZINC, 2, Fasten::Snug, false, PS_BOLT},
    {"exhaust_gasket", "Exhaust Manifold Gasket", "Seals", "Graphite-steel gasket surviving red-hot exhaust gas.", M_MLS, 25, Fasten::None, true, PS_GASKET},
    {"exhaust_manifold", "Exhaust Header", "Exhaust", "Tuned primaries collect the exhaust pulses; their lengths shape both power and sound.", M_EXHAUST, 280, Fasten::None, false, PS_HEAVY},
    {"exhaust_nut", "Exhaust Stud Nut", "Fasteners", "Copper-plated locking nut.", M_COPPER, 2, Fasten::Snug, false, PS_BOLT},
    {"turbocharger", "Turbocharger", "Intake", "Exhaust spins a turbine past 150,000 rpm, driving a compressor that forces extra air in.", M_EXHAUST, 900, Fasten::None, false, PS_HEAVY},
    {"intake_gasket", "Intake Manifold Gasket", "Seals", "Seals each runner to its intake port.", M_FIBER, 18, Fasten::None, true, PS_GASKET},
    {"intake_manifold", "Intake Manifold", "Intake", "Plenum and runners distributing air to each cylinder. Runner length tunes the torque curve.", M_ALU_CAST, 240, Fasten::None, false, PS_HEAVY},
    {"intake_bolt", "Intake Manifold Bolt", "Fasteners", "Tightened from the centre outward.", M_BOLT_ZINC, 2, Fasten::Snug, false, PS_BOLT},
    {"throttle_body", "Throttle Body", "Intake", "Butterfly valve metering airflow: your right foot.", M_ALU_MACH, 150, Fasten::None, false, PS_SMALL},
    {"wp_gasket", "Water Pump Gasket", "Seals", "Seals the coolant pump to the front cover.", M_FIBER, 8, Fasten::None, true, PS_GASKET},
    {"water_pump", "Water Pump", "Cooling", "Impeller circulating coolant through the block, head and radiator.", M_ALU_CAST, 120, Fasten::None, false, PS_HEAVY},
    {"wp_bolt", "Water Pump Bolt", "Fasteners", "Secures the water pump.", M_BOLT_ZINC, 1, Fasten::Snug, false, PS_BOLT},
    {"wp_pulley", "Water Pump Pulley", "Cooling", "Belt-driven pulley spinning the pump impeller.", M_STEEL, 25, Fasten::None, false, PS_SMALL},
    {"thermostat", "Thermostat Housing", "Cooling", "Wax-pellet valve opening near 90 C to send coolant to the radiator.", M_ALU_CAST, 35, Fasten::Snug, false, PS_SMALL},
    {"alternator", "Alternator", "Accessories", "Belt-driven generator charging the battery and powering the electrics.", M_ALU_CAST, 220, Fasten::None, false, PS_HEAVY},
    {"accessory_belt", "Serpentine Belt", "Accessories", "Ribbed belt driving the water pump and alternator from the crank pulley.", M_RUBBER, 30, Fasten::None, false, PS_RUBBER},
    {"starter", "Starter Motor", "Accessories", "High-torque DC motor cranking the engine through the flywheel ring gear.", M_STEEL, 180, Fasten::None, false, PS_HEAVY},
    {"starter_bolt", "Starter Bolt", "Fasteners", "Holds the starter against the bellhousing.", M_BOLT_BLACK, 3, Fasten::Snug, false, PS_BOLT},
};
static_assert(sizeof(KINDS) / sizeof(KINDS[0]) == PK_COUNT, "kind table mismatch");

const KindInfo& kindInfo(int k) { return KINDS[std::max(0, std::min(k, (int)PK_COUNT - 1))]; }

int Plan::findMesh(const std::string& key) const {
    for (size_t i = 0; i < meshKeys.size(); ++i)
        if (meshKeys[i] == key) return (int)i;
    return -1;
}

// ---------------------------------------------------------------- helpers
static mat4 axisX() { return rotZ(-PI * 0.5f); }                         // local +Y -> engine +X
static mat4 yzPlate() { return basis({0, 0, 1}, {1, 0, 0}, {0, 1, 0}, {0, 0, 0}); }  // local XZ -> engine (z,y), local Y -> x
static mat4 sidePlate(float s) { return basis({1, 0, 0}, {0, 0, s}, {0, -s, 0}, {0, 0, 0}); }  // local XZ -> (x, -s*y)

static Pose axisPose(const vec3& pos, const vec3& axis) {
    vec3 ey = normalize(axis);
    vec3 ref = std::fabs(ey.x) < 0.9f ? vec3(1, 0, 0) : vec3(0, 0, 1);
    vec3 ez = normalize(cross(ref, ey));
    vec3 ex = cross(ey, ez);
    return Pose::fromMatrix(basis(ex, ey, ez, pos));
}
static Pose matPose(const mat4& m) { return Pose::fromMatrix(m); }

static void boltGeom(MeshBuilder& m, float af, float hh, float rs, float len, bool washer = true) {
    m.hexPrism(af, washer ? hh * 0.22f : 0.f, hh, hh * 0.12f);
    if (washer) m.cylinder(af * 0.62f, 0.f, hh * 0.22f, 20, true, true);
    float smooth = len * 0.35f;
    m.cylinder(rs, -smooth, 0.f, 12, false, false);
    m.threaded(rs, rs * 0.13f, rs * 0.32f, -len, -smooth, 12);
}

static std::vector<vec3> catmull(const std::vector<vec3>& p, int sub) {
    std::vector<vec3> o;
    int n = (int)p.size();
    for (int i = 0; i + 1 < n; ++i) {
        vec3 p0 = p[std::max(0, i - 1)], p1 = p[i], p2 = p[i + 1], p3 = p[std::min(n - 1, i + 2)];
        for (int k = 0; k < sub; ++k) {
            float t = (float)k / sub, t2 = t * t, t3 = t2 * t;
            vec3 q = (p1 * 2.f + (p2 - p0) * t + (p0 * 2.f - p1 * 5.f + p2 * 4.f - p3) * t2 + (p1 * 3.f - p0 - p2 * 3.f + p3) * t3) * 0.5f;
            o.push_back(q);
        }
    }
    o.push_back(p.back());
    return o;
}

// ---------------------------------------------------------------- builder
struct Builder {
    Plan& P;
    EngineLayout& L;
    const EngineSpec& S;
    float B;
    int nb, cpb, n;
    bool dohc, diesel, turbo, vee;
    float exS[2], inS[2];
    float bx0[2], bx1[2];
    float tau;  // valve tilt (rad)
    float sSpring0, sSpring1, sStemTop, sBucket0, sBucket1, sCam;
    float Wc, Wrail, wallT, deckT;
    float xs[2];  // chain planes
    float coverFront;

    explicit Builder(Plan& p) : P(p), L(p.L), S(p.spec) {}

    int mesh(const std::string& key, const std::function<void(MeshBuilder&)>& fn) {
        int f = P.findMesh(key);
        if (f >= 0) return f;
        MeshData md;
        MeshBuilder mb(md);
        fn(mb);
        md.computeBounds();
        P.meshes.push_back(std::move(md));
        P.meshKeys.push_back(key);
        return (int)P.meshes.size() - 1;
    }

    int add(int kind, const std::string& label, uint8_t parent, int pid, const Pose& pose, int meshId,
            std::vector<int> req = {}) {
        PartInst pi;
        pi.kind = (uint16_t)kind;
        pi.label = label;
        pi.parent = parent;
        pi.pid = (int16_t)pid;
        pi.pose = pose;
        pi.mesh = meshId;
        pi.mat = kindInfo(kind).mat;
        pi.req = std::move(req);
        const KindInfo& ki = kindInfo(kind);
        pi.installDist = 0.12f;
        if (ki.fasten == Fasten::Snug || ki.fasten == Fasten::Torque) pi.spin = 5.f;
        P.parts.push_back(pi);
        return (int)P.parts.size() - 1;
    }
    PartInst& part(int i) { return P.parts[i]; }

    std::string bankName(int b) const {
        if (nb < 2) return "";
        return b == 0 ? " (Bank A)" : " (Bank B)";
    }
    std::string cylName(int c) const { char buf[32]; std::snprintf(buf, sizeof buf, " - Cyl %d", L.cyl[c].number); return buf; }
    static std::string num(const char* base, int k) { char buf[96]; std::snprintf(buf, sizeof buf, "%s #%d", base, k); return buf; }

    vec3 bankToEngine(int b, const vec3& p) const { return L.banks[b].frame.point(p); }
    vec3 bankDir(int b, const vec3& d) const { return L.banks[b].frame.dir(d); }

    void setup() {
        B = L.B;
        nb = (int)L.banks.size();
        cpb = L.cylPerBank;
        n = S.cylinders;
        dohc = S.vt == Valvetrain::DOHC;
        diesel = S.fuel == Fuel::Diesel;
        turbo = S.boostBar > 0.01f;
        vee = S.layout == Layout::Vee || S.layout == Layout::Boxer;
        for (int b = 0; b < nb; ++b) {
            float be = L.banks[b].betaDeg;
            exS[b] = nb == 2 ? (be > 0 ? 1.f : -1.f) : 1.f;
            inS[b] = -exS[b];
            bx0[b] = 1e9f; bx1[b] = -1e9f;
            for (int ci : L.banks[b].cyls) {
                bx0[b] = std::min(bx0[b], L.cyl[ci].x - L.pitch * 0.5f);
                bx1[b] = std::max(bx1[b], L.cyl[ci].x + L.pitch * 0.5f);
            }
        }
        tau = dohc ? 18.f * DEG : 0.f;
        P.yH0 = L.deck + L.gasketT;
        sSpring0 = (0.58f * L.headH) / std::cos(tau) + 0.002f;
        sSpring1 = sSpring0 + 0.36f * B;
        sStemTop = sSpring1 + 0.04f * B;
        sBucket0 = sSpring1 - 0.07f * B;
        sBucket1 = sStemTop + 0.02f * B;
        sCam = sBucket1 + L.camR + 0.001f;
        wallT = 0.07f * B;
        deckT = 0.12f * B;
        Wc = 2.f * (L.r + 0.34f * B);
        Wrail = S.layout == Layout::Inline || S.layout == Layout::Single ? L.blockW : (S.layout == Layout::Boxer ? 2.f * (L.r + 0.34f * B) : Wc);
        xs[0] = L.xFront + 0.09f * B;
        xs[1] = L.xFront + 0.21f * B;
        coverFront = L.xFront + (nb == 2 && dohc ? 0.34f : 0.26f) * B;
    }

    // ------------------------------------------------------------ block
    void buildBlockMesh(MeshBuilder& m) {
        float W = L.blockW;
        bool inl = S.layout == Layout::Inline || S.layout == Layout::Single;
        float linerBot = L.deck - (L.S + L.CH + 0.45f * B);
        for (int b = 0; b < nb; ++b) {
            mat4 F = L.banks[b].frame;
            const auto& cyls = L.banks[b].cyls;
            for (size_t k = 0; k < cyls.size(); ++k) {
                const CylLayout& c = L.cyl[cyls[k]];
                int mask = 4 | 8;
                if (c.pos == 0) mask |= 2;
                if (c.pos == cpb - 1) mask |= 1;
                m.setXf(F);
                m.plateWithHole(c.x - L.pitch * 0.5f, c.x + L.pitch * 0.5f, -W * 0.5f, W * 0.5f, c.x, 0.f, B * 0.5f, 0, TAU,
                                L.deck - deckT, L.deck, 40, mask);
                m.setXf(F * translate({c.x, 0, 0}));
                m.tube(B * 0.5f + 0.05f * B, B * 0.5f, linerBot, L.deck - deckT, 40);
            }
            // deck end strips
            m.setXf(F);
            if (L.xFront - bx1[b] > 0.001f)
                m.box({(L.xFront + bx1[b]) * 0.5f, L.deck - deckT * 0.5f, 0}, {(L.xFront - bx1[b]) * 0.5f, deckT * 0.5f, W * 0.5f});
            if (bx0[b] - L.xRear > 0.001f)
                m.box({(L.xRear + bx0[b]) * 0.5f, L.deck - deckT * 0.5f, 0}, {(bx0[b] - L.xRear) * 0.5f, deckT * 0.5f, W * 0.5f});
            float top = L.deck - deckT;
            float xm = (L.xFront + L.xRear) * 0.5f, xh = (L.xFront - L.xRear) * 0.5f;
            if (S.finned) {
                // air-cooled barrel with fins
                std::vector<vec2> prof;
                float y = linerBot + 0.05f * B;
                float ri = B * 0.5f + 0.05f * B, ro = B * 0.5f + 0.36f * B, ft = 0.028f * B, gap = 0.065f * B;
                prof.push_back({ri, y});
                while (y + ft < top - 0.01f * B) {
                    prof.push_back({ro, y});
                    prof.push_back({ro, y + ft});
                    prof.push_back({ri + 0.02f * B, y + ft});
                    prof.push_back({ri + 0.02f * B, y + ft + gap});
                    y += ft + gap;
                }
                prof.push_back({ri, top});
                m.setXf(F * translate({L.cyl[cyls[0]].x, 0, 0}));
                m.lathe(prof, 40, 0, TAU, 20.f);
                // square-ish fins on deck corners for visual mass
                m.setXf(F);
                continue;
            }
            float tOuter = inl ? L.railY : (S.layout == Layout::Boxer ? L.r + 0.30f * B : 0.25f * B);
            float tValley = inl ? L.railY : (S.layout == Layout::Boxer ? L.r + 0.30f * B : L.camBlockY * 0.55f);
            for (int side = -1; side <= 1; side += 2) {
                bool outer = !inl && (side == (int)exS[b]);
                float tb = inl ? L.railY : (outer ? tOuter : tValley);
                if (S.layout == Layout::Boxer) tb = L.r + 0.30f * B;
                m.roundedBox({xm, (tb + top) * 0.5f, side * (W * 0.5f - wallT * 0.5f)}, {xh, (top - tb) * 0.5f, wallT * 0.5f}, 0.006f, 2);
                // stiffening ribs at each bulkhead
                for (float mx : L.mainX) {
                    float xx = std::max(L.xRear + 0.02f, std::min(L.xFront - 0.02f, mx));
                    m.roundedBox({xx, (tb + top) * 0.5f, side * (W * 0.5f + 0.006f)}, {0.012f, (top - tb) * 0.46f, 0.008f}, 0.004f, 1);
                }
                // core plugs
                if (inl || outer) {
                    for (int ci : cyls) {
                        m.setXf(F * translate({L.cyl[ci].x, top - 0.45f * B, side * (W * 0.5f)}) * rotX(PI * 0.5f * side));
                        m.cylinder(0.11f * B, 0.f, 0.012f, 18, false, true);
                    }
                    m.setXf(F);
                }
            }
            // bank end walls (front/rear)
            float tb = inl ? L.railY : tValley;
            if (!inl) {
                m.box({L.xFront - wallT * 0.5f, (tb + top) * 0.5f, 0}, {wallT * 0.5f, (top - tb) * 0.5f, W * 0.5f});
                m.box({L.xRear + wallT * 0.5f, (tb + top) * 0.5f, 0}, {wallT * 0.5f, (top - tb) * 0.5f, W * 0.5f});
            }
        }
        float W2 = inl ? L.blockW * 0.5f : Wc * 0.5f;
        if (S.layout == Layout::Boxer) W2 = L.r + 0.34f * B;
        float yCaseTop = inl ? L.deck - deckT : (S.layout == Layout::Boxer ? L.blockW * 0.5f : 0.45f * B);
        if (S.finned) {
            // split crankcase of a single
            m.resetXf();
            m.roundedBox({0, (L.railY + 0.52f * B) * 0.5f, 0}, {L.pitch * 0.5f + 0.1f * B, (0.52f * B - L.railY) * 0.5f, L.r + 0.48f * B}, 0.05f * B, 3);
            m.setXf(L.banks[0].frame);
            m.roundedBox({0, (0.4f * B + (L.deck - deckT)) * 0.5f - 0.1f * B, 0}, {L.pitch * 0.42f, 0.15f * B, B * 0.62f}, 0.03f * B, 2);
            yCaseTop = 0.52f * B;
            W2 = L.r + 0.48f * B;
        }
        // crankcase end plates with crank hole
        for (int e = 0; e < 2; ++e) {
            float xx = e == 0 ? L.xFront - wallT * 0.5f : L.xRear + wallT * 0.5f;
            if (S.finned) xx = e == 0 ? L.pitch * 0.5f + 0.1f * B - 0.01f : -(L.pitch * 0.5f + 0.1f * B) + 0.01f;
            m.setXf(translate({xx, 0, 0}) * yzPlate());
            m.plateWithHole(-W2, W2, L.railY, yCaseTop, 0.f, 0.f, L.Rm + 0.006f, 0, TAU, -wallT * 0.5f, wallT * 0.5f, 32, 15);
        }
        if (!inl && !S.finned) {
            m.resetXf();
            if (S.layout == Layout::Vee) {
                // skirt walls up to the bank walls
                for (int b = 0; b < nb; ++b) {
                    const BankLayout& bk = L.banks[b];
                    vec3 pb = bk.u * (0.25f * B) + bk.w * (exS[b] * L.blockW * 0.5f);
                    float zs = pb.z;
                    float sg = zs > 0 ? 1.f : -1.f;
                    m.roundedBox({(L.xFront + L.xRear) * 0.5f, (L.railY + pb.y + 0.02f) * 0.5f, zs - sg * wallT * 0.5f},
                                 {(L.xFront - L.xRear) * 0.5f, (pb.y + 0.02f - L.railY) * 0.5f, wallT * 0.5f}, 0.006f, 2);
                }
                // valley cover
                float yV = L.camBlockY + 0.33f * B;
                float zMax = 0;
                const BankLayout& bk = L.banks[0];
                float sb = std::sin(std::fabs(bk.betaDeg) * DEG), cb = std::cos(bk.betaDeg * DEG);
                float t = (yV - sb * L.blockW * 0.5f) / std::max(0.2f, cb);
                zMax = std::max(0.02f, sb * t - cb * L.blockW * 0.5f);
                m.box({(L.xFront + L.xRear) * 0.5f, yV, 0}, {(L.xFront - L.xRear) * 0.5f - 0.002f, 0.04f * B, zMax + 0.01f});
            } else {
                // boxer centre case top
                m.box({(L.xFront + L.xRear) * 0.5f, L.blockW * 0.5f - wallT * 0.5f, 0}, {(L.xFront - L.xRear) * 0.5f, wallT * 0.5f, L.r + 0.32f * B});
                for (int sd = -1; sd <= 1; sd += 2)
                    m.box({(L.xFront + L.xRear) * 0.5f, 0, sd * (L.r + 0.32f * B)}, {(L.xFront - L.xRear) * 0.5f, L.blockW * 0.5f, 0.01f});
            }
        }
        // bulkheads with main saddles
        float yBulk = inl ? (S.finned ? 0.45f * B : L.deck - (L.S + L.CH + 0.45f * B)) : (S.layout == Layout::Boxer ? L.blockW * 0.5f - wallT : 0.45f * B);
        for (size_t k = 0; k < L.mainX.size(); ++k) {
            m.setXf(translate({L.mainX[k], 0, 0}) * yzPlate());
            m.plateWithHole(-W2 + 0.002f, W2 - 0.002f, 0.f, yBulk, 0.f, 0.f, L.Rm + 0.0022f, 0, PI, -L.wMain * 0.5f, L.wMain * 0.5f, 24, 15);
        }
        // pan rail flange
        m.resetXf();
        float rw = Wrail * 0.5f;
        if (S.finned) rw = L.r + 0.48f * B;
        float fx0 = S.finned ? -(L.pitch * 0.5f + 0.1f * B) : L.xRear, fx1 = S.finned ? (L.pitch * 0.5f + 0.1f * B) : L.xFront;
        m.rectFrame(fx0 - 0.03f * B, fx1 + 0.03f * B, -rw - 0.05f * B, rw + 0.05f * B, fx0 + wallT, fx1 - wallT, -rw + wallT, rw - wallT,
                    L.railY, L.railY + 0.06f * B);
        // oil filter boss
        vec3 fp = filterPos();
        m.setXf(translate(fp) * rotX(PI * 0.5f));
        m.cylinder(0.3f * B, -0.12f * B, 0.f, 24, false, true);
        m.resetXf();
    }

    vec3 filterPos() const {
        float z = (S.layout == Layout::Inline || S.layout == Layout::Single) ? L.blockW * 0.5f + 0.012f : Wrail * 0.5f + 0.012f;
        if (S.finned) z = L.r + 0.48f * B + 0.01f;
        if (S.layout == Layout::Boxer) z = L.r + 0.34f * B + 0.012f;
        float x = S.finned ? 0.f : (L.xFront + L.xRear) * 0.5f + L.pitch * 0.3f;
        return {x, L.railY + 0.42f * B, -z};
    }

    // ------------------------------------------------------------ crank
    void buildCrankMesh(MeshBuilder& m) {
        float Rcw = L.r + 0.22f * B;
        float wt = 0.17f * B;
        std::vector<float> pinMin(cpb), pinMax(cpb);
        for (int p = 0; p < cpb; ++p) {
            float mn = 1e9f, mx = -1e9f;
            for (const CylLayout& c : L.cyl)
                if (c.pos == p) { mn = std::min(mn, c.x - L.wRod * 0.52f); mx = std::max(mx, c.x + L.wRod * 0.52f); }
            pinMin[p] = mn; pinMax[p] = mx;
        }
        // main journals
        for (int k = 0; k <= cpb; ++k) {
            float front = k > 0 ? pinMin[k - 1] - wt : L.mainX[0] + L.wMain * 0.6f;
            float rear = k < cpb ? pinMax[k] + wt : L.mainX[cpb] - L.wMain * 0.6f;
            m.setXf(translate({0, 0, 0}) * axisX());
            m.cylinder(L.Rm, rear, front, 28, k == cpb, k == 0);
        }
        // throws
        for (int p = 0; p < cpb; ++p) {
            std::vector<const CylLayout*> cs;
            for (const CylLayout& c : L.cyl) if (c.pos == p) cs.push_back(&c);
            std::sort(cs.begin(), cs.end(), [](const CylLayout* a, const CylLayout* b) { return a->x > b->x; });
            bool split = cs.size() == 2 && std::fabs(wrapDeg360(cs[0]->alphaDeg - cs[1]->alphaDeg + 180.f) - 180.f) > 1.f;
            for (size_t i = 0; i < cs.size(); ++i) {
                float a = cs[i]->alphaDeg * DEG;
                vec3 pc(0, L.r * std::cos(a), L.r * std::sin(a));
                float hw = L.wRod * 0.52f;
                if (split) hw -= 0.025f * B;
                m.setXf(translate(pc) * axisX());
                m.cylinder(L.Rp, cs[i]->x - hw, cs[i]->x + hw, 24, false, false);
            }
            if (split) {
                m.setXf(yzPlate());
                std::vector<vec3> circ;
                for (auto* c : cs) { float a = c->alphaDeg * DEG; circ.push_back({L.r * std::sin(a), L.r * std::cos(a), L.Rp * 1.15f}); }
                float xm = (cs[0]->x + cs[1]->x) * 0.5f;
                m.extrudeConvex(circlesHull(circ, 20), xm - 0.025f * B, xm + 0.025f * B);
            }
            // webs: front web connects to front-most pin, rear web to rear-most pin
            for (int e = 0; e < 2; ++e) {
                const CylLayout* c = e == 0 ? cs.front() : cs.back();
                float a = c->alphaDeg * DEG;
                float x0 = e == 0 ? pinMax[p] : pinMin[p] - wt, x1 = e == 0 ? pinMax[p] + wt : pinMin[p];
                m.setXf(yzPlate());
                std::vector<vec3> circ = {{0, 0, L.Rm * 1.12f}, {L.r * std::sin(a), L.r * std::cos(a), L.Rp * 1.22f}};
                m.extrudeConvex(circlesHull(circ, 24), x0, x1);
                // counterweight sector opposite the pin
                std::vector<vec2> sec;
                sec.push_back({0, 0});
                float ca = a + PI;
                for (int i = 0; i <= 14; ++i) {
                    float ang = ca - 68.f * DEG + (136.f * DEG) * i / 14.f;
                    sec.push_back({Rcw * std::sin(ang), Rcw * std::cos(ang)});
                }
                m.extrudeConvex(sec, x0 + 0.004f, x1 - 0.004f);
            }
        }
        // snout and rear flange
        m.setXf(axisX());
        m.cylinder(0.21f * B, L.mainX[0], L.xFront + 0.62f * B, 24, false, true);
        m.cylinder(L.Rm * 0.95f, L.xRear - 0.06f * B, L.mainX[cpb] - L.wMain * 0.5f, 24, false, false);
        m.cylinder(0.58f * B, L.xRear - 0.12f * B, L.xRear - 0.05f * B, 32, true, true);
        m.resetXf();
    }

    // ------------------------------------------------------------ piston
    void buildPistonMesh(MeshBuilder& m) {
        float R = B * 0.5f - 0.0004f, CH = L.CH;
        float g[3] = {CH - 0.075f * B, CH - 0.14f * B, CH - 0.23f * B};
        float w[3] = {0.011f * B, 0.012f * B, 0.022f * B};
        float gd = 0.04f * B, ys = -0.42f * B, st = 0.035f * B, yu = CH - 0.30f * B, dd = 0.02f * B;
        std::vector<vec2> pr = {{0, yu}, {R - st, yu}, {R - st, ys}, {R, ys}};
        for (int i = 2; i >= 0; --i) {
            pr.push_back({R, g[i] - w[i]});
            pr.push_back({R - gd, g[i] - w[i]});
            pr.push_back({R - gd, g[i] + w[i]});
            pr.push_back({R, g[i] + w[i]});
        }
        pr.push_back({R, CH - 0.006f});
        pr.push_back({R - 0.006f, CH});
        pr.push_back({R * 0.42f, CH});
        pr.push_back({R * 0.30f, CH - dd * 0.75f});
        pr.push_back({0, CH - dd});
        m.lathe(pr, 40, 0, TAU, 25.f);
        // pin bosses
        m.setXf(axisX());
        m.tube(0.17f * B, 0.12f * B, -R + st * 0.6f, -R + 0.17f * B, 20);
        m.tube(0.17f * B, 0.12f * B, R - 0.17f * B, R - st * 0.6f, 20);
        m.resetXf();
    }

    void buildRodMesh(MeshBuilder& m, bool cap) {
        float wr = L.wRod * 0.96f, ws = std::min(wr, 0.22f * B);
        float Rb = L.Rp + 0.0022f, Ro = L.Rp + 0.15f * B;
        float zb = L.Rp + 0.1f * B;
        if (!cap) {
            m.setXf(translate({0, L.Lr, 0}) * axisX());
            m.tube(0.19f * B, 0.12f * B, -ws * 0.5f, ws * 0.5f, 24);
            m.setXf(axisX());
            m.tube(Ro, Rb, -wr * 0.5f, wr * 0.5f, 28, PI, TAU);
            m.resetXf();
            float y0 = L.Rp + 0.08f * B, y1 = L.Lr - 0.15f * B;
            float ym = (y0 + y1) * 0.5f, hl = (y1 - y0) * 0.5f;
            m.roundedBox({0, ym, 0}, {ws * 0.22f, hl, 0.07f * B}, 0.003f, 1);
            for (int s = -1; s <= 1; s += 2) m.roundedBox({0, ym, s * 0.085f * B}, {ws * 0.48f, hl, 0.022f * B}, 0.003f, 1);
            // taper to big end
            m.roundedBox({0, L.Rp + 0.12f * B, 0}, {wr * 0.48f, 0.1f * B, Ro * 0.92f}, 0.004f, 1);
            for (int s = -1; s <= 1; s += 2) m.roundedBox({0, 0.1f * B, s * zb}, {wr * 0.5f, 0.1f * B, 0.075f * B}, 0.003f, 1);
        } else {
            m.setXf(axisX());
            m.tube(Ro, Rb, -wr * 0.5f, wr * 0.5f, 28, 0, PI);
            m.resetXf();
            for (int s = -1; s <= 1; s += 2) m.roundedBox({0, -0.1f * B, s * zb}, {wr * 0.5f, 0.1f * B, 0.075f * B}, 0.003f, 1);
        }
    }

    // ------------------------------------------------------------ head
    void buildHeadMesh(MeshBuilder& m, int b) {
        float y0 = P.yH0, hH = L.headH, hw = L.headW * 0.5f;
        float x0 = bx0[b] - 0.06f * B, x1 = bx1[b] + 0.06f * B;
        float yFloor = y0 + 0.58f * hH;
        m.roundedBox({(x0 + x1) * 0.5f, (y0 + yFloor) * 0.5f, 0}, {(x1 - x0) * 0.5f, (yFloor - y0) * 0.5f, hw}, 0.01f, 2);
        // tub walls
        float it = 0.07f * B;
        m.rectFrame(x0, x1, -hw, hw, x0 + it, x1 - it, -hw + it, hw - it, yFloor - 0.001f, y0 + hH);
        // ports
        for (int ci : L.banks[b].cyls) {
            float xc = L.cyl[ci].x;
            m.roundedBox({xc, y0 + 0.32f * hH, exS[b] * (hw + 0.015f * B)}, {0.27f * B, 0.15f * B, 0.02f * B}, 0.01f * B, 2);
            m.roundedBox({xc, y0 + 0.40f * hH, inS[b] * (hw + 0.015f * B)}, {0.32f * B, 0.17f * B, 0.02f * B}, 0.01f * B, 2);
            // spark plug well
            if (dohc) {
                m.setXf(translate({xc, 0, 0}));
                m.tube(0.15f * B, 0.115f * B, yFloor - 0.01f, y0 + hH - 0.02f * B, 20);
                m.resetXf();
            }
        }
        // cam saddles (DOHC)
        if (dohc) {
            for (int side = 0; side < 2; ++side) {
                float s = side == 0 ? inS[b] : exS[b];
                vec3 axisV(0, std::cos(tau), s * std::sin(tau));
                vec3 camP = vec3(0, y0 + 0.003f, s * 0.21f * B) + axisV * sCam;
                std::vector<float> js;
                for (int ci : L.banks[b].cyls) js.push_back(L.cyl[ci].x + L.pitch * 0.5f);
                js.push_back(bx0[b] + 0.02f * B);
                for (float jx : js) {
                    float top = camP.y - 0.135f * B;
                    m.roundedBox({jx, (yFloor + top) * 0.5f, camP.z}, {0.065f * B, (top - yFloor) * 0.5f, 0.17f * B}, 0.004f, 1);
                }
            }
        }
        // finned head
        if (S.finned) {
            for (float y = y0 + 0.08f * B; y < y0 + hH - 0.05f * B; y += 0.09f * B)
                m.rectFrame(x0 - 0.28f * B, x1 + 0.28f * B, -hw - 0.28f * B, hw + 0.28f * B, x0, x1, -hw, hw, y, y + 0.026f * B);
        }
    }

    // ------------------------------------------------------------ cam
    void buildCamMesh(MeshBuilder& m, int camId) {
        const CamInfo& ci = P.cams[camId];
        float xa, xb;
        if (ci.inBlock) { xa = L.xRear + 0.06f * B; xb = xs[0] + 0.02f; }
        else { xa = bx0[ci.bank] - 0.02f * B; xb = xs[ci.bank] + 0.02f; }
        m.setXf(axisX());
        m.cylinder(0.09f * B, xa, xb, 18, true, true);
        // journals
        std::vector<float> js;
        if (ci.inBlock) js = L.mainX;
        else {
            for (int c : L.banks[ci.bank].cyls) js.push_back(L.cyl[c].x + L.pitch * 0.5f);
            js.push_back(bx0[ci.bank] + 0.02f * B);
        }
        for (float jx : js) m.cylinder(ci.inBlock ? 0.2f * B : 0.135f * B, jx - 0.06f * B, jx + 0.06f * B, 24, true, true);
        // lobes
        for (size_t v = 0; v < P.valves.size(); ++v) {
            const ValveInfo& vi = P.valves[v];
            bool mine = ci.inBlock ? true : (vi.bank == ci.bank && vi.intake == ci.intake);
            if (!mine) continue;
            float lx = ci.inBlock ? valveX(v) : vi.seat.x;
            std::vector<vec2> poly;
            for (int k = 0; k < 72; ++k) {
                float ph = k * 5.f;
                float d = wrapDeg360(ph - vi.lobeAngleDeg + 180.f) - 180.f;
                float lift = 0;
                if (std::fabs(d) < 60.f) { float c = std::cos(d / 60.f * PI * 0.5f); lift = c * c; }
                float r = L.camR + L.valveLift * lift;
                float a = ph * DEG;
                poly.push_back({r * std::sin(a), r * std::cos(a)});
            }
            m.setXf(yzPlate());
            m.extrudeConvex(convexHull2D(poly), lx - 0.055f * B, lx + 0.055f * B);
        }
        m.resetXf();
    }

    float valveX(size_t v) const { return P.valves[v].seat.x; }

    // ------------------------------------------------------------ main build
    void build() {
        setup();
        const float yH0 = P.yH0;
        uint8_t blockMat = (S.blockPaint.x + S.blockPaint.y + S.blockPaint.z) > 0.01f ? M_PAINT_BLOCK : (S.ironBlock ? M_IRON : M_ALU_CAST);

        // ---- valves & cams tables (needed for cam meshes)
        for (int b = 0; b < nb; ++b)
            for (int ci : L.banks[b].cyls) {
                const CylLayout& c = L.cyl[ci];
                int per = S.valvesPerCyl;
                for (int k = 0; k < per; ++k) {
                    ValveInfo vi{};
                    vi.cyl = ci; vi.bank = b;
                    vi.intake = per >= 4 ? (k < 2) : (k == 0);
                    float s = vi.intake ? inS[b] : exS[b];
                    if (per >= 4) {
                        float dx = (k % 2 == 0 ? 1.f : -1.f) * 0.2f * B;
                        vi.seat = {c.x + dx, yH0 + 0.003f, s * 0.21f * B};
                        vi.axis = {0, std::cos(tau), s * std::sin(tau)};
                    } else {
                        vi.seat = {c.x + (vi.intake ? 0.22f : -0.22f) * B, yH0 + 0.003f, 0};
                        vi.axis = {0, 1, 0};
                    }
                    vi.springSeat = sSpring0;
                    vi.springLen = sSpring1 - sSpring0;
                    float cpeak = vi.intake ? (IVO + IVC) * 0.5f : (EVO + EVC) * 0.5f;
                    float psiPeak = (c.fireDeg + cpeak) * 0.5f;
                    if (dohc) {
                        vec3 down = -vi.axis;
                        float phiDir = std::atan2(down.z, down.y) / DEG;
                        vi.lobeAngleDeg = wrapDeg360(phiDir - psiPeak);
                    } else {
                        vi.lobeAngleDeg = wrapDeg360(L.banks[b].betaDeg - psiPeak);
                        const BankLayout& bk = L.banks[b];
                        vec3 camAxis(vi.seat.x, L.camBlockY, 0);
                        vi.lifterBase = camAxis + bk.u * (L.camR + 0.004f);
                        float zPush = inS[b] * 0.33f * B;
                        float yR = yH0 + sStemTop + 0.03f * B;
                        vi.pushTop = {vi.seat.x, yR - 0.02f * B, zPush};
                        vi.rockerPivot = {vi.seat.x, yR + 0.02f * B, zPush * 0.5f};
                        vi.rockerArm = std::fabs(zPush) * 0.5f;
                    }
                    P.valves.push_back(vi);
                }
            }
        if (dohc) {
            for (int b = 0; b < nb; ++b)
                for (int side = 0; side < 2; ++side) {
                    CamInfo cm{};
                    cm.bank = b; cm.inBlock = false; cm.intake = side == 0;
                    float s = cm.intake ? inS[b] : exS[b];
                    vec3 axisV(0, std::cos(tau), s * std::sin(tau));
                    vec3 cp = vec3(0, yH0 + 0.003f, s * 0.21f * B) + axisV * sCam;
                    cm.pos = {0, cp.y, cp.z};
                    P.cams.push_back(cm);
                }
        } else {
            CamInfo cm{};
            cm.bank = -1; cm.inBlock = true; cm.pos = {0, L.camBlockY, 0};
            P.cams.push_back(cm);
        }

        // ---- shared meshes
        int mShellUpM = mesh("shell_main_up", [&](MeshBuilder& m) { m.setXf(axisX()); m.tube(L.Rm + 0.0022f, L.Rm, -L.wMain * 0.45f, L.wMain * 0.45f, 28, PI, TAU); });
        int mShellLoM = mesh("shell_main_lo", [&](MeshBuilder& m) { m.setXf(axisX()); m.tube(L.Rm + 0.0022f, L.Rm, -L.wMain * 0.45f, L.wMain * 0.45f, 28, 0, PI); });
        float capH = L.Rm + 0.22f * B;
        float capW = L.Rm + 0.2f * B;
        int mCap = mesh("main_cap", [&](MeshBuilder& m) {
            m.setXf(yzPlate());
            m.plateWithHole(-capW, capW, -capH, 0.f, 0.f, 0.f, L.Rm + 0.0022f, PI, TAU, -L.wMain * 0.5f, L.wMain * 0.5f, 24, 15);
        });
        float bigAF = 0.17f * B + 0.002f, bigHH = 0.08f * B, bigRS = 0.055f * B;
        int mMainBolt = mesh("bolt_main", [&](MeshBuilder& m) { boltGeom(m, bigAF, bigHH, bigRS, capH + 0.3f * B); });
        int mBoltM6 = mesh("bolt_m6", [&](MeshBuilder& m) { boltGeom(m, 0.010f, 0.0045f, 0.003f, 0.022f); });
        int mBoltM8 = mesh("bolt_m8", [&](MeshBuilder& m) { boltGeom(m, 0.013f, 0.006f, 0.004f, 0.032f); });
        int mNut = mesh("nut_m8", [&](MeshBuilder& m) { m.hexPrism(0.013f, 0.f, 0.008f, 0.001f); m.cylinder(0.004f, -0.014f, 0.0085f, 10, true, true); });

        // ---- block
        int mBlock = mesh("block", [&](MeshBuilder& m) { buildBlockMesh(m); });
        P.block = add(PK_BLOCK, "Engine Block", P_ENGINE, -1, Pose{}, mBlock);
        part(P.block).mat = blockMat;
        part(P.block).shadow = true;

        // ---- bottom end
        std::vector<int> mainUp, mainLo, caps, mainBolts;
        int cpbMain = (int)L.mainX.size();
        for (int k = 0; k < cpbMain; ++k) {
            Pose ps{{L.mainX[k], 0, 0}, {}};
            int id = add(PK_MAIN_SHELL_UP, num("Main Shell (Upper)", k + 1), P_ENGINE, -1, ps, mShellUpM, {P.block});
            part(id).bottom = true; part(id).installDir = {0, -1, 0}; part(id).installDist = 0.08f;
            mainUp.push_back(id);
        }
        int mCrank = mesh("crank", [&](MeshBuilder& m) { buildCrankMesh(m); });
        int crank = add(PK_CRANK, "Crankshaft", P_CRANK, -1, Pose{}, mCrank, mainUp);
        part(crank).bottom = true; part(crank).installDir = {0, -1, 0}; part(crank).installDist = 0.22f; part(crank).animDur = 1.1f;
        for (int k = 0; k < cpbMain; ++k) {
            Pose ps{{L.mainX[k], 0, 0}, {}};
            int lo = add(PK_MAIN_SHELL_LO, num("Main Shell (Lower)", k + 1), P_ENGINE, -1, ps, mShellLoM, {crank});
            part(lo).bottom = true; part(lo).installDir = {0, -1, 0}; part(lo).installDist = 0.08f;
            mainLo.push_back(lo);
            int cp = add(PK_MAIN_CAP, num("Main Cap", k + 1), P_ENGINE, -1, ps, mCap, {lo});
            part(cp).bottom = true; part(cp).installDir = {0, -1, 0}; part(cp).installDist = 0.12f;
            part(cp).mat = S.ironBlock ? M_IRON : M_STEEL;
            caps.push_back(cp);
        }
        // mains torque sequence: centre out
        std::vector<int> order(cpbMain);
        for (int k = 0; k < cpbMain; ++k) order[k] = k;
        float mid = (cpbMain - 1) * 0.5f;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return std::fabs(a - mid) < std::fabs(b - mid); });
        if (S.mainNm > 0) {
            int seq = 0;
            for (int k : order)
                for (int j = 0; j < 2; ++j) {
                    float z = (j == 0 ? -1.f : 1.f) * (L.Rm + 0.085f * B);
                    Pose ps = axisPose({L.mainX[k], -capH, z}, {0, -1, 0});
                    int bi = add(PK_MAIN_BOLT, num("Main Cap Bolt", seq + 1), P_ENGINE, -1, ps, mMainBolt, {caps[k]});
                    PartInst& pb = part(bi);
                    pb.bottom = true; pb.installDir = {0, -1, 0}; pb.installDist = capH + 0.35f * B; pb.spin = 7;
                    pb.seqGroup = 1; pb.seqIndex = seq++;
                    pb.stages = 1; pb.torqueStages[0] = S.mainNm;
                    mainBolts.push_back(bi);
                }
        }
        int mSeal = mesh("rear_seal", [&](MeshBuilder& m) { m.setXf(axisX()); m.tube(L.Rm * 1.55f, L.Rm * 0.98f, -0.04f * B, 0.04f * B, 28); });
        int rearSeal = add(PK_REAR_SEAL, "Rear Main Seal", P_ENGINE, -1, Pose{{L.xRear - 0.04f * B, 0, 0}, {}}, mSeal, {crank});
        part(rearSeal).installDir = {-1, 0, 0}; part(rearSeal).installDist = 0.1f;

        // ---- pistons & rods
        int mPiston = mesh("piston", [&](MeshBuilder& m) { buildPistonMesh(m); });
        int mPin = mesh("pin", [&](MeshBuilder& m) { m.setXf(axisX()); m.tube(0.12f * B, 0.075f * B, -0.4f * B, 0.4f * B, 20); });
        int mClip = mesh("clip", [&](MeshBuilder& m) { m.setXf(axisX()); m.tube(0.125f * B, 0.105f * B, -0.006f * B, 0.006f * B, 18, 0.3f, TAU - 0.3f); });
        int mRingTop = mesh("ring_top", [&](MeshBuilder& m) { m.tube(B * 0.5f - 0.0005f, B * 0.5f - 0.038f * B, -0.0095f * B, 0.0095f * B, 44, 0.03f, TAU - 0.03f); });
        int mRing2 = mesh("ring_2nd", [&](MeshBuilder& m) { m.tube(B * 0.5f - 0.0005f, B * 0.5f - 0.038f * B, -0.0105f * B, 0.0105f * B, 44, 0.03f, TAU - 0.03f); });
        int mRingOil = mesh("ring_oil", [&](MeshBuilder& m) {
            m.tube(B * 0.5f - 0.0005f, B * 0.5f - 0.036f * B, 0.011f * B, 0.02f * B, 44, 0.03f, TAU - 0.03f);
            m.tube(B * 0.5f - 0.0005f, B * 0.5f - 0.036f * B, -0.02f * B, -0.011f * B, 44, 0.03f, TAU - 0.03f);
            m.tube(B * 0.5f - 0.008f * B, B * 0.5f - 0.038f * B, -0.011f * B, 0.011f * B, 44, 0.06f, TAU - 0.06f);
        });
        int mRod = mesh("rod", [&](MeshBuilder& m) { buildRodMesh(m, false); });
        int mRodCap = mesh("rod_cap", [&](MeshBuilder& m) { buildRodMesh(m, true); });
        int mRodShUp = mesh("shell_rod_up", [&](MeshBuilder& m) { m.setXf(axisX()); m.tube(L.Rp + 0.0022f, L.Rp, -L.wRod * 0.45f, L.wRod * 0.45f, 24, PI, TAU); });
        int mRodShLo = mesh("shell_rod_lo", [&](MeshBuilder& m) { m.setXf(axisX()); m.tube(L.Rp + 0.0022f, L.Rp, -L.wRod * 0.45f, L.wRod * 0.45f, 24, 0, PI); });
        float rodBoltLen = 0.42f * B;
        int mRodBolt = mesh("bolt_rod", [&](MeshBuilder& m) { boltGeom(m, 0.13f * B, 0.07f * B, 0.04f * B, rodBoltLen, false); });
        float g[3] = {L.CH - 0.075f * B, L.CH - 0.14f * B, L.CH - 0.23f * B};
        std::vector<int> inserts(n), rodBolts;
        std::vector<std::vector<int>> bankInserts(nb);
        for (int ci = 0; ci < n; ++ci) {
            std::string cn = cylName(ci);
            Group grp;
            grp.type = 0; grp.cyl = ci; grp.bank = L.cyl[ci].bank;
            int gi = (int)P.groups.size();
            P.groups.push_back(grp);
            int piston = add(PK_PISTON, "Piston" + cn, P_PISTON, ci, Pose{}, mPiston);
            part(piston).installDir = {0, 1, 0}; part(piston).installDist = 0.1f;
            int rod = add(PK_ROD, "Connecting Rod" + cn, P_ROD, ci, Pose{}, mRod, {piston});
            part(rod).installDir = {0, -1, 0}; part(rod).installDist = 0.12f;
            int pin = add(PK_PIN, "Wrist Pin" + cn, P_PISTON, ci, Pose{}, mPin, {rod});
            part(pin).installDir = {1, 0, 0}; part(pin).installDist = 0.12f;
            int clipA = add(PK_CLIP, "Circlip (front)" + cn, P_PISTON, ci, Pose{{0.405f * B, 0, 0}, {}}, mClip, {pin});
            part(clipA).installDir = {1, 0, 0}; part(clipA).installDist = 0.06f; part(clipA).shadow = false;
            int clipB = add(PK_CLIP, "Circlip (rear)" + cn, P_PISTON, ci, Pose{{-0.405f * B, 0, 0}, {}}, mClip, {pin});
            part(clipB).installDir = {-1, 0, 0}; part(clipB).installDist = 0.06f; part(clipB).shadow = false;
            int rOil = add(PK_RING_OIL, "Oil Ring" + cn, P_PISTON, ci, Pose{{0, g[2], 0}, {}}, mRingOil, {piston});
            int r2 = add(PK_RING_2ND, "Second Ring" + cn, P_PISTON, ci, Pose{{0, g[1], 0}, {}}, mRing2, {rOil});
            int rTop = add(PK_RING_TOP, "Top Ring" + cn, P_PISTON, ci, Pose{{0, g[0], 0}, {}}, mRingTop, {r2});
            part(rOil).alignTarget = 135.f * DEG; part(r2).alignTarget = 225.f * DEG; part(rTop).alignTarget = 45.f * DEG;
            part(rOil).mat = M_CHROME;
            for (int r : {rOil, r2, rTop}) { part(r).installDir = {0, 1, 0}; part(r).installDist = 0.07f; part(r).shadow = false; }
            std::vector<int> insReq = {piston, rod, pin, clipA, clipB, rOil, r2, rTop, crank};
            insReq.insert(insReq.end(), mainBolts.begin(), mainBolts.end());
            int ins = add(PK_PISTON_INSERT, "Insert Piston" + cn, P_ENGINE, -1, Pose{}, -1, insReq);
            part(ins).animDur = 1.6f;
            inserts[ci] = ins;
            bankInserts[L.cyl[ci].bank].push_back(ins);
            P.groups[gi].transfer = ins;
            for (int pid : {piston, rod, pin, clipA, clipB, rOil, r2, rTop}) part(pid).group = (int16_t)gi;
            int su = add(PK_ROD_SHELL_UP, "Rod Shell (Upper)" + cn, P_ROD, ci, Pose{}, mRodShUp, {ins});
            int sl = add(PK_ROD_SHELL_LO, "Rod Shell (Lower)" + cn, P_ROD, ci, Pose{}, mRodShLo, {su});
            int rc = add(PK_ROD_CAP, "Rod Cap" + cn, P_ROD, ci, Pose{}, mRodCap, {sl});
            for (int pid : {su, sl, rc}) { part(pid).bottom = true; part(pid).installDir = {0, -1, 0}; part(pid).installDist = 0.08f; }
            for (int j = 0; j < 2; ++j) {
                float z = (j == 0 ? -1.f : 1.f) * (L.Rp + 0.1f * B);
                Pose ps = axisPose({0, -0.2f * B, z}, {0, -1, 0});
                int rb = add(PK_ROD_BOLT, "Rod Bolt" + cn, P_ROD, ci, ps, mRodBolt, {rc});
                PartInst& pb = part(rb);
                pb.bottom = true; pb.installDir = {0, -1, 0}; pb.installDist = rodBoltLen + 0.04f; pb.spin = 6;
                pb.seqGroup = 100 + ci; pb.seqIndex = j; pb.stages = 1; pb.torqueStages[0] = S.rodNm > 0 ? S.rodNm : 45.f;
                pb.shadow = false;
                rodBolts.push_back(rb);
            }
        }

        // ---- lubrication
        vec3 pumpC(L.xFront + 0.03f * B, -0.12f * B, 0);
        int mPump = mesh("oil_pump", [&](MeshBuilder& m) {
            m.roundedBox(pumpC, {0.03f * B, 0.42f * B, 0.5f * B}, 0.02f * B, 2);
            m.setXf(translate(pumpC + vec3(0.03f * B, 0, 0)) * axisX());
            m.cylinder(0.34f * B, 0, 0.02f * B, 28, false, true);
        });
        int pump = add(PK_OIL_PUMP, "Oil Pump", P_ENGINE, -1, Pose{}, mPump, {crank});
        part(pump).installDir = {1, 0, 0}; part(pump).installDist = 0.15f;
        std::vector<int> pumpBolts;
        for (int k = 0; k < 3; ++k) {
            float a = (k * 120.f + 30.f) * DEG;
            vec3 p = pumpC + vec3(0.06f * B, 0.33f * B * std::cos(a), 0.4f * B * std::sin(a));
            int id = add(PK_OIL_PUMP_BOLT, num("Oil Pump Bolt", k + 1), P_ENGINE, -1, axisPose(p, {1, 0, 0}), mBoltM6, {pump});
            part(id).installDir = {1, 0, 0}; part(id).installDist = 0.05f; part(id).shadow = false;
            pumpBolts.push_back(id);
        }
        float sumpX = S.finned ? 0.f : L.xFront - 0.3f * L.blockLen;
        float sumpBot = L.railY - L.panDepth;
        int mPickup = mesh("pickup", [&](MeshBuilder& m) {
            std::vector<vec3> path = catmull({pumpC + vec3(-0.02f * B, -0.35f * B, 0.1f * B), pumpC + vec3(-0.1f * B, -0.9f * B, 0.12f * B),
                                              vec3(sumpX + 0.2f * B, sumpBot + 0.3f * B, 0.05f * B), vec3(sumpX, sumpBot + 0.12f * B, 0)}, 6);
            m.sweepTube(path, 0.07f * B, 12, true);
            m.setXf(translate({sumpX, sumpBot + 0.1f * B, 0}));
            m.cylinder(0.32f * B, -0.03f * B, 0.03f * B, 24, true, true);
        });
        std::vector<int> pickReq = pumpBolts;
        pickReq.push_back(pump);
        int pickup = add(PK_PICKUP, "Oil Pickup Tube", P_ENGINE, -1, Pose{}, mPickup, pickReq);
        part(pickup).bottom = true; part(pickup).installDir = {0, -1, 0}; part(pickup).installDist = 0.12f;
        float px0 = S.finned ? -(L.pitch * 0.5f + 0.1f * B) : L.xRear, px1 = S.finned ? (L.pitch * 0.5f + 0.1f * B) : L.xFront;
        float rw = S.finned ? L.r + 0.48f * B : Wrail * 0.5f;
        int mPanG = mesh("pan_gasket", [&](MeshBuilder& m) {
            m.rectFrame(px0 - 0.03f * B, px1 + 0.03f * B, -rw - 0.05f * B, rw + 0.05f * B, px0 + wallT * 0.6f, px1 - wallT * 0.6f,
                        -rw + wallT * 0.6f, rw - wallT * 0.6f, L.railY - L.gasketT * 1.5f, L.railY);
        });
        std::vector<int> panGReq = rodBolts;
        panGReq.push_back(pickup); panGReq.push_back(rearSeal);
        int panG = add(PK_PAN_GASKET, "Oil Pan Gasket", P_ENGINE, -1, Pose{}, mPanG, panGReq);
        part(panG).bottom = true; part(panG).installDir = {0, -1, 0}; part(panG).installDist = 0.1f;
        float yPanTop = L.railY - L.gasketT * 1.5f;
        int mPan = mesh("oil_pan", [&](MeshBuilder& m) {
            float fl = 0.05f * B;
            m.rectFrame(px0 - 0.03f * B, px1 + 0.03f * B, -rw - 0.05f * B, rw + 0.05f * B, px0 + wallT, px1 - wallT, -rw + wallT, rw - wallT,
                        yPanTop - fl, yPanTop);
            float shallow = 0.28f * B;
            m.roundedBox({(px0 + px1) * 0.5f, yPanTop - fl - shallow * 0.5f, 0}, {(px1 - px0) * 0.5f, shallow * 0.5f, rw}, 0.025f * B, 3);
            float sw = S.finned ? (px1 - px0) * 0.5f : 0.3f * L.blockLen;
            m.roundedBox({sumpX, (yPanTop - fl + sumpBot) * 0.5f, 0}, {sw, (yPanTop - fl - sumpBot) * 0.5f, rw * 0.9f}, 0.05f * B, 3);
            // fins on the sump
            for (int k = -2; k <= 2; ++k)
                m.roundedBox({sumpX + k * sw * 0.35f, (yPanTop + sumpBot) * 0.5f, rw * 0.9f}, {0.012f * B, (yPanTop - sumpBot) * 0.4f, 0.02f * B}, 0.004f, 1);
        });
        int pan = add(PK_OIL_PAN, "Oil Pan", P_ENGINE, -1, Pose{}, mPan, {panG});
        part(pan).bottom = true; part(pan).installDir = {0, -1, 0}; part(pan).installDist = 0.22f; part(pan).animDur = 0.9f;
        part(pan).mat = S.ironBlock ? M_PAINT_BLOCK : M_ALU_CAST;
        if (S.ironBlock && blockMat != M_PAINT_BLOCK) part(pan).mat = M_BOLT_BLACK;
        std::vector<int> panBolts;
        {
            int perSide = std::max(3, cpb * 2 + 1);
            int k = 0;
            float yb = yPanTop - 0.05f * B;
            for (int s = -1; s <= 1; s += 2)
                for (int i = 0; i < perSide; ++i) {
                    float x = px0 + 0.04f * B + (px1 - px0 - 0.08f * B) * i / (perSide - 1);
                    int id = add(PK_PAN_BOLT, num("Oil Pan Bolt", ++k), P_ENGINE, -1, axisPose({x, yb, s * (rw + 0.02f * B)}, {0, -1, 0}), mBoltM6, {pan});
                    part(id).bottom = true; part(id).installDir = {0, -1, 0}; part(id).installDist = 0.05f; part(id).shadow = false;
                    panBolts.push_back(id);
                }
            for (int e = 0; e < 2; ++e)
                for (int i = -1; i <= 1; i += 2) {
                    float x = e == 0 ? px1 + 0.015f * B : px0 - 0.015f * B;
                    int id = add(PK_PAN_BOLT, num("Oil Pan Bolt", ++k), P_ENGINE, -1, axisPose({x, yb, i * rw * 0.5f}, {0, -1, 0}), mBoltM6, {pan});
                    part(id).bottom = true; part(id).installDir = {0, -1, 0}; part(id).installDist = 0.05f; part(id).shadow = false;
                    panBolts.push_back(id);
                }
        }
        int mWasher = mesh("crush_washer", [&](MeshBuilder& m) { m.tube(0.013f, 0.007f, -0.0015f, 0.f, 20); });
        int mDrain = mesh("drain_plug", [&](MeshBuilder& m) { boltGeom(m, 0.017f, 0.008f, 0.007f, 0.016f); });
        vec3 drainP(sumpX - 0.1f * L.blockLen * 0.5f, sumpBot - 0.0015f, 0.2f * rw);
        int washer = add(PK_DRAIN_WASHER, "Drain Plug Crush Washer", P_ENGINE, -1, axisPose(drainP, {0, -1, 0}), mWasher, {pan});
        part(washer).bottom = true; part(washer).installDir = {0, -1, 0}; part(washer).installDist = 0.06f; part(washer).shadow = false;
        int drain = add(PK_DRAIN_PLUG, "Oil Drain Plug", P_ENGINE, -1, axisPose(drainP - vec3(0, 0.0015f, 0), {0, -1, 0}), mDrain, {washer});
        part(drain).bottom = true; part(drain).installDir = {0, -1, 0}; part(drain).installDist = 0.06f;

        // ---- OHV in-block cam & lifters
        int camBlock = -1;
        std::vector<int> lifters;
        if (!dohc) {
            int mCamB = mesh("cam_block", [&](MeshBuilder& m) { buildCamMesh(m, 0); });
            camBlock = add(PK_CAM_BLOCK, "Camshaft", P_CAM, 0, Pose{}, mCamB, {P.block});
            part(camBlock).installDir = {1, 0, 0}; part(camBlock).installDist = L.blockLen * 0.9f; part(camBlock).animDur = 1.2f;
            int mLift = mesh("lifter", [&](MeshBuilder& m) { m.cylinder(0.085f * B, 0, 0.5f * B, 18, true, true); m.setXf(axisX()); m.cylinder(0.06f * B, -0.05f * B, 0.05f * B, 14, true, true); });
            for (size_t v = 0; v < P.valves.size(); ++v) {
                const ValveInfo& vi = P.valves[v];
                const BankLayout& bk = L.banks[vi.bank];
                Pose ps = axisPose(vi.lifterBase, bk.u);
                int id = add(PK_LIFTER, "Lifter" + cylName(vi.cyl) + (vi.intake ? " (In)" : " (Ex)"), P_LIFTER, (int)v, ps, mLift, {camBlock});
                part(id).installDir = bk.u; part(id).installDist = 0.12f; part(id).shadow = false;
                lifters.push_back(id);
            }
        }

        // ---- heads
        std::vector<int> headInstall(nb), headGaskets(nb), heads(nb);
        std::vector<std::vector<int>> headBolts(nb), camCapBolts(nb), rockerBolts(nb), bankCams(nb);
        std::vector<int> camIds;  // part ids per CamInfo
        camIds.assign(P.cams.size(), -1);
        if (!dohc) camIds[0] = camBlock;
        for (int b = 0; b < nb; ++b) {
            std::string bn = bankName(b);
            float W = L.blockW;
            int mHG = mesh("head_gasket_" + std::to_string(b), [&](MeshBuilder& m) {
                m.setXf(L.banks[b].frame);
                for (int ci : L.banks[b].cyls) {
                    const CylLayout& c = L.cyl[ci];
                    m.plateWithHole(c.x - L.pitch * 0.5f, c.x + L.pitch * 0.5f, -W * 0.5f, W * 0.5f, c.x, 0, B * 0.5f + 0.006f, 0, TAU,
                                    L.deck, L.deck + L.gasketT, 36, 15);
                }
            });
            headGaskets[b] = add(PK_HEAD_GASKET, "Head Gasket" + bn, P_ENGINE, -1, Pose{}, mHG, bankInserts[b]);
            part(headGaskets[b]).bank = (int8_t)b; part(headGaskets[b]).installDir = L.banks[b].u; part(headGaskets[b]).installDist = 0.15f;
            part(headGaskets[b]).shadow = false;
            Group grp; grp.type = 1; grp.bank = b; grp.cyl = -1;
            int gi = (int)P.groups.size();
            P.groups.push_back(grp);
            int mHead = mesh("head_" + std::to_string(b), [&](MeshBuilder& m) { buildHeadMesh(m, b); });
            int head = add(PK_HEAD, "Cylinder Head" + bn, P_BANK, b, Pose{}, mHead);
            heads[b] = head;
            part(head).bank = (int8_t)b; part(head).group = (int16_t)gi; part(head).installDir = {0, 1, 0}; part(head).installDist = 0.2f;
            if (S.finned) part(head).mat = M_ALU_CAST;
            std::vector<int> members = {head};
            for (size_t v = 0; v < P.valves.size(); ++v) {
                const ValveInfo& vi = P.valves[v];
                if (vi.bank != b) continue;
                float Rv = vi.intake ? L.valveR_in : L.valveR_ex;
                std::string vk = vi.intake ? "valve_in" : "valve_ex";
                int mV = mesh(vk, [&](MeshBuilder& m) {
                    float tf = 0.025f * B, sr = 0.03f * B, len = sStemTop;
                    std::vector<vec2> pr = {{0, 0}, {Rv, 0}, {Rv, tf * 0.5f}, {Rv * 0.62f, tf * 1.6f}, {sr * 1.6f, tf * 3.5f},
                                            {sr, tf * 6.f}, {sr, len - 0.03f * B}, {sr * 0.8f, len - 0.025f * B}, {sr * 0.8f, len - 0.015f * B},
                                            {sr, len - 0.01f * B}, {sr, len}, {0, len}};
                    m.lathe(pr, 24, 0, TAU, 30.f);
                });
                std::string cn = cylName(vi.cyl) + (vi.intake ? " (In)" : " (Ex)");
                int valve = add(vi.intake ? PK_VALVE_IN : PK_VALVE_EX, std::string(vi.intake ? "Intake Valve" : "Exhaust Valve") + cylName(vi.cyl),
                                P_VALVE, (int)v, axisPose(vi.seat, vi.axis), mV, {head});
                part(valve).bank = (int8_t)b; part(valve).installDir = -vi.axis; part(valve).installDist = 0.14f; part(valve).shadow = false;
                float sR = S.valvesPerCyl >= 4 ? 0.1f * B : 0.14f * B;
                int mSpr = mesh("spring", [&](MeshBuilder& m) { m.helixSpring(sR, 0.022f * B, 0, sSpring1 - sSpring0, 6.5f, 14, 6); });
                int spring = add(PK_VALVE_SPRING, "Valve Spring" + cn, P_SPRING, (int)v, axisPose(vi.seat + vi.axis * sSpring0, vi.axis), mSpr, {valve});
                part(spring).bank = (int8_t)b; part(spring).installDir = vi.axis; part(spring).installDist = 0.1f; part(spring).shadow = false;
                int mRet = mesh("retainer", [&](MeshBuilder& m) {
                    std::vector<vec2> pr = {{0.035f * B, -0.01f * B}, {sR + 0.012f * B, -0.01f * B}, {sR + 0.012f * B, 0.004f * B}, {0.05f * B, 0.03f * B}, {0.035f * B, 0.03f * B}, {0.035f * B, -0.01f * B}};
                    m.lathe(pr, 20, 0, TAU, 30.f);
                });
                int ret = add(PK_RETAINER, "Retainer" + cn, P_VALVE, (int)v, axisPose(vi.seat + vi.axis * sSpring1, vi.axis), mRet, {spring});
                part(ret).bank = (int8_t)b; part(ret).installDir = vi.axis; part(ret).installDist = 0.07f; part(ret).shadow = false;
                int mKeep = mesh("keepers", [&](MeshBuilder& m) { m.cone(0.045f * B, 0.032f * B, 0.f, 0.035f * B, 12, true, true); });
                int keep = add(PK_KEEPERS, "Keepers" + cn, P_VALVE, (int)v, axisPose(vi.seat + vi.axis * (sSpring1 - 0.005f * B), vi.axis), mKeep, {ret});
                part(keep).bank = (int8_t)b; part(keep).installDir = vi.axis; part(keep).installDist = 0.05f; part(keep).shadow = false;
                members.insert(members.end(), {valve, spring, ret, keep});
                if (dohc) {
                    float h = sBucket1 - sBucket0;
                    int mBk = mesh("bucket", [&](MeshBuilder& m) {
                        float Rb = 0.15f * B;
                        std::vector<vec2> pr = {{0, h - 0.02f * B}, {Rb - 0.012f * B, h - 0.02f * B}, {Rb - 0.012f * B, 0}, {Rb, 0}, {Rb, h}, {0, h}};
                        m.lathe(pr, 24, 0, TAU, 30.f);
                    });
                    int bk = add(PK_BUCKET, "Bucket Tappet" + cn, P_VALVE, (int)v, axisPose(vi.seat + vi.axis * sBucket0, vi.axis), mBk, {keep});
                    part(bk).bank = (int8_t)b; part(bk).installDir = vi.axis; part(bk).installDist = 0.06f; part(bk).shadow = false;
                    members.push_back(bk);
                }
            }
            for (int id : members) part(id).group = (int16_t)gi;
            std::vector<int> hiReq = members;
            hiReq.push_back(headGaskets[b]);
            int hi = add(PK_HEAD_INSTALL, "Set Head on Block" + bn, P_ENGINE, -1, Pose{}, -1, hiReq);
            part(hi).bank = (int8_t)b; part(hi).animDur = 1.5f;
            headInstall[b] = hi;
            P.groups[gi].transfer = hi;
            // head bolts
            int mHB = mesh("bolt_head", [&](MeshBuilder& m) { boltGeom(m, bigAF, bigHH, bigRS, 0.58f * L.headH + 0.95f * B); });
            std::vector<std::pair<vec3, int>> hb;
            std::vector<float> xsB;
            for (int ci : L.banks[b].cyls) xsB.push_back(L.cyl[ci].x + L.pitch * 0.5f);
            xsB.push_back(bx0[b]);
            float xc = (bx0[b] + bx1[b]) * 0.5f;
            for (float xx : xsB) {
                float xb2 = xx;
                if (xx >= bx1[b] - 1e-4f) xb2 = xx - 0.12f * B;
                if (xx <= bx0[b] + 1e-4f) xb2 = xx + 0.12f * B;
                for (int s = -1; s <= 1; s += 2) hb.push_back({{xb2, yH0 + 0.58f * L.headH, s * (L.headW * 0.5f - 0.13f * B)}, s});
            }
            std::sort(hb.begin(), hb.end(), [&](const std::pair<vec3, int>& a, const std::pair<vec3, int>& c) {
                float da = std::fabs(a.first.x - xc), dc = std::fabs(c.first.x - xc);
                if (std::fabs(da - dc) > 1e-4f) return da < dc;
                if (std::fabs(a.first.x - c.first.x) > 1e-4f) return a.first.x > c.first.x;
                return a.second < c.second;
            });
            int seq = 0;
            for (auto& e : hb) {
                vec3 ep = bankToEngine(b, e.first);
                int id = add(PK_HEAD_BOLT, num(("Head Bolt" + bn).c_str(), seq + 1), P_ENGINE, -1, axisPose(ep, L.banks[b].u), mHB, {hi});
                PartInst& pb = part(id);
                pb.bank = (int8_t)b; pb.installDir = L.banks[b].u; pb.installDist = 0.58f * L.headH + 1.1f * B; pb.spin = 9;
                pb.seqGroup = 10 + b; pb.seqIndex = seq++; pb.stages = 2;
                pb.torqueStages[0] = S.head1Nm; pb.torqueStages[1] = S.head2Nm;
                headBolts[b].push_back(id);
            }
            // camshafts
            if (dohc) {
                for (size_t cmi = 0; cmi < P.cams.size(); ++cmi) {
                    const CamInfo& cm = P.cams[cmi];
                    if (cm.bank != b) continue;
                    int mC = mesh("cam_" + std::to_string(cmi), [&](MeshBuilder& m) { buildCamMesh(m, (int)cmi); });
                    int camP = add(cm.intake ? PK_CAM_IN : PK_CAM_EX, std::string(cm.intake ? "Intake Camshaft" : "Exhaust Camshaft") + bn,
                                   P_CAM, (int)cmi, Pose{}, mC, headBolts[b]);
                    part(camP).bank = (int8_t)b; part(camP).installDir = {0, 1, 0}; part(camP).installDist = 0.16f; part(camP).animDur = 0.9f;
                    camIds[cmi] = camP;
                    bankCams[b].push_back(camP);
                    std::vector<float> js;
                    for (int ci : L.banks[b].cyls) js.push_back(L.cyl[ci].x + L.pitch * 0.5f);
                    js.push_back(bx0[b] + 0.02f * B);
                    int mCC = mesh("cam_cap", [&](MeshBuilder& m) {
                        m.setXf(yzPlate());
                        m.plateWithHole(-0.19f * B, 0.19f * B, 0, 0.13f * B, 0, 0, 0.136f * B, 0, PI, -0.06f * B, 0.06f * B, 16, 15);
                    });
                    int jn = 0;
                    for (float jx : js) {
                        vec3 cpos = bankToEngine(b, {jx, cm.pos.y, cm.pos.z});
                        Pose cps = matPose(L.banks[b].frame * translate({jx, cm.pos.y, cm.pos.z}));
                        int cc = add(PK_CAM_CAP, num(("Cam Cap" + bn + (cm.intake ? " In" : " Ex")).c_str(), ++jn), P_ENGINE, -1, cps, mCC, {camP});
                        part(cc).bank = (int8_t)b; part(cc).installDir = L.banks[b].u; part(cc).installDist = 0.08f; part(cc).shadow = false;
                        (void)cpos;
                        for (int s = -1; s <= 1; s += 2) {
                            vec3 bp = bankToEngine(b, {jx, cm.pos.y + 0.13f * B, cm.pos.z + s * 0.14f * B});
                            int cb = add(PK_CAM_CAP_BOLT, "Cam Cap Bolt" + bn, P_ENGINE, -1, axisPose(bp, L.banks[b].u), mBoltM6, {cc});
                            part(cb).bank = (int8_t)b; part(cb).installDir = L.banks[b].u; part(cb).installDist = 0.05f; part(cb).shadow = false;
                            camCapBolts[b].push_back(cb);
                        }
                    }
                }
            } else {
                // pushrods & rockers
                int mRk = mesh("rocker", [&](MeshBuilder& m) {
                    float a = P.valves[0].rockerArm;
                    m.roundedBox({0, 0, 0}, {0.06f * B, 0.05f * B, a + 0.06f * B}, 0.02f * B, 2);
                    m.setXf(axisX());
                    m.cylinder(0.05f * B, -0.07f * B, 0.07f * B, 14, true, true);
                });
                for (size_t v = 0; v < P.valves.size(); ++v) {
                    const ValveInfo& vi = P.valves[v];
                    if (vi.bank != b) continue;
                    std::string cn = cylName(vi.cyl) + (vi.intake ? " (In)" : " (Ex)");
                    vec3 bottomE = vi.lifterBase + L.banks[b].u * (0.5f * B);
                    vec3 topE = bankToEngine(b, vi.pushTop);
                    float len = length(topE - bottomE);
                    int mPR = mesh("pushrod_" + std::to_string((int)(len * 1000)), [&](MeshBuilder& m) { m.cylinder(0.025f * B, 0, len, 10, true, true); });
                    int pr = add(PK_PUSHROD, "Pushrod" + cn, P_PUSHROD, (int)v, axisPose(bottomE, topE - bottomE), mPR, {lifters[v]});
                    for (int hbI : headBolts[b]) part(pr).req.push_back(hbI);
                    part(pr).installDir = normalize(topE - bottomE); part(pr).installDist = 0.25f; part(pr).shadow = false;
                    vec3 pivE = bankToEngine(b, vi.rockerPivot);
                    vec3 dirZ = L.banks[b].w * (vi.pushTop.z > vi.seat.z ? 1.f : -1.f);
                    // rocker pose: local z along arm, y along bank axis
                    vec3 ey = L.banks[b].u, ez = normalize(dirZ), ex = cross(ey, ez);
                    Pose rp = matPose(basis(ex, ey, ez, pivE));
                    int rk = add(PK_ROCKER, "Rocker Arm" + cn, P_ROCKER, (int)v, rp, mRk, {pr});
                    part(rk).bank = (int8_t)b; part(rk).installDir = L.banks[b].u; part(rk).installDist = 0.08f; part(rk).shadow = false;
                    int rb = add(PK_ROCKER_BOLT, "Rocker Bolt" + cn, P_ENGINE, -1, axisPose(pivE + L.banks[b].u * (0.05f * B), L.banks[b].u), mBoltM8, {rk});
                    part(rb).bank = (int8_t)b; part(rb).installDir = L.banks[b].u; part(rb).installDist = 0.05f; part(rb).shadow = false;
                    rockerBolts[b].push_back(rb);
                }
            }
        }

        // ---- timing
        float camTeeth = 36, crankTeeth = 18;
        P.chainTeeth = camTeeth;
        float rCamRoot = dohc ? 0.43f * B : 0.5f * B, rCamTip = rCamRoot + 0.035f * B;
        float rCrRoot = rCamRoot * 0.5f, rCrTip = rCrRoot + 0.035f * B;
        int nChains = dohc ? nb : 1;
        float crankSpW = 0.1f * B * nChains + 0.04f * B;
        float crankSpX = (xs[0] + xs[nChains - 1]) * 0.5f;
        int mMark = mesh("marker", [&](MeshBuilder& m) { m.sphere(0.022f * B, 10, 6); });
        P.meshMarkerId = mMark;
        int mCrSp = mesh("crank_sprocket", [&](MeshBuilder& m) {
            m.setXf(translate({crankSpX, 0, 0}) * axisX());
            m.gear(rCrRoot, rCrTip, (int)crankTeeth, -crankSpW * 0.5f, crankSpW * 0.5f, 0.f);
        });
        int crSp = add(PK_CRANK_SPROCKET, "Crank Sprocket", P_CRANK, -1, Pose{}, mCrSp, {crank});
        part(crSp).installDir = {1, 0, 0}; part(crSp).installDist = 0.12f;
        part(crSp).mesh2 = mMark; part(crSp).mat2 = M_MARK; part(crSp).mesh2Off = {crankSpX + crankSpW * 0.5f, rCrRoot * 0.75f, 0};
        std::vector<std::vector<int>> chainReq(nChains);
        std::vector<std::vector<vec3>> chainCircles(nChains);
        for (int c = 0; c < nChains; ++c) { chainReq[c].push_back(crSp); chainCircles[c].push_back({0, 0, rCrTip}); }
        std::vector<int> sprocketParts;
        for (size_t cmi = 0; cmi < P.cams.size(); ++cmi) {
            const CamInfo& cm = P.cams[cmi];
            int chain = dohc ? cm.bank : 0;
            float sx = xs[chain];
            int mCS = mesh("cam_sprocket", [&](MeshBuilder& m) {
                m.setXf(axisX());
                m.gear(rCamRoot, rCamTip, (int)camTeeth, -0.05f * B, 0.05f * B, 0.f);
                m.cylinder(0.2f * B, -0.09f * B, 0.06f * B, 20, true, true);
            });
            Pose ps{{sx, 0, 0}, {}};
            int sp = add(PK_CAM_SPROCKET, "Cam Sprocket" + (dohc ? bankName(cm.bank) + (cm.intake ? " In" : " Ex") : std::string()), P_CAM, (int)cmi, ps, mCS,
                         {camIds[cmi]});
            if (dohc) for (int cb : camCapBolts[cm.bank]) part(sp).req.push_back(cb);
            part(sp).installDir = {1, 0, 0}; part(sp).installDist = 0.12f;
            part(sp).mesh2 = mMark; part(sp).mat2 = M_MARK; part(sp).mesh2Off = {0.055f * B, rCamRoot * 0.8f, 0};
            if (dohc) part(sp).bank = (int8_t)cm.bank;
            sprocketParts.push_back(sp);
            int mCSB = mesh("bolt_cam_sprocket", [&](MeshBuilder& m) { boltGeom(m, 0.17f * B, 0.08f * B, 0.06f * B, 0.3f * B); });
            int sb = add(PK_CAM_SPROCKET_BOLT, "Cam Sprocket Bolt", P_CAM, (int)cmi, axisPose({sx + 0.065f * B, 0, 0}, {1, 0, 0}), mCSB, {sp});
            part(sb).installDir = {1, 0, 0}; part(sb).installDist = 0.08f; part(sb).stages = 1; part(sb).torqueStages[0] = S.camBoltNm;
            part(sb).seqGroup = 200 + (int)cmi;
            if (dohc) part(sb).bank = (int8_t)cm.bank;
            chainReq[chain].push_back(sb);
            vec3 ce = cm.inBlock ? cm.pos : bankToEngine(cm.bank, cm.pos);
            chainCircles[chain].push_back({ce.z, ce.y, rCamTip});
        }
        std::vector<int> chains, tensionerBolts, guides;
        for (int c = 0; c < nChains; ++c) {
            float sx = xs[c];
            std::vector<vec2> hull = circlesHull(chainCircles[c], 48);
            int mCh = mesh("chain_" + std::to_string(c), [&](MeshBuilder& m) {
                m.setXf(basis({0, 0, 1}, {0, 1, 0}, {-1, 0, 0}, {0, 0, 0}));
                m.band(hull, -(sx + 0.045f * B), -(sx - 0.045f * B), 0.035f * B);
            });
            int ch = add(PK_TIMING_CHAIN, "Timing Chain" + (dohc ? bankName(c) : std::string()), P_ENGINE, -1, Pose{}, mCh, chainReq[c]);
            part(ch).installDir = {1, 0, 0}; part(ch).installDist = 0.12f;
            if (dohc) part(ch).bank = (int8_t)c;
            chains.push_back(ch);
            // tensioner and guide placed beside the chain run
            vec3 top = chainCircles[c].back();
            float zt = top.x, yt = top.y;
            float side = (zt >= 0 ? 1.f : -1.f);
            if (std::fabs(zt) < 1e-3f) side = 1.f;
            vec3 mid1(sx, yt * 0.5f, zt * 0.5f + side * (rCamTip + 0.06f * B));
            vec3 mid2(sx, yt * 0.5f, zt * 0.5f - side * (rCamTip * 0.7f + 0.06f * B));
            if (chainCircles[c].size() > 2) {
                vec3 o = chainCircles[c][1];
                mid2 = vec3(sx, o.y * 0.5f, o.x * 0.5f - side * (rCamTip * 0.6f + 0.06f * B));
            }
            float segLen = std::sqrt(yt * yt + zt * zt) * 0.6f;
            vec3 dir1 = normalize(vec3(0, yt, zt));
            auto railMesh = [&](MeshBuilder& m) {
                vec3 ez(1, 0, 0), ey = dir1, ex = cross(ey, ez);
                m.setXf(basis(ex, ey, ez, {0, 0, 0}));
                m.roundedBox({0, 0, 0}, {0.05f * B, segLen * 0.5f, 0.05f * B}, 0.02f * B, 2);
            };
            int mT = mesh("tensioner_" + std::to_string(c), railMesh);
            int tn = add(PK_TENSIONER, "Chain Tensioner" + (dohc ? bankName(c) : std::string()), P_ENGINE, -1, Pose{mid1, {}}, mT, {ch});
            part(tn).installDir = {1, 0, 0}; part(tn).installDist = 0.1f;
            for (int k = 0; k < 2; ++k) {
                vec3 bp = mid1 + dir1 * ((k == 0 ? -0.35f : 0.35f) * segLen) + vec3(0.05f * B, 0, 0);
                int tb = add(PK_TENSIONER_BOLT, "Tensioner Bolt", P_ENGINE, -1, axisPose(bp, {1, 0, 0}), mBoltM6, {tn});
                part(tb).installDir = {1, 0, 0}; part(tb).installDist = 0.05f; part(tb).shadow = false;
                tensionerBolts.push_back(tb);
            }
            int mG = mesh("guide_" + std::to_string(c), railMesh);
            int gd = add(PK_CHAIN_GUIDE, "Chain Guide" + (dohc ? bankName(c) : std::string()), P_ENGINE, -1, Pose{mid2, {}}, mG, {ch});
            part(gd).installDir = {1, 0, 0}; part(gd).installDist = 0.1f; part(gd).mat = M_PLASTIC;
            guides.push_back(gd);
        }
        // timing cover hull
        std::vector<vec3> coverCirc;
        for (int c = 0; c < nChains; ++c)
            for (const vec3& cc : chainCircles[c]) coverCirc.push_back({cc.x, cc.y, cc.z + 0.12f * B});
        coverCirc.push_back({-Wrail * 0.5f + 0.02f * B, L.railY + 0.03f * B, 0.02f * B});
        coverCirc.push_back({Wrail * 0.5f - 0.02f * B, L.railY + 0.03f * B, 0.02f * B});
        coverCirc.push_back({0, -0.12f * B, 0.55f * B});
        std::vector<vec2> coverHull = circlesHull(coverCirc, 24);
        int mTCG = mesh("timing_cover_gasket", [&](MeshBuilder& m) { m.setXf(yzPlate()); m.extrudeConvex(coverHull, L.xFront, L.xFront + 0.0015f); });
        std::vector<int> tcgReq = tensionerBolts;
        tcgReq.insert(tcgReq.end(), guides.begin(), guides.end());
        tcgReq.insert(tcgReq.end(), pumpBolts.begin(), pumpBolts.end());
        int tcg = add(PK_TIMING_COVER_GASKET, "Timing Cover Gasket", P_ENGINE, -1, Pose{}, mTCG, tcgReq);
        part(tcg).installDir = {1, 0, 0}; part(tcg).installDist = 0.1f; part(tcg).shadow = false;
        int mTC = mesh("timing_cover", [&](MeshBuilder& m) {
            m.setXf(yzPlate());
            m.extrudeConvex(coverHull, L.xFront + 0.0015f, coverFront);
            m.setXf(translate({coverFront, 0, 0}) * axisX());
            m.cylinder(0.3f * B, 0, 0.02f * B, 24, false, true);
        });
        int tc = add(PK_TIMING_COVER, "Timing Cover", P_ENGINE, -1, Pose{}, mTC, {tcg});
        part(tc).installDir = {1, 0, 0}; part(tc).installDist = 0.18f; part(tc).animDur = 0.9f;
        std::vector<int> tcBolts;
        {
            vec2 cen(0, 0);
            for (const vec2& p : coverHull) cen = cen + p;
            cen = cen * (1.f / coverHull.size());
            int nbolts = std::min(12, std::max(7, (int)coverHull.size() / 6));
            float per = 0;
            std::vector<float> acc = {0};
            for (size_t i = 0; i < coverHull.size(); ++i) { per += length(coverHull[(i + 1) % coverHull.size()] - coverHull[i]); acc.push_back(per); }
            for (int k = 0; k < nbolts; ++k) {
                float target = per * (k + 0.5f) / nbolts;
                size_t i = 0;
                while (i + 1 < acc.size() && acc[i + 1] < target) ++i;
                vec2 a = coverHull[i % coverHull.size()], bb = coverHull[(i + 1) % coverHull.size()];
                float t = (target - acc[i]) / std::max(1e-6f, acc[i + 1] - acc[i]);
                vec2 p = a + (bb - a) * t;
                vec2 in = cen - p;
                float il = length(in);
                p = p + in * (0.06f * B / std::max(1e-6f, il));
                int id = add(PK_TIMING_COVER_BOLT, num("Timing Cover Bolt", k + 1), P_ENGINE, -1, axisPose({coverFront, p.y, p.x}, {1, 0, 0}), mBoltM6, {tc});
                part(id).installDir = {1, 0, 0}; part(id).installDist = 0.05f; part(id).shadow = false;
                tcBolts.push_back(id);
            }
        }
        int mFS = mesh("front_seal", [&](MeshBuilder& m) { m.setXf(axisX()); m.tube(0.3f * B, 0.21f * B, coverFront + 0.0f, coverFront + 0.03f * B, 24); });
        int fseal = add(PK_FRONT_SEAL, "Front Crank Seal", P_ENGINE, -1, Pose{}, mFS, {tc});
        part(fseal).installDir = {1, 0, 0}; part(fseal).installDist = 0.08f; part(fseal).shadow = false;
        float xp0 = coverFront + 0.04f * B, xp1 = coverFront + 0.34f * B, Rpul = 0.78f * B;
        int mPul = mesh("crank_pulley", [&](MeshBuilder& m) {
            std::vector<vec2> pr = {{0.2f * B, xp0}, {Rpul * 0.6f, xp0}, {Rpul * 0.6f, xp0 + 0.06f * B}, {Rpul, xp0 + 0.06f * B}};
            for (int k = 0; k < 5; ++k) {
                float y = xp0 + 0.08f * B + k * 0.04f * B;
                pr.push_back({Rpul, y});
                pr.push_back({Rpul - 0.02f * B, y + 0.02f * B});
            }
            pr.push_back({Rpul, xp1});
            pr.push_back({0.2f * B, xp1});
            m.setXf(axisX());
            m.lathe(pr, 40, 0, TAU, 35.f);
        });
        int pul = add(PK_CRANK_PULLEY, "Harmonic Balancer", P_CRANK, -1, Pose{}, mPul, {fseal});
        part(pul).installDir = {1, 0, 0}; part(pul).installDist = 0.14f;
        int mPB = mesh("bolt_pulley", [&](MeshBuilder& m) { boltGeom(m, 0.22f * B, 0.1f * B, 0.08f * B, 0.4f * B); });
        int pulB = add(PK_PULLEY_BOLT, "Crank Pulley Bolt", P_CRANK, -1, axisPose({xp1, 0, 0}, {1, 0, 0}), mPB, {pul});
        part(pulB).installDir = {1, 0, 0}; part(pulB).installDist = 0.1f; part(pulB).stages = 1; part(pulB).torqueStages[0] = S.pulleyNm;
        part(pulB).seqGroup = 300;
        // water pump on cover
        float ywp = (nb == 2 && S.layout == Layout::Vee) ? 1.35f * B : 1.05f * B;
        float zwp = S.layout == Layout::Vee ? 0.f : 0.25f * B * inS[0];
        if (S.layout == Layout::Boxer) { ywp = 0.65f * B; zwp = 0; }
        if (S.finned) { ywp = 0.9f * B; zwp = 0.f; }
        vec3 wpC(coverFront, ywp, zwp);
        int mWPG = mesh("wp_gasket", [&](MeshBuilder& m) { m.setXf(translate(wpC) * axisX()); m.tube(0.46f * B, 0.25f * B, 0.f, 0.0015f, 28); });
        int wpg = add(PK_WATER_PUMP_GASKET, "Water Pump Gasket", P_ENGINE, -1, Pose{}, mWPG, {tc});
        part(wpg).installDir = {1, 0, 0}; part(wpg).installDist = 0.08f; part(wpg).shadow = false;
        int mWP = mesh("water_pump", [&](MeshBuilder& m) {
            m.setXf(translate(wpC) * axisX());
            std::vector<vec2> pr = {{0.08f * B, 0.0015f}, {0.46f * B, 0.0015f}, {0.46f * B, 0.06f * B}, {0.3f * B, 0.12f * B}, {0.15f * B, 0.24f * B}, {0.08f * B, 0.24f * B}};
            m.lathe(pr, 32, 0, TAU, 30.f);
            m.setXf(translate(wpC + vec3(0.05f * B, 0.42f * B, 0)) * rotZ(0.4f));
            m.cylinder(0.09f * B, 0, 0.35f * B, 14, true, true);
        });
        int wp = add(PK_WATER_PUMP, "Water Pump", P_ENGINE, -1, Pose{}, mWP, {wpg});
        part(wp).installDir = {1, 0, 0}; part(wp).installDist = 0.12f;
        std::vector<int> wpBolts;
        for (int k = 0; k < 4; ++k) {
            float a = (k * 90.f + 45.f) * DEG;
            vec3 p = wpC + vec3(0.07f * B, 0.38f * B * std::cos(a), 0.38f * B * std::sin(a));
            int id = add(PK_WATER_PUMP_BOLT, num("Water Pump Bolt", k + 1), P_ENGINE, -1, axisPose(p, {1, 0, 0}), mBoltM6, {wp});
            part(id).installDir = {1, 0, 0}; part(id).installDist = 0.05f; part(id).shadow = false;
            wpBolts.push_back(id);
        }
        float xwp0 = coverFront + 0.25f * B, xwp1 = xp0 + 0.28f * B;
        int mWPP = mesh("wp_pulley", [&](MeshBuilder& m) {
            m.setXf(axisX());
            std::vector<vec2> pr = {{0.08f * B, xwp0}, {0.44f * B, xwp0}, {0.44f * B, xwp1}, {0.08f * B, xwp1}};
            m.lathe(pr, 32, 0, TAU, 30.f);
        });
        P.pulleys.push_back({wpC, {1, 0, 0}, 1.25f});
        int wpp = add(PK_WP_PULLEY, "Water Pump Pulley", P_PULLEY, 0, Pose{{0, wpC.y, wpC.z}, {}}, mWPP, wpBolts);
        part(wpp).installDir = {1, 0, 0}; part(wpp).installDist = 0.1f;
        // re-centre water pump pulley mesh around its axis: mesh built on axis x through origin, pose moves it
        // alternator
        float zAlt = (S.layout == Layout::Inline || S.layout == Layout::Single) ? inS[0] * (L.blockW * 0.5f + 0.6f * B) : -(Wrail * 0.5f + 0.75f * B);
        if (S.layout == Layout::Boxer) zAlt = 0.f;
        float yAlt = S.layout == Layout::Boxer ? 1.55f * B : 0.55f * B;
        if (S.layout == Layout::Vee) { yAlt = 0.9f * B; zAlt = -(Wrail * 0.5f + 0.55f * B); }
        vec3 altC(xp0, yAlt, zAlt);
        int mAlt = mesh("alternator", [&](MeshBuilder& m) {
            m.setXf(translate({0, altC.y, altC.z}) * axisX());
            std::vector<vec2> pr = {{0, xp0 - 1.05f * B}, {0.5f * B, xp0 - 1.05f * B}};
            for (int k = 0; k < 7; ++k) {
                float y = xp0 - 1.0f * B + k * 0.11f * B;
                pr.push_back({0.52f * B, y});
                pr.push_back({0.46f * B, y + 0.055f * B});
            }
            pr.push_back({0.5f * B, xp0 - 0.18f * B});
            pr.push_back({0.12f * B, xp0 - 0.12f * B});
            pr.push_back({0.12f * B, xp0 + 0.02f * B});
            pr.push_back({0.2f * B, xp0 + 0.02f * B});
            pr.push_back({0.2f * B, xp0 + 0.26f * B});
            pr.push_back({0, xp0 + 0.26f * B});
            m.lathe(pr, 28, 0, TAU, 30.f);
        });
        int alt = add(PK_ALTERNATOR, "Alternator", P_ENGINE, -1, Pose{}, mAlt, {tc});
        part(alt).installDir = {0, 0, zAlt >= 0 ? 1.f : -1.f}; part(alt).installDist = 0.18f;
        if (S.layout == Layout::Boxer) part(alt).installDir = {0, 1, 0};
        std::vector<vec3> beltC = {{0, 0, Rpul}, {wpC.z, wpC.y, 0.44f * B}, {altC.z, altC.y, 0.2f * B}};
        std::vector<vec2> beltHull = circlesHull(beltC, 40);
        int mBelt = mesh("acc_belt", [&](MeshBuilder& m) {
            m.setXf(basis({0, 0, 1}, {0, 1, 0}, {-1, 0, 0}, {0, 0, 0}));
            float xb = xp0 + 0.18f * B;
            m.band(beltHull, -(xb + 0.1f * B), -(xb - 0.1f * B), 0.025f * B);
        });
        int belt = add(PK_ACC_BELT, "Serpentine Belt", P_ENGINE, -1, Pose{}, mBelt, {pulB, wpp, alt});
        part(belt).installDir = {1, 0, 0}; part(belt).installDist = 0.12f; part(belt).shadow = false;
        // thermostat
        int bT = 0;
        vec3 thP = bankToEngine(bT, {bx1[bT] - 0.25f * B, P.yH0 + 0.75f * L.headH, inS[bT] * (L.headW * 0.5f + 0.02f * B)});
        vec3 thD = bankDir(bT, {0, 0.6f, inS[bT]});
        int mTh = mesh("thermostat", [&](MeshBuilder& m) {
            m.cylinder(0.22f * B, 0, 0.12f * B, 20, true, true);
            m.setXf(translate({0, 0.12f * B, 0}));
            m.cylinder(0.13f * B, 0, 0.35f * B, 16, true, true);
        });
        int thermo = add(PK_THERMOSTAT, "Thermostat Housing", P_ENGINE, -1, axisPose(thP, thD), mTh, {headInstall[bT]});
        part(thermo).installDir = normalize(thD); part(thermo).installDist = 0.08f;

        // ---- flywheel
        float xf1 = L.xRear - 0.12f * B, xf0 = xf1 - 0.12f * B, Rf = 1.85f * B;
        if (S.finned) { xf1 = -(L.pitch * 0.5f + 0.1f * B) - 0.01f; xf0 = xf1 - 0.12f * B; Rf = 1.25f * B; }
        int mFW = mesh("flywheel", [&](MeshBuilder& m) {
            m.setXf(axisX());
            std::vector<vec2> pr = {{0.15f * B, xf0}, {Rf - 0.03f * B, xf0}, {Rf - 0.03f * B, xf1}, {0.62f * B, xf1}, {0.62f * B, xf1 - 0.03f * B},
                                    {0.15f * B, xf1 - 0.03f * B}};
            m.lathe(pr, 56, 0, TAU, 20.f);
            m.gear(Rf - 0.03f * B, Rf + 0.012f, 110, xf0 + 0.01f * B, xf0 + 0.09f * B, Rf - 0.04f * B);
        });
        int fw = add(PK_FLYWHEEL, "Flywheel", P_CRANK, -1, Pose{}, mFW, {rearSeal});
        part(fw).installDir = {-1, 0, 0}; part(fw).installDist = 0.16f; part(fw).animDur = 0.9f;
        int mFB = mesh("bolt_flywheel", [&](MeshBuilder& m) { boltGeom(m, 0.15f * B, 0.07f * B, 0.05f * B, 0.25f * B); });
        std::vector<int> fwBolts;
        int star[6] = {0, 3, 1, 4, 2, 5};
        for (int k = 0; k < 6; ++k) {
            int pos = star[k];
            float a = pos * 60.f * DEG;
            vec3 p(xf0, 0.42f * B * std::cos(a), 0.42f * B * std::sin(a));
            int id = add(PK_FLYWHEEL_BOLT, num("Flywheel Bolt", k + 1), P_CRANK, -1, axisPose(p, {-1, 0, 0}), mFB, {fw});
            PartInst& pb = part(id);
            pb.installDir = {-1, 0, 0}; pb.installDist = 0.08f; pb.stages = 1; pb.torqueStages[0] = S.flywheelNm;
            pb.seqGroup = 2; pb.seqIndex = k; pb.shadow = false;
            fwBolts.push_back(id);
        }
        // starter
        float zSt = (S.layout == Layout::Inline || S.layout == Layout::Single) ? exS[0] * (Wrail * 0.5f + 0.35f * B) : (Wrail * 0.5f + 0.4f * B);
        if (S.layout == Layout::Boxer) zSt = L.r + 0.34f * B + 0.4f * B;
        vec3 stC(xf0, L.railY + 0.3f * B, zSt);
        int mSt = mesh("starter", [&](MeshBuilder& m) {
            m.setXf(translate({0, stC.y, stC.z}) * axisX());
            std::vector<vec2> pr = {{0, xf0 - 0.02f}, {0.12f * B, xf0 - 0.02f}, {0.12f * B, xf0 + 0.15f * B}, {0.34f * B, xf0 + 0.2f * B},
                                    {0.34f * B, xf0 + 1.2f * B}, {0.28f * B, xf0 + 1.3f * B}, {0, xf0 + 1.3f * B}};
            m.lathe(pr, 28, 0, TAU, 30.f);
            m.setXf(translate({0, stC.y + 0.36f * B, stC.z}) * axisX());
            m.cylinder(0.17f * B, xf0 + 0.25f * B, xf0 + 0.8f * B, 18, true, true);
        });
        int starter = add(PK_STARTER, "Starter Motor", P_ENGINE, -1, Pose{}, mSt, fwBolts);
        part(starter).installDir = {0, 0, zSt >= 0 ? 1.f : -1.f}; part(starter).installDist = 0.2f; part(starter).mat = M_BOLT_BLACK;
        std::vector<int> stBolts;
        for (int k = 0; k < 2; ++k) {
            vec3 p(xf0 + 0.2f * B, stC.y + (k == 0 ? 0.38f : -0.38f) * B, stC.z);
            int id = add(PK_STARTER_BOLT, num("Starter Bolt", k + 1), P_ENGINE, -1, axisPose(p, {1, 0, 0}), mBoltM8, {starter});
            part(id).installDir = {1, 0, 0}; part(id).installDist = 0.06f; part(id).shadow = false;
            stBolts.push_back(id);
        }

        // ---- valve covers, ignition, fuel
        std::vector<int> covers(nb);
        float vcTop = P.yH0 + L.headH + (dohc ? 0.46f : 0.38f) * B;
        for (int b = 0; b < nb; ++b) {
            std::string bn = bankName(b);
            float x0 = bx0[b] - 0.06f * B, x1 = bx1[b] + 0.06f * B, hw = L.headW * 0.5f;
            float yT = P.yH0 + L.headH;
            int mVG = mesh("vc_gasket_" + std::to_string(b), [&](MeshBuilder& m) {
                m.setXf(L.banks[b].frame);
                m.rectFrame(x0, x1, -hw, hw, x0 + 0.05f * B, x1 - 0.05f * B, -hw + 0.05f * B, hw - 0.05f * B, yT, yT + 0.002f);
            });
            std::vector<int> vgReq;
            if (dohc) { vgReq = camCapBolts[b]; vgReq.push_back(chains[b]); }
            else { vgReq = rockerBolts[b]; vgReq.push_back(chains[0]); }
            int vg = add(PK_VC_GASKET, "Valve Cover Gasket" + bn, P_ENGINE, -1, Pose{}, mVG, vgReq);
            part(vg).bank = (int8_t)b; part(vg).installDir = L.banks[b].u; part(vg).installDist = 0.1f; part(vg).shadow = false;
            int mVC = mesh("valve_cover_" + std::to_string(b), [&](MeshBuilder& m) {
                m.setXf(L.banks[b].frame);
                float y0 = yT + 0.002f;
                m.roundedBox({(x0 + x1) * 0.5f, (y0 + vcTop) * 0.5f, 0}, {(x1 - x0) * 0.5f, (vcTop - y0) * 0.5f, hw}, 0.09f * B, 4);
                m.roundedBox({(x0 + x1) * 0.5f, y0 + 0.03f * B, 0}, {(x1 - x0) * 0.5f + 0.02f * B, 0.03f * B, hw + 0.02f * B}, 0.015f * B, 2);
                for (int k = 0; k < 4; ++k) {
                    float zr = (k - 1.5f) * 0.26f * hw;
                    if (dohc && std::fabs(zr) < 0.2f * B) continue;
                    m.roundedBox({(x0 + x1) * 0.5f, vcTop + 0.012f * B, zr}, {(x1 - x0) * 0.42f, 0.02f * B, 0.025f * B}, 0.012f * B, 2);
                }
                if (b == 0) {
                    m.setXf(L.banks[b].frame * translate({x1 - 0.5f * B, vcTop, (dohc ? 0.6f : 0.f) * hw}));
                    m.cylinder(0.22f * B, -0.02f, 0.1f * B, 20, false, true);
                }
            });
            int vc = add(PK_VALVE_COVER, "Valve Cover" + bn, P_ENGINE, -1, Pose{}, mVC, {vg});
            part(vc).bank = (int8_t)b; part(vc).installDir = L.banks[b].u; part(vc).installDist = 0.18f; part(vc).animDur = 0.8f;
            covers[b] = vc;
            int perSide = cpb + 1;
            for (int s = -1; s <= 1; s += 2)
                for (int i = 0; i < perSide; ++i) {
                    float x = x0 + 0.1f * B + (x1 - x0 - 0.2f * B) * i / std::max(1, perSide - 1);
                    vec3 bp = bankToEngine(b, {x, yT + 0.065f * B, s * (hw + 0.005f)});
                    int id = add(PK_VC_BOLT, "Valve Cover Bolt" + bn, P_ENGINE, -1, axisPose(bp, L.banks[b].u), mBoltM6, {vc});
                    part(id).bank = (int8_t)b; part(id).installDir = L.banks[b].u; part(id).installDist = 0.05f; part(id).shadow = false;
                }
        }
        // plugs / coils / injectors
        int mPlugC = mesh("plug_ceramic", [&](MeshBuilder& m) {
            std::vector<vec2> pr = {{0, 0.33f * B}, {0.09f * B, 0.33f * B}, {0.07f * B, 0.45f * B}, {0.07f * B, 0.62f * B}, {0.055f * B, 0.66f * B},
                                    {0.035f * B, 0.68f * B}, {0.035f * B, 0.76f * B}, {0, 0.76f * B}};
            m.lathe(pr, 18, 0, TAU, 40.f);
        });
        int mPlugS = mesh("plug_steel", [&](MeshBuilder& m) {
            m.threaded(0.06f * B, 0.008f * B, 0.018f * B, 0.0f, 0.2f * B, 12);
            m.hexPrism(0.2f * B, 0.21f * B, 0.33f * B, 0.01f * B);
        });
        int mCoil = mesh("coil_cop", [&](MeshBuilder& m) {
            float len = vcTop - (P.yH0 + 0.76f * B) + 0.12f * B;
            m.cylinder(0.11f * B, 0, len, 18, true, true);
            m.roundedBox({0, len + 0.12f * B, 0.08f * B}, {0.15f * B, 0.12f * B, 0.25f * B}, 0.03f * B, 2);
        });
        int mInjD = mesh("injector_diesel", [&](MeshBuilder& m) {
            std::vector<vec2> pr = {{0, 0}, {0.04f * B, 0}, {0.06f * B, 0.1f * B}, {0.09f * B, 0.12f * B}, {0.09f * B, 1.3f * B}, {0.13f * B, 1.35f * B},
                                    {0.13f * B, 1.55f * B}, {0.06f * B, 1.62f * B}, {0, 1.62f * B}};
            m.lathe(pr, 18, 0, TAU, 35.f);
        });
        int mGlow = mesh("glow_plug", [&](MeshBuilder& m) {
            m.cylinder(0.022f * B, 0, 0.25f * B, 10, true, false);
            m.threaded(0.05f * B, 0.006f * B, 0.016f * B, 0.25f * B, 0.4f * B, 10);
            m.hexPrism(0.13f * B, 0.4f * B, 0.5f * B, 0.006f * B);
            m.cylinder(0.02f * B, 0.5f * B, 0.6f * B, 8, false, true);
        });
        std::vector<int> injectors(n, -1);
        for (int ci = 0; ci < n; ++ci) {
            int b = L.cyl[ci].bank;
            std::string cn = cylName(ci);
            if (!diesel) {
                vec3 pos, ax;
                if (dohc) { pos = {L.cyl[ci].x, P.yH0 + 0.004f, 0}; ax = {0, 1, 0}; }
                else { pos = {L.cyl[ci].x - 0.05f * B, P.yH0 + 0.2f * L.headH, exS[b] * (L.headW * 0.5f - 0.02f * B)}; ax = normalize(vec3(0, 0.7f, exS[b])); }
                P.plugTip.push_back(pos);
                vec3 pe = bankToEngine(b, pos), ae = bankDir(b, ax);
                Pose ps = axisPose(pe, ae);
                int pl = add(PK_SPARK_PLUG, "Spark Plug" + cn, P_ENGINE, -1, ps, mPlugC, {headInstall[b]});
                part(pl).mesh2 = mPlugS; part(pl).mat2 = M_STEEL_POLISH; part(pl).cyl = (int8_t)ci;
                part(pl).installDir = ae; part(pl).installDist = 0.12f; part(pl).spin = 6; part(pl).stages = 1; part(pl).torqueStages[0] = 25.f;
                part(pl).seqGroup = 400 + ci; part(pl).shadow = false;
                if (dohc) {
                    int co = add(PK_COIL, "Ignition Coil" + cn, P_ENGINE, -1, axisPose(bankToEngine(b, {L.cyl[ci].x, P.yH0 + 0.76f * B, 0}), L.banks[b].u), mCoil,
                                 {pl, covers[b]});
                    part(co).installDir = L.banks[b].u; part(co).installDist = 0.12f; part(co).cyl = (int8_t)ci;
                } else {
                    vec3 cp = bankToEngine(b, {L.cyl[ci].x, vcTop - 0.1f * B, exS[b] * (L.headW * 0.5f + 0.12f * B)});
                    vec3 pTop = pe + ae * (0.78f * B);
                    int mC2 = mesh("coil_ohv_" + std::to_string(ci), [&](MeshBuilder& m) {
                        m.roundedBox(cp, {0.2f * B, 0.14f * B, 0.06f * B}, 0.03f * B, 2);
                        std::vector<vec3> path = catmull({cp - L.banks[b].u * (0.1f * B), (cp + pTop) * 0.5f + L.banks[b].w * (exS[b] * 0.12f * B), pTop}, 6);
                        m.sweepTube(path, 0.035f * B, 8, true);
                    });
                    int co = add(PK_COIL, "Coil & Lead" + cn, P_ENGINE, -1, Pose{}, mC2, {pl, covers[b]});
                    part(co).installDir = L.banks[b].w * exS[b]; part(co).installDist = 0.1f; part(co).cyl = (int8_t)ci;
                }
            } else {
                vec3 pos(L.cyl[ci].x, P.yH0 + 0.004f, 0);
                P.plugTip.push_back(pos);
                int inj = add(PK_INJECTOR, "Injector" + cn, P_ENGINE, -1, axisPose(bankToEngine(b, pos), L.banks[b].u), mInjD, {covers[b]});
                part(inj).installDir = L.banks[b].u; part(inj).installDist = 0.14f; part(inj).cyl = (int8_t)ci; part(inj).mat = M_ALU_MACH;
                injectors[ci] = inj;
                vec3 gp(L.cyl[ci].x + 0.25f * B, P.yH0 + 0.1f * B, inS[b] * 0.3f * B);
                vec3 ga = normalize(vec3(0, 1.f, inS[b] * 1.6f));
                int gl = add(PK_GLOW_PLUG, "Glow Plug" + cn, P_ENGINE, -1, axisPose(bankToEngine(b, gp), bankDir(b, ga)), mGlow, {headInstall[b]});
                part(gl).installDir = bankDir(b, ga); part(gl).installDist = 0.1f; part(gl).cyl = (int8_t)ci; part(gl).shadow = false;
            }
        }

        // ---- exhaust
        std::vector<int> exhManifolds;
        for (int b = 0; b < nb; ++b) {
            std::string bn = bankName(b);
            float s = exS[b];
            float yP = P.yH0 + 0.32f * L.headH, hw = L.headW * 0.5f + 0.035f * B;
            int mEG = mesh("exh_gasket_" + std::to_string(b), [&](MeshBuilder& m) {
                m.setXf(L.banks[b].frame * sidePlate(s));
                for (int ci : L.banks[b].cyls) {
                    float xc = L.cyl[ci].x;
                    float za = -s * (P.yH0 + 0.08f * L.headH), zb = -s * (P.yH0 + 0.56f * L.headH);
                    m.plateWithHole(xc - 0.46f * B, xc + 0.46f * B, std::min(za, zb), std::max(za, zb), xc, -s * yP, 0.18f * B, 0, TAU, hw, hw + 0.002f, 24, 15);
                }
            });
            int eg = add(PK_EXH_GASKET, "Exhaust Gasket" + bn, P_ENGINE, -1, Pose{}, mEG, {headInstall[b]});
            part(eg).bank = (int8_t)b; part(eg).installDir = bankDir(b, {0, 0, s}); part(eg).installDist = 0.1f; part(eg).shadow = false;
            vec3 o = bankDir(b, {0, 0, s});
            vec3 down(0, -1, 0);
            if (S.layout == Layout::Boxer) down = vec3(-1, 0, 0) * 0.3f + vec3(0, -1, 0) * 0.2f;
            std::vector<vec3> ports;
            for (int ci : L.banks[b].cyls) ports.push_back(bankToEngine(b, {L.cyl[ci].x, yP, hw + 0.002f}));
            vec3 avg(0, 0, 0);
            for (auto& p : ports) avg += p;
            avg = avg / (float)ports.size();
            vec3 coll = avg + o * (0.75f * B) + normalize(down) * (1.05f * B) + vec3(-0.15f * L.blockLen, 0, 0);
            if (S.finned) coll = avg + o * (0.8f * B) + vec3(0.6f * B, -1.2f * B, 0);
            vec3 outlet = coll + normalize(down) * (0.6f * B) + vec3(-0.9f * B, 0, 0);
            int mEM = mesh("exh_manifold_" + std::to_string(b), [&](MeshBuilder& m) {
                for (size_t k = 0; k < ports.size(); ++k) {
                    vec3 p0 = ports[k];
                    vec3 p1 = p0 + o * (0.32f * B);
                    vec3 p2 = p1 + o * (0.25f * B) + normalize(down) * (0.45f * B);
                    float lenExtra = S.unequalHeaders > 0.5f ? (k % 2 ? 0.4f : 0.f) * B : 0.f;
                    vec3 p3 = (p2 + coll) * 0.5f + normalize(down) * (0.2f * B + lenExtra);
                    std::vector<vec3> path = catmull({p0, p1, p2, p3, coll}, 6);
                    m.sweepTube(path, 0.15f * B, 14, false);
                    // flange
                    m.setXf(basis({1, 0, 0}, o, cross({1, 0, 0}, o), p0));
                    m.roundedBox({0, 0.02f * B, 0}, {0.42f * B, 0.02f * B, 0.25f * B}, 0.012f * B, 2);
                    m.resetXf();
                }
                std::vector<vec3> cpath = catmull({coll, coll + normalize(down) * (0.3f * B) + vec3(-0.3f * B, 0, 0), outlet}, 6);
                m.sweepTube(cpath, 0.24f * B, 16, true);
                m.setXf(translate(coll));
                m.sphere(0.27f * B, 16, 10);
            });
            P.exhaustOutlet.push_back(outlet);
            int em = add(PK_EXH_MANIFOLD, "Exhaust Header" + bn, P_ENGINE, -1, Pose{}, mEM, {eg});
            part(em).bank = (int8_t)b; part(em).installDir = o; part(em).installDist = 0.22f; part(em).animDur = 0.9f;
            exhManifolds.push_back(em);
            for (int ci : L.banks[b].cyls)
                for (int k = 0; k < 2; ++k) {
                    vec3 np = bankToEngine(b, {L.cyl[ci].x + (k == 0 ? -0.36f : 0.36f) * B, yP, hw + 0.04f * B});
                    int id = add(PK_EXH_NUT, "Exhaust Nut" + bn, P_ENGINE, -1, axisPose(np, o), mNut, {em});
                    part(id).bank = (int8_t)b; part(id).installDir = o; part(id).installDist = 0.05f; part(id).shadow = false;
                }
        }
        int turboPart = -1;
        vec3 tbIn;
        if (turbo) {
            vec3 o = P.exhaustOutlet[0];
            vec3 tC = o + vec3(0.2f * B, 0.2f * B, exS[0] * 0.4f * B);
            int mTu = mesh("turbo", [&](MeshBuilder& m) {
                m.setXf(translate(tC) * axisX());
                std::vector<vec2> pr = {{0, -0.35f * B}, {0.55f * B, -0.35f * B}, {0.62f * B, -0.25f * B}, {0.62f * B, -0.05f * B}, {0.25f * B, 0}};
                m.lathe(pr, 28, 0, TAU, 35.f);
                std::vector<vec2> pr2 = {{0.25f * B, 0}, {0.2f * B, 0.1f * B}, {0.2f * B, 0.18f * B}, {0.6f * B, 0.24f * B}, {0.68f * B, 0.36f * B},
                                         {0.62f * B, 0.5f * B}, {0.32f * B, 0.55f * B}, {0.32f * B, 0.75f * B}, {0, 0.75f * B}};
                m.lathe(pr2, 28, 0, TAU, 35.f);
                m.resetXf();
                std::vector<vec3> dp = catmull({tC + vec3(-0.35f * B, 0, 0), tC + vec3(-0.6f * B, -0.4f * B, 0), tC + vec3(-1.0f * B, -0.9f * B, 0)}, 6);
                m.sweepTube(dp, 0.2f * B, 14, true);
            });
            turboPart = add(PK_TURBO, "Turbocharger", P_ENGINE, -1, Pose{}, mTu, exhManifolds);
            part(turboPart).installDir = {0, 0, exS[0]}; part(turboPart).installDist = 0.2f;
            tbIn = tC + vec3(0.75f * B, 0, 0);
            P.exhaustOutlet[0] = tC + vec3(-1.0f * B, -0.9f * B, 0);
        }

        // ---- intake
        std::vector<int> intakeGaskets;
        std::vector<vec3> iports, iouts;
        for (int b = 0; b < nb; ++b) {
            float s = inS[b];
            float yP = P.yH0 + 0.40f * L.headH, hw = L.headW * 0.5f + 0.035f * B;
            int mIG = mesh("int_gasket_" + std::to_string(b), [&](MeshBuilder& m) {
                m.setXf(L.banks[b].frame * sidePlate(s));
                for (int ci : L.banks[b].cyls) {
                    float xc = L.cyl[ci].x;
                    float za = -s * (P.yH0 + 0.14f * L.headH), zb = -s * (P.yH0 + 0.66f * L.headH);
                    m.plateWithHole(xc - 0.46f * B, xc + 0.46f * B, std::min(za, zb), std::max(za, zb), xc, -s * yP, 0.2f * B, 0, TAU, hw, hw + 0.002f, 24, 15);
                }
            });
            int ig = add(PK_INTAKE_GASKET, "Intake Gasket" + bankName(b), P_ENGINE, -1, Pose{}, mIG, {headInstall[b]});
            part(ig).bank = (int8_t)b; part(ig).installDir = bankDir(b, {0, 0, s}); part(ig).installDist = 0.1f; part(ig).shadow = false;
            intakeGaskets.push_back(ig);
            for (int ci : L.banks[b].cyls) {
                iports.push_back(bankToEngine(b, {L.cyl[ci].x, yP, hw + 0.002f}));
                iouts.push_back(bankDir(b, {0, 0, s}));
            }
        }
        vec3 avgP(0, 0, 0), avgO(0, 0, 0);
        for (size_t k = 0; k < iports.size(); ++k) { avgP += iports[k]; avgO += iouts[k]; }
        avgP = avgP / (float)iports.size();
        avgO = avgO / (float)iouts.size();
        if (length(avgO) < 0.2f) avgO = {0, 1, 0};
        vec3 plen = avgP + normalize(avgO) * (1.1f * B) + vec3(0, 0.7f * B, 0);
        if (S.layout == Layout::Vee) plen = avgP + vec3(0, 1.15f * B, 0);
        if (S.layout == Layout::Boxer) plen = avgP + vec3(0, 1.0f * B, 0);
        if (S.finned) plen = avgP + normalize(avgO) * (0.9f * B) + vec3(0.3f * B, 0.4f * B, 0);
        float plenR = std::min(0.5f * B, 0.12f);
        float plx0 = L.xRear + 0.1f * B, plx1 = L.xFront - 0.1f * B;
        if (S.finned) { plx0 = -0.3f * B; plx1 = 0.4f * B; }
        int mIM = mesh("intake_manifold", [&](MeshBuilder& m) {
            for (size_t k = 0; k < iports.size(); ++k) {
                vec3 p0 = iports[k], o = iouts[k];
                vec3 p1 = p0 + o * (0.3f * B);
                vec3 tgt(p0.x, plen.y, plen.z);
                vec3 p2 = p1 + o * (0.3f * B) + vec3(0, 0.45f * B, 0);
                std::vector<vec3> path = catmull({p0, p1, p2, (p2 + tgt) * 0.5f + vec3(0, 0.15f * B, 0), tgt}, 6);
                m.sweepTube(path, 0.16f * B, 14, false);
                m.setXf(basis({1, 0, 0}, o, cross({1, 0, 0}, o), p0));
                m.roundedBox({0, 0.02f * B, 0}, {0.44f * B, 0.02f * B, 0.27f * B}, 0.012f * B, 2);
                m.resetXf();
            }
            m.setXf(translate({0, plen.y, plen.z}) * axisX());
            std::vector<vec2> pr = {{0, plx0 - 0.02f}, {plenR * 0.8f, plx0 - 0.02f}, {plenR, plx0}, {plenR, plx1}, {plenR * 0.75f, plx1 + 0.03f}, {0.3f * B, plx1 + 0.05f},
                                    {0.3f * B, plx1 + 0.12f}, {0, plx1 + 0.12f}};
            m.lathe(pr, 28, 0, TAU, 35.f);
        });
        std::vector<int> imReq = intakeGaskets;
        int im = add(PK_INTAKE_MANIFOLD, "Intake Manifold", P_ENGINE, -1, Pose{}, mIM, imReq);
        part(im).installDir = normalize(avgO + vec3(0, 0.5f, 0)); part(im).installDist = 0.22f; part(im).animDur = 0.9f;
        part(im).mat = S.layout == Layout::Vee || S.finned ? M_ALU_CAST : M_PLASTIC;
        for (size_t k = 0; k < iports.size(); ++k)
            for (int j = 0; j < 2; ++j) {
                vec3 bp = iports[k] + iouts[k] * (0.045f * B) + vec3((j == 0 ? -0.36f : 0.36f) * B, 0, 0);
                int id = add(PK_INTAKE_BOLT, "Intake Manifold Bolt", P_ENGINE, -1, axisPose(bp, iouts[k]), mBoltM6, {im});
                part(id).installDir = iouts[k]; part(id).installDist = 0.05f; part(id).shadow = false;
            }
        vec3 tbC(plx1 + 0.12f, plen.y, plen.z);
        int mTB = mesh("throttle_body", [&](MeshBuilder& m) {
            m.setXf(translate({0, tbC.y, tbC.z}) * axisX());
            m.tube(0.36f * B, 0.27f * B, tbC.x, tbC.x + 0.35f * B, 24);
            m.resetXf();
            m.roundedBox(tbC + vec3(0.17f * B, 0.0f, 0.36f * B), {0.12f * B, 0.15f * B, 0.08f * B}, 0.03f * B, 2);
            m.setXf(translate(tbC + vec3(0.17f * B, 0, 0)) * rotZ(0.25f));
            m.cylinder(0.26f * B, -0.006f, 0.006f, 20, true, true);
        });
        std::vector<int> tbReq = {im};
        if (turboPart >= 0) tbReq.push_back(turboPart);
        int tb = add(PK_THROTTLE_BODY, "Throttle Body", P_ENGINE, -1, Pose{}, mTB, tbReq);
        part(tb).installDir = {1, 0, 0}; part(tb).installDist = 0.12f;
        (void)tbIn;
        // fuel
        if (!diesel) {
            std::vector<std::vector<int>> bankInj(nb);
            size_t k = 0;
            std::vector<vec3> injTops(n);
            int mInj = mesh("injector_petrol", [&](MeshBuilder& m) {
                std::vector<vec2> pr = {{0, 0}, {0.05f * B, 0}, {0.07f * B, 0.08f * B}, {0.12f * B, 0.12f * B}, {0.12f * B, 0.5f * B}, {0.09f * B, 0.55f * B},
                                        {0.09f * B, 0.68f * B}, {0, 0.68f * B}};
                m.lathe(pr, 16, 0, TAU, 35.f);
            });
            for (int b = 0; b < nb; ++b)
                for (int ci : L.banks[b].cyls) {
                    vec3 p0 = iports[k], o = iouts[k];
                    ++k;
                    vec3 ip = p0 + o * (0.55f * B) + vec3(0, 0.32f * B, 0);
                    vec3 ia = normalize(o * 0.6f + vec3(0, 1, 0));
                    if (S.layout == Layout::Boxer) ia = normalize(o * 0.3f + vec3(0, 0, -p0.z));
                    int inj = add(PK_INJECTOR, "Injector" + cylName(ci), P_ENGINE, -1, axisPose(ip, ia), mInj, {im});
                    part(inj).installDir = ia; part(inj).installDist = 0.1f; part(inj).cyl = (int8_t)ci; part(inj).mat = M_PLASTIC; part(inj).shadow = false;
                    bankInj[b].push_back(inj);
                    injTops[ci] = ip + ia * (0.66f * B);
                }
            for (int b = 0; b < nb; ++b) {
                std::vector<vec3> tops;
                for (int ci : L.banks[b].cyls) tops.push_back(injTops[ci]);
                std::sort(tops.begin(), tops.end(), [](const vec3& a, const vec3& c) { return a.x < c.x; });
                vec3 a = tops.front() - vec3(0.4f * B, 0, 0), c = tops.back() + vec3(0.4f * B, 0, 0);
                int mFR = mesh("fuel_rail_" + std::to_string(b), [&](MeshBuilder& m) {
                    m.sweepTube({a, c}, 0.11f * B, 14, true);
                    for (const vec3& t : tops) { m.setXf(translate(t)); m.cylinder(0.12f * B, -0.06f * B, 0.08f * B, 14, true, true); m.resetXf(); }
                });
                int fr = add(PK_FUEL_RAIL, "Fuel Rail" + bankName(b), P_ENGINE, -1, Pose{}, mFR, bankInj[b]);
                part(fr).installDir = {0, 1, 0}; part(fr).installDist = 0.1f; part(fr).mat = M_ALU_MACH;
                for (int j = 0; j < 2; ++j) {
                    vec3 bp = (j == 0 ? a : c) + vec3(0, 0.12f * B, 0);
                    int id = add(PK_FUEL_RAIL_BOLT, "Fuel Rail Bolt", P_ENGINE, -1, axisPose(bp, {0, 1, 0}), mBoltM6, {fr});
                    part(id).installDir = {0, 1, 0}; part(id).installDist = 0.05f; part(id).shadow = false;
                }
            }
        } else {
            std::vector<vec3> tops;
            for (int ci = 0; ci < n; ++ci) tops.push_back(bankToEngine(L.cyl[ci].bank, {L.cyl[ci].x, P.yH0 + 1.6f * B, 0}));
            vec3 railY = vec3(0, 0.35f * B, 0) + L.banks[0].w * (inS[0] * 0.55f * B);
            vec3 a = tops.back() + railY - vec3(0.3f * B, 0, 0), c = tops.front() + railY + vec3(0.3f * B, 0, 0);
            int mCR = mesh("common_rail", [&](MeshBuilder& m) {
                m.sweepTube({a, c}, 0.12f * B, 14, true);
                for (const vec3& t : tops) {
                    vec3 rp(t.x, a.y, a.z);
                    std::vector<vec3> path = catmull({rp, (rp + t) * 0.5f + vec3(0, 0.15f * B, 0), t}, 6);
                    m.sweepTube(path, 0.025f * B, 8, false);
                }
            });
            int fr = add(PK_FUEL_RAIL, "Common Rail", P_ENGINE, -1, Pose{}, mCR, injectors);
            part(fr).installDir = {0, 1, 0}; part(fr).installDist = 0.12f;
            for (int j = 0; j < 2; ++j) {
                vec3 bp = (j == 0 ? a : c) + vec3(0, 0.12f * B, 0);
                int id = add(PK_FUEL_RAIL_BOLT, "Rail Bolt", P_ENGINE, -1, axisPose(bp, {0, 1, 0}), mBoltM6, {fr});
                part(id).installDir = {0, 1, 0}; part(id).installDist = 0.05f; part(id).shadow = false;
            }
        }
        // ---- small lubrication extras
        vec3 fp = filterPos();
        int mOF = mesh("oil_filter", [&](MeshBuilder& m) {
            std::vector<vec2> pr = {{0, 0.0f}, {0.34f * B, 0}, {0.36f * B, 0.03f * B}};
            for (int k = 0; k < 10; ++k) {
                float y = 0.06f * B + k * 0.075f * B;
                pr.push_back({0.37f * B, y});
                pr.push_back({0.355f * B, y + 0.035f * B});
            }
            pr.push_back({0.37f * B, 0.86f * B});
            pr.push_back({0.32f * B, 0.92f * B});
            pr.push_back({0, 0.93f * B});
            m.lathe(pr, 28, 0, TAU, 40.f);
        });
        int oilF = add(PK_OIL_FILTER, "Oil Filter", P_ENGINE, -1, axisPose(fp, {0, 0, -1}), mOF, {P.block});
        part(oilF).installDir = {0, 0, -1}; part(oilF).installDist = 0.12f; part(oilF).spin = 3;
        vec3 dsBase(L.xFront - 0.2f * L.blockLen, L.railY + 0.1f * B, Wrail * 0.5f + 0.03f);
        if (S.finned) dsBase = vec3(0.3f * B, L.railY + 0.15f * B, L.r + 0.5f * B);
        int mDS = mesh("dipstick", [&](MeshBuilder& m) {
            vec3 top = dsBase + vec3(0, L.deck * 1.0f + 0.4f * B, 0.25f * B);
            std::vector<vec3> path = catmull({dsBase, dsBase + vec3(0, 0.6f * B, 0.06f * B), top}, 8);
            m.sweepTube(path, 0.035f * B, 8, true);
            m.setXf(translate(top) * rotX(PI * 0.5f));
            m.tube(0.14f * B, 0.08f * B, -0.02f * B, 0.02f * B, 18);
        });
        int ds = add(PK_DIPSTICK, "Dipstick", P_ENGINE, -1, Pose{}, mDS, {pan});
        part(ds).installDir = {0, 1, 0}; part(ds).installDist = 0.25f; part(ds).shadow = false;

        // ---- finalize: dependents & depth
        P.dependents.assign(P.parts.size(), {});
        for (size_t i = 0; i < P.parts.size(); ++i)
            for (int r : P.parts[i].req) P.dependents[r].push_back((int)i);
        for (size_t i = 0; i < P.parts.size(); ++i) {
            int d = 0;
            for (int r : P.parts[i].req) d = std::max(d, P.parts[r].depth + 1);
            P.parts[i].depth = d;
        }

        buildEnvironment();
    }

    // ------------------------------------------------------------ world props
    void buildEnvironment() {
        float floorY = -0.86f;
        float xFw0 = L.xRear - 0.24f * B;
        float xPlate = xFw0 - 0.06f;
        float Rf = 1.85f * B + 0.03f;
        P.meshStandId = mesh("stand_head", [&](MeshBuilder& m) {
            m.setXf(axisX());
            m.cylinder(0.07f, xPlate - 0.012f, xPlate + 0.012f, 28, true, true);
            m.resetXf();
            float yT = std::min(L.deck * 0.6f, 0.16f), yB = L.railY + 0.02f;
            float zW = std::max(L.blockW, Wrail) * 0.5f - 0.01f;
            for (int k = 0; k < 4; ++k) {
                float y = k < 2 ? yT : yB;
                float z = (k % 2 ? 1.f : -1.f) * zW;
                vec3 corner(L.xRear, y, z);
                vec3 dir = normalize(vec3(0, y, z));
                vec3 a(xPlate, dir.y * 0.05f, dir.z * 0.05f);
                vec3 b(xPlate - 0.005f, dir.y * (Rf + 0.03f), dir.z * (Rf + 0.03f));
                vec3 c(L.xRear - 0.02f, corner.y, corner.z);
                std::vector<vec3> path = catmull({a, b, c}, 6);
                m.sweepTube(path, 0.014f, 10, true);
                m.setXf(translate(c) * axisX());
                m.cylinder(0.022f, -0.01f, 0.02f, 14, true, true);
                m.resetXf();
            }
        });
        P.meshFloorId = mesh("stand_base", [&](MeshBuilder& m) {
            float xc = xPlate - 0.32f;
            m.sweepTube({{xPlate - 0.012f, 0, 0}, {xc, 0, 0}}, 0.035f, 16, true);
            m.roundedBox({xc, (floorY + 0.06f) * 0.5f, 0}, {0.045f, (0.0f - floorY) * 0.5f, 0.045f}, 0.008f, 2);
            m.roundedBox({xc, floorY + 0.05f, 0}, {0.05f, 0.03f, 0.5f}, 0.01f, 2);
            m.roundedBox({xc + 0.45f, floorY + 0.05f, 0}, {0.48f, 0.025f, 0.035f}, 0.008f, 2);
            for (int k = -1; k <= 1; k += 2) {
                m.roundedBox({xc + 0.45f, floorY + 0.05f, k * 0.3f}, {0.035f, 0.025f, 0.3f}, 0.008f, 2);
                m.setXf(translate({xc, floorY + 0.025f, k * 0.47f}));
                m.sphere(0.025f, 12, 8);
                m.setXf(translate({xc + 0.88f, floorY + 0.025f, k * 0.25f}));
                m.sphere(0.025f, 12, 8);
                m.resetXf();
            }
            m.setXf(translate({xc - 0.02f, -0.05f, 0}) * rotZ(0.9f));
            m.cylinder(0.012f, 0, 0.35f, 10, true, true);
            m.resetXf();
        });
        // bench
        float benchTop = -0.32f;
        int rows = n > 6 ? 2 : 1;
        int perRow = (n + rows - 1) / rows;
        float headLen = (bx1[0] - bx0[0]) + 0.15f * B;
        float len = std::max(1.15f, std::max(perRow * 0.13f + 0.25f, nb * (headLen + 0.06f) + 0.2f));
        float depth = 0.36f + rows * 0.14f + L.headW * 0.6f;
        P.benchLen = len; P.benchDepth = depth;
        vec3 ax = normalize(P.benchAxis);
        vec3 bz = cross(ax, {0, 1, 0});  // toward the engine side? (points away/back)
        P.benchCenter = vec3(0, benchTop, 0) + ax * (0.6f * L.size + 0.4f + len * 0.5f) - bz * 0.08f;
        P.benchCenter.y = benchTop;
        P.meshBenchId = mesh("bench", [&](MeshBuilder& m) {
            m.setXf(basis(ax, {0, 1, 0}, bz, P.benchCenter));
            m.roundedBox({0, -0.02f, 0}, {len * 0.5f, 0.02f, depth * 0.5f}, 0.004f, 2);
            for (int i = -1; i <= 1; i += 2)
                for (int j = -1; j <= 1; j += 2) m.roundedBox({i * (len * 0.5f - 0.04f), (floorY - benchTop) * 0.5f - 0.02f, j * (depth * 0.5f - 0.04f)},
                                                              {0.022f, (benchTop - floorY) * 0.5f - 0.02f, 0.022f}, 0.005f, 1);
            m.roundedBox({0, floorY - benchTop + 0.12f, 0}, {len * 0.5f - 0.03f, 0.012f, depth * 0.5f - 0.03f}, 0.003f, 1);
        });
        P.meshGasId = mesh("benchmat", [&](MeshBuilder& m) {
            m.setXf(basis(ax, {0, 1, 0}, bz, P.benchCenter));
            m.roundedBox({0, 0.003f, 0}, {len * 0.46f, 0.003f, depth * 0.44f}, 0.002f, 1);
        });
        // bench poses for groups
        int pi = 0, hi = 0;
        for (Group& gp : P.groups) {
            if (gp.type == 0) {
                int row = pi / perRow, col = pi % perRow;
                ++pi;
                float lx = (col - (perRow - 1) * 0.5f) * 0.13f;
                float lz = depth * 0.5f - 0.1f - row * 0.15f;
                lz = -lz;
                float pinY = benchTop + 0.004f + L.Lr;
                vec3 pos = P.benchCenter + ax * lx + bz * lz;
                pos.y = pinY;
                gp.bench.p = pos;
                gp.bench.q = quatFromMat(basis(ax, {0, 1, 0}, bz, {0, 0, 0}));
            } else {
                float lx = (hi - (nb - 1) * 0.5f) * (headLen + 0.06f);
                ++hi;
                vec3 pos = P.benchCenter + ax * lx + bz * (depth * 0.5f - L.headW * 0.5f - 0.05f);
                pos.y = benchTop + 0.006f + 0.035f;
                float bc = (bx0[gp.bank] + bx1[gp.bank]) * 0.5f;
                mat4 M = basis(ax, {0, 1, 0}, bz, pos) * translate({-bc, -P.yH0, 0});
                gp.bench = Pose::fromMatrix(M);
            }
        }
        // FX/tool meshes
        P.meshFlameId = mesh("unit_sphere", [&](MeshBuilder& m) { m.sphere(1.f, 20, 12); });
        mesh("unit_cyl", [&](MeshBuilder& m) { m.cylinder(1.f, 0.f, 1.f, 32, true, true); });
        P.meshWrenchId = mesh("ratchet", [&](MeshBuilder& m) {
            m.cylinder(0.018f, -0.012f, 0.012f, 20, true, true);
            m.roundedBox({0, 0, 0.12f}, {0.008f, 0.006f, 0.11f}, 0.004f, 2);
            m.setXf(translate({0, 0, 0.26f}) * rotX(PI * 0.5f));
            m.cylinder(0.013f, -0.05f, 0.05f, 14, true, true);
            m.resetXf();
        });
        P.meshSocketId = mesh("socket", [&](MeshBuilder& m) { m.tube(0.012f, 0.008f, -0.03f, 0.f, 16); m.cylinder(0.006f, 0.f, 0.012f, 10, true, true); });
        P.meshCompressorId = mesh("ring_compressor", [&](MeshBuilder& m) { m.tube(B * 0.5f + 0.004f, B * 0.5f + 0.001f, -0.02f * B * 3, 0.03f * B * 3, 40); });
    }
};

Plan buildPlan(const EngineSpec& spec) {
    Plan P;
    P.spec = spec;
    P.L = computeLayout(spec);
    Builder b(P);
    b.build();
    return P;
}

float valveLiftAt(const Plan& p, int v, float thetaDeg, float camErrDeg) {
    const ValveInfo& vi = p.valves[v];
    float c = thetaDeg - p.L.cyl[vi.cyl].fireDeg + camErrDeg * 2.f;
    return vi.intake ? valveLiftIntake(c) : valveLiftExhaust(c);
}

}  // namespace ew
