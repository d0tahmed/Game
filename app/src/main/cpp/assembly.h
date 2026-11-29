// Enginewright - parts catalog, assembly graph and procedural part geometry
#pragma once
#include <string>
#include <vector>
#include "ew_math.h"
#include "mesh.h"
#include "engine_spec.h"

namespace ew {

enum Mat : uint8_t {
    M_IRON, M_ALU_CAST, M_ALU_MACH, M_STEEL, M_STEEL_POLISH, M_BOLT_BLACK, M_BOLT_ZINC, M_BEARING,
    M_MLS, M_FIBER, M_RUBBER, M_PAINT_COVER, M_PAINT_BLOCK, M_CERAMIC, M_COPPER, M_CHROME,
    M_PLASTIC, M_EXHAUST, M_STAND, M_FLOOR, M_BENCH, M_MATT, M_RING, M_BRASS, M_FILTER, M_SPRING,
    M_MARK, M_TOOL, M_GRIP, M_COUNT
};

enum PartKind : uint16_t {
    PK_BLOCK, PK_MAIN_SHELL_UP, PK_CRANK, PK_MAIN_SHELL_LO, PK_MAIN_CAP, PK_MAIN_BOLT, PK_REAR_SEAL,
    PK_PISTON, PK_ROD, PK_PIN, PK_CLIP, PK_RING_OIL, PK_RING_2ND, PK_RING_TOP, PK_PISTON_INSERT,
    PK_ROD_SHELL_UP, PK_ROD_SHELL_LO, PK_ROD_CAP, PK_ROD_BOLT,
    PK_OIL_PUMP, PK_OIL_PUMP_BOLT, PK_PICKUP, PK_PAN_GASKET, PK_OIL_PAN, PK_PAN_BOLT, PK_DRAIN_WASHER,
    PK_DRAIN_PLUG, PK_DIPSTICK, PK_OIL_FILTER,
    PK_HEAD_GASKET, PK_HEAD, PK_VALVE_IN, PK_VALVE_EX, PK_VALVE_SPRING, PK_RETAINER, PK_KEEPERS, PK_BUCKET,
    PK_HEAD_INSTALL, PK_HEAD_BOLT,
    PK_CAM_IN, PK_CAM_EX, PK_CAM_CAP, PK_CAM_CAP_BOLT, PK_CAM_BLOCK, PK_LIFTER, PK_PUSHROD, PK_ROCKER, PK_ROCKER_BOLT,
    PK_CRANK_SPROCKET, PK_CAM_SPROCKET, PK_CAM_SPROCKET_BOLT, PK_TIMING_CHAIN, PK_TENSIONER, PK_TENSIONER_BOLT,
    PK_CHAIN_GUIDE, PK_TIMING_COVER_GASKET, PK_TIMING_COVER, PK_TIMING_COVER_BOLT, PK_FRONT_SEAL,
    PK_CRANK_PULLEY, PK_PULLEY_BOLT, PK_FLYWHEEL, PK_FLYWHEEL_BOLT,
    PK_VC_GASKET, PK_VALVE_COVER, PK_VC_BOLT,
    PK_SPARK_PLUG, PK_COIL, PK_GLOW_PLUG, PK_INJECTOR, PK_FUEL_RAIL, PK_FUEL_RAIL_BOLT,
    PK_EXH_GASKET, PK_EXH_MANIFOLD, PK_EXH_NUT, PK_TURBO,
    PK_INTAKE_GASKET, PK_INTAKE_MANIFOLD, PK_INTAKE_BOLT, PK_THROTTLE_BODY,
    PK_WATER_PUMP_GASKET, PK_WATER_PUMP, PK_WATER_PUMP_BOLT, PK_WP_PULLEY, PK_THERMOSTAT,
    PK_ALTERNATOR, PK_ACC_BELT, PK_STARTER, PK_STARTER_BOLT,
    PK_COUNT
};

enum class Fasten : uint8_t { None, Snug, Torque, AlignRing, AlignTiming };
enum PartSnd : uint8_t { PS_SMALL, PS_HEAVY, PS_GASKET, PS_BEARING, PS_BOLT, PS_RING, PS_SLIDE, PS_SPRING, PS_RUBBER, PS_PLASTIC };

struct KindInfo {
    const char* key;
    const char* name;
    const char* cat;
    const char* desc;
    uint8_t mat;
    float price;
    Fasten fasten;
    bool singleUse;
    uint8_t snd;
};
const KindInfo& kindInfo(int k);

enum Parent : uint8_t { P_ENGINE, P_BANK, P_CRANK, P_PISTON, P_ROD, P_CAM, P_VALVE, P_SPRING, P_LIFTER, P_PUSHROD, P_ROCKER, P_PULLEY };

struct ValveInfo {
    int cyl, bank;
    bool intake;
    vec3 seat;  // bank-local
    vec3 axis;  // bank-local unit (stem direction)
    float springSeat, springLen;  // along axis from seat
    // OHV
    vec3 lifterBase;  // engine frame
    vec3 pushTop;     // bank-local rocker cup
    vec3 rockerPivot; // bank-local
    float rockerArm;
    float lobeAngleDeg;  // cam lobe angle at cam rotation 0 (about-X convention)
};

struct CamInfo {
    int bank;
    bool inBlock;
    vec3 pos;   // bank-local (or engine if inBlock)
    bool intake;
};

struct PulleyInfo {
    vec3 center;  // engine
    vec3 axis;
    float ratio;  // relative to crank
};

struct Group {
    int type;  // 0 piston, 1 head
    int cyl, bank;
    int transfer;  // part index of transfer (virtual)
    Pose bench;    // world pose of group frame on bench
    float blend = 0, blendFrom = 0, blendTo = 0, blendT = 1;
};

struct PartInst {
    uint16_t kind = 0;
    int8_t cyl = -1, bank = -1;
    uint8_t parent = P_ENGINE;
    int16_t pid = -1;
    int16_t group = -1;
    int mesh = -1, mesh2 = -1;
    uint8_t mat = 0, mat2 = 0;
    vec3 mesh2Off{0, 0, 0};
    int depth = 0;
    Pose pose;
    vec3 installDir{0, 1, 0};  // parent-frame
    float installDist = 0.1f;
    float spin = 0;
    bool bottom = false;  // prefers engine flipped
    bool shadow = true;
    std::vector<int> req;
    int seqGroup = -1, seqIndex = 0;
    float torqueStages[2] = {0, 0};
    int stages = 0;
    float alignTarget = 0;  // ring gap target (rad)
    std::string label;
    // ---- dynamic state ----
    bool installed = false;
    bool fastened = false;  // torque/snug/align complete
    float torque = 0;
    int stage = 0;
    uint8_t cond = 0;       // 0 good, 1 worn, 2 damaged
    bool inspected = false;
    bool used = false;      // removed after being tightened (single-use parts degrade)
    bool lubed = false;
    bool bought = false;    // replaced with new part
    float align = 0;        // ring: gap angle (rad); chain: tooth offset
    float quality = 1;      // 0..1 fastening quality
    bool outOfSeq = false;
    // ---- animation ----
    float animT = 1;  // 0..1
    int8_t animDir = 0;  // +1 installing, -1 removing
    float animDelay = 0;
    float animDur = 0.6f;
};

struct Plan {
    EngineSpec spec;
    EngineLayout L;
    std::vector<PartInst> parts;
    std::vector<Group> groups;
    std::vector<ValveInfo> valves;
    std::vector<CamInfo> cams;
    std::vector<PulleyInfo> pulleys;
    std::vector<MeshData> meshes;
    std::vector<std::string> meshKeys;
    std::vector<std::vector<int>> dependents;
    std::vector<vec3> exhaustOutlet;  // engine frame, per bank
    std::vector<vec3> plugTip;        // bank-local per cylinder
    int block = 0;
    float yH0 = 0;      // head base (bank-local y)
    float chainTeeth = 36;
    vec3 benchCenter{0.9f, -0.25f, -0.55f};
    vec3 benchAxis{0.82f, 0.f, -0.57f};
    float benchLen = 1.3f, benchDepth = 0.62f;
    int meshStandId = -1, meshBenchId = -1, meshFloorId = -1, meshGasId = -1, meshFlameId = -1, meshWrenchId = -1,
        meshSocketId = -1, meshMarkerId = -1, meshCompressorId = -1;
    int findMesh(const std::string& key) const;
};

Plan buildPlan(const EngineSpec& spec);

// valve lift for a valve at crank angle (deg), normalized 0..1
float valveLiftAt(const Plan& p, int valveId, float thetaDeg, float camErrDeg);

}  // namespace ew
