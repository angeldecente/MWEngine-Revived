// =============================================================================
// NovaEngine Audio Engine — Core audio engine for Android
// Based on MWEngine (igorski/MWEngine) adapted for NovaEngine
// C++17 | Android SDK 34 | AAudio primary / OpenSL fallback
// =============================================================================
#ifndef NOVA_AUDIO_ENGINE_H
#define NOVA_AUDIO_ENGINE_H

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>
#include <thread>
#include <functional>
#include "jni/NovaAudioBridge.h"

namespace NovaAudio {

// Forward declarations
class AudioBuffer;
class AudioChannel;
class AudioMixer;

class NovaAudioEngine {
public:
    static NovaAudioEngine& instance();

    // Lifecycle
    bool initialize(const AudioConfig& config);
    bool start();
    bool stop();
    bool release();
    bool isRunning() const { return m_running.load(); }

    // Configuration
    AudioConfig getConfig() const { return m_config; }
    void setMasterVolume(float volume);
    float getMasterVolume() const { return m_masterVolume.load(); }

    // Audio output: called by driver at audio thread priority
    // Renders 'numFrames' frames of audio into 'outputBuffer'
    bool render(float* outputBuffer, int numFrames);

    // Callback for game loop integration
    void setRenderCallback(AudioRenderCallback callback) { m_renderCallback = callback; }
    void setErrorCallback(AudioErrorCallback callback) { m_errorCallback = callback; }

    // Status
    AudioStats getStats() const;

    // Load and play a WAV file from asset path
    bool playAudioFile(const char* filePath, float volume = 1.0f);
    bool playTone(float frequency, float durationSec, float volume = 0.5f);
    void stopAll();

private:
    NovaAudioEngine() = default;
    ~NovaAudioEngine();
    NovaAudioEngine(const NovaAudioEngine&) = delete;
    NovaAudioEngine& operator=(const NovaAudioEngine&) = delete;

    // Driver implementations
    bool initAAudio();
    bool initOpenSL();
    bool initMock();
    void audioThreadFunc();

    AudioConfig m_config;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_initialized{false};
    std::atomic<float> m_masterVolume{1.0f};

    std::unique_ptr<std::thread> m_audioThread;
    mutable std::mutex m_mutex;

    AudioRenderCallback m_renderCallback;
    AudioErrorCallback m_errorCallback;

    // Buffers
    float* m_outputBuffer = nullptr;
    int m_bufferSizeFrames = 0;

    // AAudio specific
    void* m_aaudioStream = nullptr;
    bool m_usingAAudio = false;

    // OpenSL specific
    void* m_openslEngine = nullptr;
    void* m_openslPlayer = nullptr;

    // Synthesizer state (for playTone)
    double m_phase = 0.0;
    float m_toneFrequency = 0.0f;
    int m_toneSamplesRemaining = 0;
    float m_toneVolume = 0.0f;
};

} // namespace NovaAudio

#endif // NOVA_AUDIO_ENGINE_H