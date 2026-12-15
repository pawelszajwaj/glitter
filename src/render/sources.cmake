# Lane B — visuals. Owned by the Lane B worker.
set(GLITTER_RENDER_SOURCES
    src/render/BackgroundLayer.cpp
    src/render/BloomEffect.cpp
    src/render/BuiltInSetups.cpp
    src/render/ColourSetups.cpp
    src/render/FrameAllocationCounter.cpp
    src/render/JsonValues.cpp
    src/render/KeyboardLayer.cpp
    src/render/KeyboardLayout.cpp
    src/render/LayerParams.cpp
    src/render/LayerRegistry.cpp
    src/render/NoteTrailLayer.cpp
    src/render/NoteTrailTracker.cpp
    src/render/ParticleLayer.cpp
    src/render/ParticleSystem.cpp
    src/render/QuadBatch.cpp
    src/render/Renderer.cpp
    src/render/RenderSettings.h
    src/render/Rgba.h
    src/render/Setup.cpp
    src/render/SetupLibrary.cpp
    src/render/Theme.cpp)

# Logic-only render code (no GL / juce_graphics) and its tests, built into GlitterTests.
set(GLITTER_RENDER_TEST_SOURCES
    src/render/BuiltInSetups.cpp
    src/render/ColourSetups.cpp
    src/render/JsonValues.cpp
    src/render/LayerParams.cpp
    src/render/LayerRegistry.cpp
    src/render/NoteTrailTracker.cpp
    src/render/ParticleSystem.cpp
    src/render/Setup.cpp
    src/render/SetupLibrary.cpp
    src/render/Theme.cpp
    tests/NoteTrailTrackerTests.cpp
    tests/ColourSetupTests.cpp
    tests/ParticleSystemTests.cpp
    tests/SetupEditingTests.cpp   # V-006
    tests/SetupTests.cpp
    tests/ThemeTests.cpp)
