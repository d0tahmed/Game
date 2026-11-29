// Low-latency audio output via AAudio
#include <aaudio/AAudio.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <chrono>
#include "synth.h"
#include "platform.h"

namespace ew {

class AudioOut {
public:
    bool start(Synth* s);
    void stop();
    void restartAsync();
private:
    static aaudio_data_callback_result_t onData(AAudioStream*, void* user, void* data, int32_t frames) {
        static_cast<Synth*>(user)->render(static_cast<float*>(data), frames);
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    }
    static void onError(AAudioStream*, void* user, aaudio_result_t err) {
        if (err == AAUDIO_ERROR_DISCONNECTED) static_cast<AudioOut*>(user)->restartAsync();
    }
    std::mutex mtx;
    AAudioStream* stream = nullptr;
    Synth* synth = nullptr;
    std::atomic<bool> wanted{false};
};

bool AudioOut::start(Synth* s) {
    std::lock_guard<std::mutex> lk(mtx);
    synth = s;
    wanted = true;
    if (stream) return true;
    AAudioStreamBuilder* b = nullptr;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return false;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setSharingMode(b, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_GAME);
    AAudioStreamBuilder_setContentType(b, AAUDIO_CONTENT_TYPE_SONIFICATION);
    AAudioStreamBuilder_setDataCallback(b, onData, s);
    AAudioStreamBuilder_setErrorCallback(b, onError, this);
    aaudio_result_t r = AAudioStreamBuilder_openStream(b, &stream);
    AAudioStreamBuilder_delete(b);
    if (r != AAUDIO_OK || !stream) {
        EW_LOGE("AAudio open failed: %s", AAudio_convertResultToText(r));
        stream = nullptr;
        return false;
    }
    s->init(AAudioStream_getSampleRate(stream));
    AAudioStream_setBufferSizeInFrames(stream, AAudioStream_getFramesPerBurst(stream) * 2);
    r = AAudioStream_requestStart(stream);
    if (r != AAUDIO_OK) EW_LOGE("AAudio start failed: %s", AAudio_convertResultToText(r));
    EW_LOGI("AAudio started: %d Hz, burst %d", AAudioStream_getSampleRate(stream), AAudioStream_getFramesPerBurst(stream));
    return true;
}

void AudioOut::stop() {
    std::lock_guard<std::mutex> lk(mtx);
    wanted = false;
    if (!stream) return;
    AAudioStream_requestStop(stream);
    AAudioStream_close(stream);
    stream = nullptr;
}

void AudioOut::restartAsync() {
    std::thread([this]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        Synth* s;
        {
            std::lock_guard<std::mutex> lk(mtx);
            if (stream) { AAudioStream_close(stream); stream = nullptr; }
            s = synth;
        }
        if (wanted && s) start(s);
    }).detach();
}

static AudioOut g_audio;
void audioStart(Synth* s) { g_audio.start(s); }
void audioStop() { g_audio.stop(); }

}  // namespace ew
