#pragma once

#include <juce_core/juce_core.h>

namespace glitter::audio
{
/** Audio-related command-line flags (Lane A). Parsed separately from app::AppOptions so the
    audio lane does not edit the app shell.

    --listen-only          no audio device, no plugin (this run only; the saved setting is kept)
    --plugin "<name>"      instrument plugin to load (also --plugin=<name>); saved as the choice
    --buffer-size <n>      preferred device buffer size in samples
    --audio-settings       open the audio settings component in a dialog (testing)
    --plugin-editor        open the plugin's editor window once it has loaded (testing)
    --rescan-plugins       rescan every VST3 folder before loading
    --stream-copy <x>      stream copy for this run only (the saved setting is kept):
                           off | default (system default output) | an output's name or part
                           of it, e.g. "CABLE Input"
*/
struct AudioOptions
{
    bool listenOnly = false;
    juce::String pluginName;   // empty = use the saved choice
    int bufferSize = 0;        // 0 = use the saved choice
    bool showSettings = false;
    bool showPluginEditor = false;
    bool rescanPlugins = false;
    juce::String streamCopy;   // empty = use the saved choice; "off", "default" or a device name

    static AudioOptions fromCommandLine (const juce::StringArray& args)
    {
        AudioOptions options;

        const auto valueAfter = [&args] (const juce::String& flag) -> juce::String
        {
            for (int i = 0; i < args.size(); ++i)
            {
                if (args[i] == flag && i + 1 < args.size())
                    return args[i + 1].unquoted();

                if (args[i].startsWith (flag + "="))
                    return args[i].fromFirstOccurrenceOf ("=", false, false).unquoted();
            }

            return {};
        };

        options.listenOnly       = args.contains ("--listen-only");
        options.pluginName       = valueAfter ("--plugin").trim();
        options.bufferSize       = juce::jmax (0, valueAfter ("--buffer-size").getIntValue());
        options.showSettings     = args.contains ("--audio-settings");
        options.showPluginEditor = args.contains ("--plugin-editor");
        options.rescanPlugins    = args.contains ("--rescan-plugins");
        options.streamCopy       = valueAfter ("--stream-copy").trim();
        return options;
    }
};
} // namespace glitter::audio
