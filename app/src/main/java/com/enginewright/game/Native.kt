package com.enginewright.game

/** JNI surface of the native engine (C++). Calls that mutate game state must run on the GL thread. */
object Native {
    init {
        System.loadLibrary("enginewright")
    }

    @JvmStatic external fun init()
    @JvmStatic external fun audioPause()
    @JvmStatic external fun audioResume()
    @JvmStatic external fun onSurfaceCreated()
    @JvmStatic external fun onSurfaceChanged(w: Int, h: Int)
    @JvmStatic external fun onDrawFrame(now: Double): String?
    @JvmStatic external fun command(cmd: String, arg: String, value: Float)
    @JvmStatic external fun touch(type: Int, x: Float, y: Float)
    @JvmStatic external fun setThrottle(v: Float)
    @JvmStatic external fun setTorqueHold(on: Boolean)
    @JvmStatic external fun telemetry(out: FloatArray): Int
    @JvmStatic external fun labels(out: FloatArray): Int
    @JvmStatic external fun curve(out: FloatArray): Int
    @JvmStatic external fun pvLoop(out: FloatArray): Int
    @JvmStatic external fun catalog(): String
    @JvmStatic external fun planSummary(id: String): String

    // Telemetry slots (mirror of the Tel enum in game.h)
    const val T_RPM = 0
    const val T_TORQUE = 1
    const val T_KW = 2
    const val T_BOOST = 3
    const val T_OIL = 4
    const val T_COOLANT = 5
    const val T_RUNNING = 6
    const val T_CRANKING = 7
    const val T_EGT = 8
    const val T_LOAD = 9
    const val T_AFR = 10
    const val T_THROTTLE = 11
    const val T_DYNO = 12
    const val T_DYNO_PROG = 13
    const val T_INSTALLED = 14
    const val T_TOTAL = 15
    const val T_TQ_ACTIVE = 16
    const val T_TQ_NOW = 17
    const val T_TQ_TARGET = 18
    const val T_TQ_STAGE = 19
    const val T_TQ_STAGES = 20
    const val T_ALIGN = 21
    const val T_ALIGN_VAL = 22
    const val T_ALIGN_TGT = 23
    const val T_MODE = 24
    const val T_XRAY = 25
    const val T_SLOWMO = 26
    const val T_FOCUS_CYL = 27
    const val T_FOCUS_STROKE = 28
    const val T_FOCUS_DEG = 29
    const val T_FOCUS_P = 30
    const val T_FOCUS_V = 31
    const val T_SMOKE = 32
    const val T_LIMITER = 33
    const val T_ROLL = 34
    const val T_FPS = 35
    const val T_CALLS = 36
    const val T_TRIS = 37
    const val T_COST = 38
    const val T_FOCUS_NUM = 39
    const val T_REMOVE = 40
    const val T_COMPLETE = 41
    const val T_FAILURE = 42
    const val T_THETA = 43
    const val T_MAP = 44
    const val T_REDLINE = 45
    const val T_IDLE = 46
    const val T_HOLDING = 47
    const val T_TIME = 48
    const val T_COUNT = 49
}
