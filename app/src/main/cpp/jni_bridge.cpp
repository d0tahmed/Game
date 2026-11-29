// JNI bridge between Kotlin UI and the native engine
#include <jni.h>
#include <memory>
#include <string>
#include "game.h"

namespace ew {
void audioStart(Synth* s);
void audioStop();
}

using namespace ew;

static std::unique_ptr<Game> g_game;

static std::string jstring2(JNIEnv* env, jstring s) {
    if (!s) return {};
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string o(c ? c : "");
    if (c) env->ReleaseStringUTFChars(s, c);
    return o;
}

#define JNIFN(ret, name) extern "C" JNIEXPORT ret JNICALL Java_com_enginewright_game_Native_##name

JNIFN(void, init)(JNIEnv*, jclass) {
    if (!g_game) g_game.reset(new Game());
    audioStart(&g_game->synth());
}
JNIFN(void, audioPause)(JNIEnv*, jclass) { audioStop(); }
JNIFN(void, audioResume)(JNIEnv*, jclass) { if (g_game) audioStart(&g_game->synth()); }
JNIFN(void, onSurfaceCreated)(JNIEnv*, jclass) { if (g_game) g_game->onSurfaceCreated(); }
JNIFN(void, onSurfaceChanged)(JNIEnv*, jclass, jint w, jint h) { if (g_game) g_game->onSurfaceChanged(w, h); }
JNIFN(jstring, onDrawFrame)(JNIEnv* env, jclass, jdouble now) {
    if (!g_game) return nullptr;
    g_game->frame(now);
    std::vector<std::string> ev = g_game->drainEvents();
    if (ev.empty()) return nullptr;
    std::string all;
    for (const std::string& e : ev) { all += e; all += '\n'; }
    return env->NewStringUTF(all.c_str());
}
JNIFN(void, command)(JNIEnv* env, jclass, jstring cmd, jstring arg, jfloat v) {
    if (g_game) g_game->command(jstring2(env, cmd), jstring2(env, arg), v);
}
JNIFN(void, touch)(JNIEnv*, jclass, jint type, jfloat x, jfloat y) { if (g_game) g_game->touch(type, x, y, 0, 0); }
JNIFN(void, setThrottle)(JNIEnv*, jclass, jfloat v) { if (g_game) g_game->setThrottle(v); }
JNIFN(void, setTorqueHold)(JNIEnv*, jclass, jboolean on) { if (g_game) g_game->setTorqueHold(on); }
static jint fill(JNIEnv* env, jfloatArray arr, int (Game::*fn)(float*, int)) {
    if (!g_game || !arr) return 0;
    jsize n = env->GetArrayLength(arr);
    std::vector<float> tmp(n);
    int r = (g_game.get()->*fn)(tmp.data(), n);
    env->SetFloatArrayRegion(arr, 0, n, tmp.data());
    return r;
}
JNIFN(jint, telemetry)(JNIEnv* env, jclass, jfloatArray a) { return fill(env, a, &Game::telemetry); }
JNIFN(jint, labels)(JNIEnv* env, jclass, jfloatArray a) { return fill(env, a, &Game::labels); }
JNIFN(jint, curve)(JNIEnv* env, jclass, jfloatArray a) { return fill(env, a, &Game::curve); }
JNIFN(jint, pvLoop)(JNIEnv* env, jclass, jfloatArray a) { return fill(env, a, &Game::pvLoop); }
JNIFN(jstring, catalog)(JNIEnv* env, jclass) { return env->NewStringUTF(Game::catalogJson().c_str()); }
JNIFN(jstring, planSummary)(JNIEnv* env, jclass, jstring id) { return env->NewStringUTF(Game::planSummaryJson(jstring2(env, id)).c_str()); }
