#pragma once

#include "bridge/BridgeProtocol.h"
#include "bridge/BridgeStreamServer.h"
#include "bridge/LegacyPlugin.h"

#include <windows.h>

#include <atomic>
#include <mutex>
#include <thread>

namespace glitter::bridge
{
/** GlitterBridge32: runs SQ8L for one Glitter.

    Threads:
      - main: message loop, the plugin's window, every command from Glitter;
      - audio: renders the queued blocks;
      - command: turns Glitter's command event into a window message, so commands are also
        handled while the plugin runs its own modal loop (an open menu, a dragged window);
      - watchdog: waits for Glitter's process to end, however it ends. It asks the main thread
        to quit, so SQ8L can save its banks, and kills this process if that takes too long.
*/
class HelperApp final
{
public:
    explicit HelperApp (BridgeShared& sharedMemory) : shared (sharedMemory) {}

    /** Returns the process exit code. */
    int run (HINSTANCE instance);

private:
    BridgeShared& shared;
    LegacyPlugin plugin;
    BridgeStreamServer server { shared.stream };
    std::mutex pluginLock;                  // audio thread against start / stop / setState
    std::atomic<bool> quitting { false };

    HINSTANCE hInstance = nullptr;
    HWND messageWindow = nullptr;
    HWND editorWindow = nullptr;

    void audioLoop();
    void commandLoop();
    void watchParent();

    void handleCommand();
    bool execute (Command command, std::uint32_t& replySize);
    bool showEditor();
    void closeEditor();

    static LRESULT CALLBACK windowProc (HWND, UINT, WPARAM, LPARAM);
};
} // namespace glitter::bridge
