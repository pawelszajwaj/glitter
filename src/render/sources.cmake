# Lane B — visuals. Owned by the Lane B worker.
set(GLITTER_RENDER_SOURCES
    src/render/BackgroundLayer.cpp
    src/render/BloomEffect.cpp
    src/render/BoltPath.cpp
    src/render/BuiltInSetups.cpp
    src/render/CalmSetups.cpp           # V-017
    src/render/ColourSetups.cpp
    src/render/DriftClock.cpp           # V-009
    src/render/DustField.cpp
    src/render/DustHaze.cpp             # V-019
    src/render/DustLayer.cpp
    src/render/DynamicsFollower.cpp     # V-013
    src/render/ElementParticles.cpp
    src/render/ElementQuadBatch.cpp
    src/render/ElementSetups.cpp
    src/render/ElementSkyLayer.cpp
    src/render/ElementSparkLayer.cpp
    src/render/ElementStrikeLayer.cpp
    src/render/ElementTrailLayer.cpp
    src/render/CloudLayer.cpp
    src/render/ColourHistory.cpp        # V-019
    src/render/FogLayer.cpp
    src/render/FrameAllocationCounter.cpp
    src/render/GlassNoteShape.cpp       # V-010
    src/render/GlassNotesLayer.cpp      # V-010
    src/render/JsonValues.cpp
    src/render/KeyboardLayer.cpp
    src/render/KeyboardLight.cpp        # V-012
    src/render/KeyboardLayout.cpp
    src/render/LayerParams.cpp
    src/render/LayerRegistry.cpp
    src/render/LightningBolt.cpp
    src/render/LightningLayer.cpp
    src/render/MotesLayer.cpp
    src/render/NoteTrailLayer.cpp
    src/render/NoteTrailTracker.cpp
    src/render/PaletteSetups.cpp        # V-021
    src/render/ParticleLayer.cpp
    src/render/ParticleSystem.cpp
    src/render/QuadBatch.cpp
    src/render/RainLayer.cpp
    src/render/Renderer.cpp
    src/render/RenderSettings.h
    src/render/Rgba.h
    src/render/Setup.cpp
    src/render/SetupLibrary.cpp
    src/render/SkyLayer.cpp
    src/render/SnowCapLayer.cpp
    src/render/SnowCover.cpp
    src/render/SnowLayer.cpp
    src/render/SpriteBatch.cpp
    src/render/StrikeColours.cpp        # V-010
    src/render/Theme.cpp
    src/render/WadaSetups.cpp           # V-023
    src/render/WeatherActivity.cpp
    src/render/WeatherInput.cpp
    src/render/WeatherSetups.cpp)

# Logic-only render code (no GL / juce_graphics) and its tests, built into GlitterTests.
set(GLITTER_RENDER_TEST_SOURCES
    src/render/BoltPath.cpp
    src/render/BuiltInSetups.cpp
    src/render/CalmSetups.cpp           # V-017
    src/render/ColourSetups.cpp
    src/render/DriftClock.cpp           # V-009
    src/render/ColourHistory.cpp        # V-019
    src/render/DustField.cpp
    src/render/DustHaze.cpp             # V-019
    src/render/DynamicsFollower.cpp     # V-013
    src/render/ElementParticles.cpp
    src/render/ElementSetups.cpp
    src/render/GlassNoteShape.cpp       # V-010
    src/render/JsonValues.cpp
    src/render/KeyboardLight.cpp        # V-012
    src/render/LayerParams.cpp
    src/render/LayerRegistry.cpp
    src/render/LightningBolt.cpp
    src/render/NoteTrailTracker.cpp
    src/render/PaletteSetups.cpp        # V-021
    src/render/ParticleSystem.cpp
    src/render/Setup.cpp
    src/render/SetupLibrary.cpp
    src/render/SnowCover.cpp
    src/render/StrikeColours.cpp        # V-010
    src/render/Theme.cpp
    tests/ElementTests.cpp
    src/render/WadaSetups.cpp           # V-023
    src/render/WeatherActivity.cpp
    src/render/WeatherSetups.cpp
    tests/NoteTrailTrackerTests.cpp
    tests/CalmSetupTests.cpp      # V-017
    tests/ColourSetupTests.cpp
    tests/DriftColouringTests.cpp   # V-008, V-009
    tests/DustFieldTests.cpp      # V-011
    tests/DustLookTests.cpp       # V-019
    tests/DynamicsFollowerTests.cpp   # V-013
    tests/GlassNotesTests.cpp     # V-010
    tests/KeyboardLightTests.cpp      # V-012
    tests/PaletteSetupTests.cpp   # V-021
    tests/ParticleSystemTests.cpp
    tests/SetupEditingTests.cpp   # V-006
    tests/SetupTests.cpp
    tests/ThemeTests.cpp
    tests/WadaSetupTests.cpp      # V-023
    tests/WeatherTests.cpp)
