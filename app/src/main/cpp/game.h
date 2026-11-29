// Enginewright - game session: assembly interaction, mini-games, camera, effects, events
#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <atomic>
#include "assembly.h"
#include "renderer.h"
#include "sim.h"
#include "synth.h"

namespace ew {

enum class Mode : int { None = 0, Showcase = 1, Build = 2, Repair = 3, Run = 4 };
enum ToolBits : int { TOOL_CLICK = 1, TOOL_IMPACT = 2, TOOL_COMPRESSION = 4, TOOL_LEAKDOWN = 8, TOOL_TIMING = 16, TOOL_LUBE = 32 };

enum Tel {
    T_RPM, T_TORQUE, T_KW, T_BOOST, T_OIL, T_COOLANT, T_RUNNING, T_CRANKING, T_EGT, T_LOAD, T_AFR, T_THROTTLE, T_DYNO,
    T_DYNO_PROG, T_INSTALLED, T_TOTAL, T_TQ_ACTIVE, T_TQ_NOW, T_TQ_TARGET, T_TQ_STAGE, T_TQ_STAGES, T_ALIGN, T_ALIGN_VAL,
    T_ALIGN_TGT, T_MODE, T_XRAY, T_SLOWMO, T_FOCUS_CYL, T_FOCUS_STROKE, T_FOCUS_DEG, T_FOCUS_P, T_FOCUS_V, T_SMOKE,
    T_LIMITER, T_ROLL, T_FPS, T_CALLS, T_TRIS, T_COST, T_EXPLODE, T_REMOVE, T_COMPLETE, T_FAILURE, T_THETA, T_MAP,
    T_REDLINE, T_IDLE, T_HOLDING, T_TIME, T_COUNT
};

class Game {
public:
    Game();
    ~Game();
    // GL thread
    void onSurfaceCreated();
    void onSurfaceChanged(int w, int h);
    void frame(double nowSec);
    void command(const std::string& cmd, const std::string& arg, float value);
    void touch(int type, float x, float y, float a, float b);
    std::vector<std::string> drainEvents();
    // any thread
    void setThrottle(float v) { throttle.store(v); }
    void setTorqueHold(bool on) { holding.store(on); }
    int telemetry(float* out, int max);
    int labels(float* out, int max);
    int curve(float* out, int max);
    int pvLoop(float* out, int max);
    Synth& synth() { return audio; }
    static std::string catalogJson();
    static std::string planSummaryJson(const std::string& engineId);

private:
    struct Label { float x, y, kind, value, state, extra; };

    void loadSession(const std::string& engineId, Mode m, const std::string& faults, const std::string& resume);
    void uploadMeshes();
    void applyMaterials();
    void configureAudio();
    void resetCamera(bool instant);
    void updateCamera(float dt);
    void computeFrames();
    mat4 parentFrame(int i, bool atBench) const;
    mat4 partWorld(int i);
    mat4 groupEngineFrame(const Group& g) const;
    mat4 groupBenchFrame(const Group& g) const;
    bool satisfied(int i) const;
    bool canInstall(int i) const;
    bool canRemove(int i) const;
    bool isFastenKind(int i) const;
    bool groupAtBench(int g) const;
    void install(int i, float delay, bool batch);
    void remove(int i, float delay, bool batch);
    void installKind(int kind, bool all);
    void removeKind(int kind, bool all);
    void onInstallAnimDone(int i);
    void selectKind(int kind);
    void focusOn(const std::vector<int>& parts, bool zoom);
    void updateParts(float dt);
    void updateTorque(float dt);
    void finishTorqueStage(int i);
    void pickNextTorque(int fromGroup);
    void activateTorque(int i);
    void activateAlign(int i);
    void updateRun(float dt);
    void updateParticles(float dt);
    void emitCombustion(float dt);
    void render();
    void pick(float x, float y);
    void emitTray();
    void emitHint();
    void emitInfo(int i);
    void emit(const std::string& json);
    void toast(const std::string& text, const char* style);
    void updateTelemetry(float dt);
    void computeHealth();
    void applyFaults(const std::string& faults);
    void diag(const std::string& kind);
    void report();
    std::string serialize() const;
    void deserialize(const std::string& s);
    bool engineComplete() const;
    void soundForPart(int i, bool start);
    float camErrDeg(int bank) const;
    vec3 project(const vec3& w, bool& visible) const;
    float P_deckY() const;
    void setStandRoll(float target);

    Renderer R;
    Synth audio;
    EngineSim sim;
    std::unique_ptr<Plan> plan;
    std::vector<int> gpuMesh;
    int floorMesh = -1, unitCylMesh = -1, unitSphereMesh = -1;
    bool glReady = false, meshesUploaded = false;
    Mode mode = Mode::None;
    Mode buildMode = Mode::Build;
    std::string engineId;
    int width = 1, height = 1;
    double lastTime = 0;
    float t = 0;
    float fps = 60;
    // camera
    vec3 camTarget{0, 0.05f, 0}, camTargetGoal{0, 0.05f, 0};
    float yaw = 0.62f, pitch = 0.36f, dist = 1.2f, yawGoal = 0.62f, pitchGoal = 0.36f, distGoal = 1.2f;
    float idleOrbit = 0;
    float userTouchT = 10.f;
    // camera v2: safe-area framing, inertia, follow
    float safeL = 0.1f, safeT = 0.1f, safeR = 0.08f, safeB = 0.2f;
    vec3 engCenter{0, 0, 0}, focusCenter{0, 0, 0};
    float engRadius = 0.3f, focusRadius = 0.3f;
    bool camFollow = true;
    float vYaw = 0, vPitch = 0, lastDragYaw = 0, lastDragPitch = 0, lastDragAge = 1.f;
    float tanHalfV = 0.36f, tanHalfH = 0.6f;
    int xrayFramedCyl = -2;
    float musicLevel = 1.f;
    void computeEngineBounds();
    void computeBounds(bool installedOnly);
    float frameDist(float radius) const;
    void aimFrom(const vec3& dirWorld, float maxPitch);
    void heroCamera(bool instant);
    CameraState camState;
    mat4 viewProj;
    // engine pose
    float standRoll = 0, standRollGoal = 0;
    bool autoFlip = true;
    float assemblyCrank = 0, assemblyCrankGoal = 0;  // degrees
    float thetaVis = 0;  // degrees (0..720)
    float shakeT = 0;
    mat4 root;
    std::vector<mat4> pistonM, rodM, camM;
    std::vector<float> valveLift;  // meters
    std::vector<float> camErr;     // cam degrees per bank
    // interaction
    int selKind = -1;
    bool removeMode = false, inspectMode = false;
    float explode = 0, explodeGoal = 0;
    bool xray = false;
    float slowmo = 0.06f;
    int focusCyl = 0;
    int tools = 0;
    bool lube = false, newParts = true;
    int activeTorque = -1, activeAlign = -1;
    bool wasHolding = false, holdLock = false;
    float wrenchSwing = 0, ratchetTimer = 0;
    float swingDir = 1;
    std::atomic<float> throttle{0};
    std::atomic<bool> holding{false};
    bool ignition = false, starter = false;
    float partsCost = 0, sessionTime = 0;
    int snapped = 0, outOfSeq = 0;
    bool completeEmitted = false;
    bool showcaseRunning = false;
    std::vector<int> pendingTrayRefresh;
    bool trayDirty = true;
    std::vector<Particle> particles;
    Rng rng{1234567};
    float smokeAcc = 0;
    int lastFailure = 0;
    std::string faultsStr;
    std::vector<std::string> events;
    // thread-safe snapshots
    std::mutex snapMtx;
    float tel[T_COUNT] = {0};
    std::vector<Label> labelSnap;
    std::vector<float> curveSnap, pvSnap;
    std::vector<Label> labelWork;
    float hintTimer = 0;
};

}  // namespace ew
