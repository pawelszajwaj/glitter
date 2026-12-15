# Lane C — app shell (main window, settings, config). Owned by the Lane C worker.
set(GLITTER_APP_SOURCES
    src/app/AppSettings.cpp
    src/app/MainComponent.cpp
    src/app/OverlayComponent.cpp
    src/app/SettingsComponent.cpp
    src/app/SettingsWindow.cpp)

# Logic only, no GUI.
set(GLITTER_APP_TEST_SOURCES
    tests/KeyRangeTests.cpp)
