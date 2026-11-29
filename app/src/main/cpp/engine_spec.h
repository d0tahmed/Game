// Enginewright - engine catalog & geometric layout
#pragma once
#include <string>
#include <vector>
#include "ew_math.h"

namespace ew {

enum class Layout { Single, Inline, Vee, Boxer };
enum class Valvetrain { DOHC, OHV };
enum class Fuel { Petrol, Diesel };
enum class Numbering { OddEven, Sequential };

struct EngineSpec {
    std::string id, name, tagline, desc;
    Layout layout = Layout::Inline;
    int cylinders = 4;
    float vAngleDeg = 0;  // included angle for Vee
    Numbering numbering = Numbering::OddEven;
    float bore = 0.08f, stroke = 0.08f, rod = 0.14f;  // meters
    float cr = 10.f;
    Valvetrain vt = Valvetrain::DOHC;
    int valvesPerCyl = 4;
    Fuel fuel = Fuel::Petrol;
    float boostBar = 0;  // 0 = naturally aspirated
    float redline = 6500, idle = 800;
    std::vector<int> firing;
    float vePeak = 0.92f, vePeakRpm = 4500;
    float inertia = 0.15f;  // kg m^2 (rotating assembly + flywheel)
    float kitPrice = 1000, sellBase = 2000;
    int repUnlock = 0, difficulty = 1;
    bool finned = false;
    bool ironBlock = true;
    vec3 coverColor{0.6f, 0.05f, 0.04f};
    vec3 blockPaint{0, 0, 0};  // zero = bare metal
    // sound character
    float exhaustLen = 1.6f;      // meters of pipe
    float mufflerCut = 1400.f;    // Hz
    float unequalHeaders = 0.f;   // 0..1 rumble
    float bark = 1.f;             // exhaust aggressiveness
    float mainNm = 70, rodNm = 45, head1Nm = 35, head2Nm = 85, flywheelNm = 90, pulleyNm = 150, camBoltNm = 65;
};

struct CylLayout {
    int number = 1;   // 1-based engine cylinder number
    int bank = 0;
    int pos = 0;      // index along bank, 0 = front
    float x = 0;      // along crank axis (front = +x)
    float alphaDeg = 0;  // crank pin angle at theta = 0
    float fireDeg = 0;   // crank angle (0..720) of TDC-compression
};

struct BankLayout {
    float betaDeg = 0;
    vec3 u{0, 1, 0}, w{0, 0, 1};  // cylinder axis, lateral
    mat4 frame;                   // bank-local -> engine
    std::vector<int> cyls;        // indices into cyl[]
};

struct EngineLayout {
    float B, S, r, Lr, CH, deck, pitch, stagger;
    float Rm, Rp, wMain, wRod;
    float headH, headW, blockW, blockLen;
    float xFront, xRear;       // block faces along x
    float railY;               // pan rail height (engine frame, for upright engine)
    float panDepth;
    float gasketT;
    float camR;                // cam base circle radius
    float valveR_in, valveR_ex, valveLift;
    std::vector<CylLayout> cyl;
    std::vector<BankLayout> banks;
    std::vector<float> mainX;
    std::vector<float> throwX;   // throw centers (V/boxer pairs) or cylinder x for inline
    int cylPerBank;
    float camBlockY;             // OHV in-block cam height
    float size;                  // rough engine radius for camera framing
};

const std::vector<EngineSpec>& engineCatalog();
const EngineSpec* findEngine(const std::string& id);
EngineLayout computeLayout(const EngineSpec& s);

// valve lift (0..1) for given cycle angle (0..720, 0 = TDC compression)
float valveLiftIntake(float cycleDeg);
float valveLiftExhaust(float cycleDeg);
constexpr float IVO = 350.f, IVC = 590.f, EVO = 130.f, EVC = 370.f;

}  // namespace ew
