#include <juce_gui_basics/juce_gui_basics.h>

#include "app/AppOptions.h"
#include "app/MainComponent.h"

namespace glitter
{
class MainWindow final : public juce::DocumentWindow
{
public:
    MainWindow (const juce::String& name, const AppOptions& options)
        : DocumentWindow (name, juce::Colours::black, DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new MainComponent (options), true);
        setResizable (true, true);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};

class GlitterApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override           { return false; }

    void initialise (const juce::String&) override
    {
        const auto options = AppOptions::fromCommandLine (getCommandLineParameterArray());

       #if JUCE_DEBUG
        // Debug builds log to %TEMP%/Glitter/glitter-debug.log (demo events, etc.).
        const auto logFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                 .getChildFile ("Glitter").getChildFile ("glitter-debug.log");
        logFile.deleteFile();
        logger = std::make_unique<juce::FileLogger> (logFile, "Glitter debug log"
                                                     + juce::String (options.demo ? " (--demo)" : ""));
        juce::Logger::setCurrentLogger (logger.get());
       #endif

        mainWindow = std::make_unique<MainWindow> (getApplicationName(), options);
    }

    void shutdown() override
    {
        mainWindow = nullptr;

        juce::Logger::setCurrentLogger (nullptr);
        logger = nullptr;
    }

    void systemRequestedQuit() override
    {
        quit();
    }

private:
    std::unique_ptr<juce::FileLogger> logger;
    std::unique_ptr<MainWindow> mainWindow;
};
} // namespace glitter

START_JUCE_APPLICATION (glitter::GlitterApplication)
