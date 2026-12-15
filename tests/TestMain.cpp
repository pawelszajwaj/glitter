// GlitterTests: runs every juce::UnitTest compiled into this executable.
// Exit code 0 = all passed. Run directly or with `ctest -C Debug` from the build dir.

#include <juce_core/juce_core.h>

#include <iostream>
#include <string>

namespace
{
// juce::UnitTestRunner logs through juce::Logger (debugger output on Windows); print to stdout.
class ConsoleTestRunner final : public juce::UnitTestRunner
{
    void logMessage (const juce::String& message) override
    {
        std::cout << message << std::endl;
    }
};
} // namespace

int main (int argc, char* argv[])
{
    juce::ignoreUnused (argc, argv);

    ConsoleTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("Glitter");

    int failures = 0;

    for (int i = 0; i < runner.getNumResults(); ++i)
        if (auto* result = runner.getResult (i))
            failures += result->failures;

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED: " + std::to_string (failures))
              << std::endl;

    return failures == 0 ? 0 : 1;
}
