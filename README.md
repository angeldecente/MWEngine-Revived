# MWEngine-restaurado2026

**Motor de audio Android rescatado — Adaptado a C++17, AAudio + OpenSL ES**

Repositorio restaurado por CODESETS Archaeology Engine. Basado en el trabajo original de igorski/MWEngine (277★), reconstruido y modernizado.

## Stack técnico

| Componente | Tecnología |
|------------|-----------|
| **Lenguaje** | C++17 |
| **Driver principal** | AAudio (Android 8+, baja latencia) |
| **Driver fallback** | OpenSL ES (Android 2.3+) |
| **Driver mock** | Testing sin hardware |
| **Bridge** | JNI (Java/Kotlin ↔ C++) |
| **Build** | CMake 3.20+ |

## Arquitectura

```
src/main/
├── cpp/
│   ├── NovaAudioEngine.h/.cpp   — Core engine singleton
│   ├── drivers/                  — AAudio, OpenSL ES, Mock
│   ├── jni/NovaAudioBridge.h    — Interfaz JNI
│   ├── events/                   — Eventos de audio
│   ├── generators/               — Sintetizadores
│   ├── processors/               — DSP (reverb, delay, filter, etc.)
│   ├── instruments/              — Instrumentos
│   ├── modules/                  — Módulos moduladores
│   └── utilities/                — Utilidades de audio
└── jni/
    └── NovaAudioBridge.h         — JNI API header
```

## Cómo integrar

```cmake
# CMakeLists.txt
add_subdirectory(libs/MWEngine-restaurado2026)
target_link_libraries(your_app novaaudio)
```

```kotlin
// Kotlin/Android
NovaAudioEngine.initialize(48000, 256, 2)
NovaAudioEngine.start()
NovaAudioEngine.playTone(440.0f, 1.0f, 0.5f)
```

## Licencia

MIT — Basado en igorski/MWEngine. Rescatado y modernizado por NovaCode Studio.