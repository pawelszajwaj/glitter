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
    --rescan-plugins       scan every plugin folder for new / changed VST3s at start (also in
                           listen-only mode)
    --plugin-folder <path> also search this folder for VST3 plugins, this run only (not saved;
                           may be given more than once)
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
    juce::StringArray pluginFolders; // extra VST3 folders for this run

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

        for (int i = 0; i < args.size(); ++i)
        {
            if (args[i] == "--plugin-folder" && i + 1 < args.size())
                options.pluginFolders.add (args[++i].unquoted().trim());
            else if (args[i].startsWith ("--plugin-folder="))
                options.pluginFolders.add (args[i].fromFirstOccurrenceOf ("=", false, false).unquoted().trim());
        }

        options.pluginFolders.removeEmptyStrings();
        return options;
    }
};
} // namespace glitter::audio
