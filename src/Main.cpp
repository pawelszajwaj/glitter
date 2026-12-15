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
    // Debug builds: setting the environment variable GLITTER_INSTANCE=<name> allows several
    // Glitters at once (parallel testing by agents) and logs to glitter-debug-<name>.log.
    bool moreThanOneInstanceAllowed() override           { return getTestInstanceName().isNotEmpty(); }

    static juce::String getTestInstanceName()
    {
       #if JUCE_DEBUG
        return juce::SystemStats::getEnvironmentVariable ("GLITTER_INSTANCE", {})
                   .retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_");
       #else
        return {};
       #endif
    }

    void initialise (const juce::String&) override
    {
        const auto options = AppOptions::fromCommandLine (getCommandLineParameterArray());

       #if JUCE_DEBUG
        // Debug builds log to %TEMP%/Glitter/glitter-debug.log (demo events, etc.), or to
        // glitter-debug-<name>.log with GLITTER_INSTANCE=<name>.
        const auto instance = getTestInstanceName();
        const auto logFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                 .getChildFile ("Glitter")
                                 .getChildFile (instance.isEmpty() ? "glitter-debug.log"
                                                                   : "glitter-debug-" + instance + ".log");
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
