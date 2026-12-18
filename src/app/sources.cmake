# Lane C — app shell (main window, settings, config). Owned by the Lane C worker.
set(GLITTER_APP_SOURCES
    src/app/AppSettings.cpp
    src/app/ColourSwatch.cpp          # V-006
    src/app/ColourWheel.cpp           # V-006
    src/app/EditorScript.cpp          # V-006
    src/app/MainComponent.cpp
    src/app/OverlayComponent.cpp
    src/app/ParamRow.cpp              # V-006
    src/app/SettingsComponent.cpp
    src/app/SettingsWindow.cpp
    src/app/SetupComboBox.cpp         # V-020
    src/app/SetupEditorComponent.cpp  # V-006
    src/app/SetupEditorWindow.cpp     # V-006
    src/app/SetupMenu.cpp             # V-023
    src/app/SetupPickerComponent.cpp)   # V-001

# Logic only, no GUI.
set(GLITTER_APP_TEST_SOURCES
    tests/KeyRangeTests.cpp)
