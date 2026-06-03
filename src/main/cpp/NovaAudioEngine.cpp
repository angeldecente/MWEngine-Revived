// =============================================================================
// NovaEngine Audio Engine — Core implementation
// Based on MWEngine (igorski/MWEngine) adapted for NovaEngine
// C++17 | Android SDK 34 | AAudio primary / OpenSL fallback
// =============================================================================
#include "NovaAudioEngine.h"
#include "jni/NovaAudioBridge.h"
#include <cmath>
#include <cstring>
#include <algorithm>

#ifdef __ANDROID__
#include <aaudio/AAudio.h>
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#endif

namespace NovaAudio {

// =============================================================================
// Singleton
// =============================================================================
NovaAudioEngine& NovaAudioEngine::instance() {
    static NovaAudioEngine engine;
    return engine;
}

// =============================================================================
// Lifecycle
// =============================================================================
bool NovaAudioEngine::initialize(const AudioConfig& config) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_initialized.load()) return true;

    m_config = config;
    m_bufferSizeFrames = config.bufferSize;
    m_masterVolume.store(config.masterVolume);

    ALOGI("Initializing NovaAudio: %dHz %dch buffer=%d driver=%d",
          config.sampleRate, config.outputChannels, config.bufferSize,
          static_cast<int>(config.driver));

    // Initialize the selected audio driver
    bool driverOk = false;
    switch (config.driver) {
        case AudioDriver::AAUDIO:
            driverOk = initAAudio();
            if (!driverOk) {
                ALOGI("AAudio unavailable, falling back to OpenSL ES");
                driverOk = initOpenSL();
            }
            break;
        case AudioDriver::OPENSL_ES:
            driverOk = initOpenSL();
            break;
        case AudioDriver::MOCK:
            driverOk = initMock();
            break;
    }

    if (!driverOk) {
        ALOGE("Failed to initialize any audio driver");
        if (m_errorCallback) m_errorCallback("Audio driver init failed");
        return false;
    }

    // Allocate output buffer
    m_outputBuffer = new float[m_bufferSizeFrames * m_config.outputChannels];
    std::memset(m_outputBuffer, 0, m_bufferSizeFrames * m_config.outputChannels * sizeof(float));

    m_initialized.store(true);
    ALOGI("NovaAudio initialized successfully");
    return true;
}

bool NovaAudioEngine::start() {
    if (!m_initialized.load()) return false;
    if (m_running.load()) return true;

    m_running.store(true);

    // For AAudio, the stream is already running after creation
    // For OpenSL, start the player
#ifdef __ANDROID__
    if (!m_usingAAudio && m_openslPlayer != nullptr) {
        // OpenSL playback start handled via SLPlayInterface
    }
#endif

    // Start audio thread for rendering (used by mock driver and tone generation)
    if (m_config.driver == AudioDriver::MOCK) {
        m_audioThread = std::make_unique<std::thread>(&NovaAudioEngine::audioThreadFunc, this);
    }

    ALOGI("NovaAudio started");
    return true;
}

bool NovaAudioEngine::stop() {
    m_running.store(false);

    if (m_audioThread && m_audioThread->joinable()) {
        m_audioThread->join();
        m_audioThread.reset();
    }

#ifdef __ANDROID__
    // Close AAudio stream
    if (m_usingAAudio && m_aaudioStream != nullptr) {
        AAudioStream* stream = static_cast<AAudioStream*>(m_aaudioStream);
        AAudioStream_requestStop(stream);
        AAudioStream_close(stream);
        m_aaudioStream = nullptr;
    }
#endif

    ALOGI("NovaAudio stopped");
    return true;
}

bool NovaAudioEngine::release() {
    stop();
    delete[] m_outputBuffer;
    m_outputBuffer = nullptr;
    m_initialized.store(false);
    return true;
}

NovaAudioEngine::~NovaAudioEngine() {
    release();
}

// =============================================================================
// Volume control
// =============================================================================
void NovaAudioEngine::setMasterVolume(float volume) {
    m_masterVolume.store(std::max(0.0f, std::min(1.0f, volume)));
}

// =============================================================================
// Audio rendering
// =============================================================================
bool NovaAudioEngine::render(float* outputBuffer, int numFrames) {
    if (!m_initialized.load()) return false;

    const int numChannels = m_config.outputChannels;
    const int totalSamples = numFrames * numChannels;

    // Clear output buffer
    std::memset(outputBuffer, 0, totalSamples * sizeof(float));

    // Generate tone if active
    if (m_toneFrequency > 0.0f && m_toneSamplesRemaining > 0) {
        const float sampleRate = static_cast<float>(m_config.sampleRate);
        const int samplesToGenerate = std::min(m_toneSamplesRemaining, numFrames);
        for (int i = 0; i < samplesToGenerate; i++) {
            m_phase += m_toneFrequency / sampleRate;
            if (m_phase >= 1.0) m_phase -= 1.0;
            float sample = static_cast<float>(std::sin(2.0 * M_PI * m_phase));
            sample *= m_toneVolume;
            for (int ch = 0; ch < numChannels; ch++) {
                outputBuffer[i * numChannels + ch] = sample;
            }
        }
        m_toneSamplesRemaining -= samplesToGenerate;
        if (m_toneSamplesRemaining <= 0) {
            m_toneFrequency = 0.0f;
        }
    }

    // Apply master volume
    const float vol = m_masterVolume.load();
    if (vol < 1.0f) {
        for (int i = 0; i < totalSamples; i++) {
            outputBuffer[i] *= vol;
        }
    }

    // Call user callback if set
    if (m_renderCallback) {
        m_renderCallback(outputBuffer, numFrames, numChannels);
    }

    return true;
}

// =============================================================================
// Sound playback
// =============================================================================
bool NovaAudioEngine::playAudioFile(const char* filePath, float volume) {
    // TODO: WAV file loading and streaming
    ALOGI("playAudioFile: %s (TODO: implement WAV decoder)", filePath);
    return false;
}

bool NovaAudioEngine::playTone(float frequency, float durationSec, float volume) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_toneFrequency = frequency;
    m_toneVolume = std::max(0.0f, std::min(1.0f, volume));
    m_toneSamplesRemaining = static_cast<int>(durationSec * m_config.sampleRate);
    m_phase = 0.0;
    ALOGI("Playing tone: %.0fHz for %.1fs", frequency, durationSec);
    return true;
}

void NovaAudioEngine::stopAll() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_toneFrequency = 0.0f;
    m_toneSamplesRemaining = 0;
    m_toneVolume = 0.0f;
}

// =============================================================================
// Stats
// =============================================================================
AudioStats NovaAudioEngine::getStats() const {
    AudioStats stats;
    stats.sampleRate = m_config.sampleRate;
    stats.bufferSize = m_config.bufferSize;
    stats.outputChannels = m_config.outputChannels;
    stats.isPlaying = m_running.load();
    stats.isAAudio = m_usingAAudio;
    stats.cpuLoadPercent = 0.0;
    stats.totalFramesRendered = 0;
    stats.activeChannels = (m_toneFrequency > 0.0f) ? 1 : 0;
    return stats;
}

// =============================================================================
// AAudio driver (Android 8+)
// =============================================================================
bool NovaAudioEngine::initAAudio() {
#ifdef __ANDROID__
    AAudioStreamBuilder* builder = nullptr;
    AAudioResult result = AAudio_createStreamBuilder(&builder);
    if (result != AAUDIO_OK) {
        ALOGE("AAudio_createStreamBuilder failed: %d", result);
        return false;
    }

    AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setSampleRate(builder, m_config.sampleRate);
    AAudioStreamBuilder_setChannelCount(builder, m_config.outputChannels);
    AAudioStreamBuilder_setBufferCapacityInFrames(builder, m_config.bufferSize * 2);

    // Performance mode: low latency
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);

    // Set data callback
    AAudioStreamBuilder_setDataCallback(builder, [](AAudioStream* stream, void* userData,
                                                     void* audioData, int32_t numFrames) -> AAudioDataCallbackResult {
        auto* engine = static_cast<NovaAudioEngine*>(userData);
        if (engine) {
            engine->render(static_cast<float*>(audioData), numFrames);
        }
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    }, this);

    // Open stream
    AAudioStream* stream = nullptr;
    result = AAudioStreamBuilder_openStream(builder, &stream);
    AAudioStreamBuilder_delete(builder);

    if (result != AAUDIO_OK || stream == nullptr) {
        ALOGE("AAudioStreamBuilder_openStream failed: %d", result);
        return false;
    }

    m_aaudioStream = stream;
    m_usingAAudio = true;

    // Start stream
    result = AAudioStream_requestStart(stream);
    if (result != AAUDIO_OK) {
        ALOGE("AAudioStream_requestStart failed: %d", result);
        AAudioStream_close(stream);
        m_aaudioStream = nullptr;
        m_usingAAudio = false;
        return false;
    }

    ALOGI("AAudio initialized: rate=%d ch=%d frames=%d",
          AAudioStream_getSampleRate(stream),
          AAudioStream_getChannelCount(stream),
          AAudioStream_getFramesPerBurst(stream));
    return true;
#else
    ALOGI("AAudio not available (not Android)");
    return false;
#endif
}

// =============================================================================
// OpenSL ES driver (Android 2.3+ fallback)
// =============================================================================
bool NovaAudioEngine::initOpenSL() {
#ifdef __ANDROID__
    // TODO: OpenSL ES initialization
    // For now, return false to indicate fallback needed
    ALOGI("OpenSL ES init (TODO)");
    return false;
#else
    return false;
#endif
}

// =============================================================================
// Mock driver (testing, no hardware output)
// =============================================================================
bool NovaAudioEngine::initMock() {
    ALOGI("Using MOCK audio driver (no hardware output)");
    return true;
}

void NovaAudioEngine::audioThreadFunc() {
    const int numFrames = m_config.bufferSize;
    const int numChannels = m_config.outputChannels;
    const int totalSamples = numFrames * numChannels;
    const float sleepMs = (numFrames / static_cast<float>(m_config.sampleRate)) * 1000.0f;

    float* buffer = new float[totalSamples];
    ALOGI("Mock audio thread started (%.1fms per frame)", sleepMs);

    while (m_running.load()) {
        std::memset(buffer, 0, totalSamples * sizeof(float));
        render(buffer, numFrames);
        // In mock mode, just sleep the appropriate amount
        std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>(sleepMs)));
    }

    delete[] buffer;
    ALOGI("Mock audio thread stopped");
}

} // namespace NovaAudio