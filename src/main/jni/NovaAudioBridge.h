// =============================================================================
// NovaEngine Audio Bridge — JNI interface between Kotlin and C++ audio engine
// Based on MWEngine architecture (igorski/MWEngine), adapted for NovaEngine
// C++17 | Android SDK 34 | AAudio + OpenSL ES
// =============================================================================
#ifndef NOVA_AUDIO_BRIDGE_H
#define NOVA_AUDIO_BRIDGE_H

#include <jni.h>
#include <android/log.h>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <functional>

#define ALOG_TAG "NovaAudio"
#define ALOGI(...) __android_log_print(ANDROID_LOG_INFO, ALOG_TAG, __VA_ARGS__)
#define ALOGE(...) __android_log_print(ANDROID_LOG_ERROR, ALOG_TAG, __VA_ARGS__)

namespace NovaAudio {

// Callback types
using AudioRenderCallback = std::function<void(float* buffer, int numFrames, int numChannels)>;
using AudioErrorCallback = std::function<void(const char* message)>;

// Audio driver type
enum class AudioDriver {
    AAUDIO,     // Preferred: Android 8+ low-latency
    OPENSL_ES,  // Fallback: Android 2.3+
    MOCK        // Testing only (no HW output)
};

// Engine configuration
struct AudioConfig {
    int sampleRate = 48000;
    int bufferSize = 256;
    int outputChannels = 2;
    int inputChannels = 0;
    AudioDriver driver = AudioDriver::AAUDIO;
    bool enableRecording = false;
    float masterVolume = 1.0f;
};

// Engine statistics
struct AudioStats {
    int sampleRate;
    int bufferSize;
    int outputChannels;
    bool isPlaying;
    bool isAAudio;
    double cpuLoadPercent;
    long totalFramesRendered;
    int activeChannels;
};

} // namespace NovaAudio

#endif // NOVA_AUDIO_BRIDGE_H