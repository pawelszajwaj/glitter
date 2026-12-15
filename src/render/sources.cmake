# Lane B — visuals. Owned by the Lane B worker.
set(GLITTER_RENDER_SOURCES
    src/render/BackgroundLayer.cpp
    src/render/BloomEffect.cpp
    src/render/FrameAllocationCounter.cpp
    src/render/KeyboardLayer.cpp
    src/render/KeyboardLayout.cpp
    src/render/NoteTrailLayer.cpp
    src/render/NoteTrailTracker.cpp
    src/render/ParticleLayer.cpp
    src/render/ParticleSystem.cpp
    src/render/QuadBatch.cpp
    src/render/Renderer.cpp
    src/render/RenderSettings.h
    src/render/Rgba.h
    src/render/Theme.cpp)

# Logic-only render code (no GL / juce_graphics) and its tests, built into GlitterTests.
set(GLITTER_RENDER_TEST_SOURCES
    src/render/NoteTrailTracker.cpp
    src/render/ParticleSystem.cpp
    src/render/Theme.cpp
    tests/NoteTrailTrackerTests.cpp
    tests/ParticleSystemTests.cpp
    tests/ThemeTests.cpp)
