#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace glitter
{
class MainComponent;

/** V-006 test aid: `Glitter.exe --editor-script <file>` drives the setup editor from a text
    file, one command per line, a few per second, so the editor can be tested without anyone
    clicking (see docs/SETUPS.md). Each command and its result go to the debug log.

      open | close           open / close the setup editor window
      wait <seconds>         pause
      quit                   quit Glitter
      key <description>      Debug builds (V-020): press a key in the main window, e.g. key shift + F6
      pick <title> = <row>   Debug builds (V-020): choose a row of the drop-down list with that
                             title, e.g. pick Visual setup = 2, pick Setup to edit = 2
      list <title>           Debug builds (V-020): open that drop-down list
      # ...                  comment
      anything else          SetupEditorComponent::runCommand(): select <name>, duplicate <name>,
                             save [name], rename <name>, delete, revert, add <type>, scroll <y>, wheel <id>,
                             set <id> <value>  (e.g. set particles.burstsOn off,
                             set theme.palette0 #ff3080, set background.image C:\pic.jpg)
*/
class EditorScript final : private juce::Timer
{
public:
    EditorScript (MainComponent& owner, const juce::File& script);

private:
    void timerCallback() override;

    MainComponent& owner;
    juce::StringArray lines;
    int next = 0;
    double resumeAt = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EditorScript)
};
} // namespace glitter
