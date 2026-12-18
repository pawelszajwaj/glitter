#include "bridge/HelperApp.h"

#include <avrt.h>
#include <objbase.h>
#include <ole2.h>

#include <algorithm>
#include <string>

namespace glitter::bridge
{
namespace
{
constexpr wchar_t windowClassName[] = L"GlitterBridge32Window";
constexpr UINT commandMessage = WM_APP + 1;
constexpr UINT quitMessage = WM_APP + 2;
constexpr UINT_PTR idleTimerId = 1;
constexpr DWORD graceAfterParentMs = 3000;

HANDLE toHandle (std::uint32_t value) noexcept
{
    return reinterpret_cast<HANDLE> (static_cast<std::uintptr_t> (value));
}
} // namespace

int HelperApp::run (HINSTANCE instance)
{
    hInstance = instance;

    WNDCLASSW wc {};
    wc.lpfnWndProc = &windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor (nullptr, IDC_ARROW);
    wc.hbrBackground = static_cast<HBRUSH> (GetStockObject (BLACK_BRUSH));
    wc.lpszClassName = windowClassName;
    RegisterClassW (&wc);

    messageWindow = CreateWindowExW (0, windowClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, instance, this);

    // Before any plugin code runs, so that nothing it does can leave an orphan behind.
    std::thread (&HelperApp::watchParent, this).detach();

    const auto oleResult = OleInitialize (nullptr);
    const auto error = plugin.load (reinterpret_cast<const wchar_t*> (shared.control.payload), shared.header);

    shared.header.startError = static_cast<std::uint32_t> (error);
    shared.header.state = static_cast<std::uint32_t> (error == StartError::none ? HelperState::ready : HelperState::failed);

    if (error == StartError::none)
    {
        std::thread audio (&HelperApp::audioLoop, this);
        std::thread (&HelperApp::commandLoop, this).detach();
        SetEvent (toHandle (shared.header.replyEvent));

        MSG message;

        while (GetMessageW (&message, nullptr, 0, 0) > 0)
        {
            TranslateMessage (&message);
            DispatchMessageW (&message);
        }

        closeEditor();
        quitting = true;
        SetEvent (toHandle (shared.header.audioEvent));
        audio.join();
    }
    else
    {
        SetEvent (toHandle (shared.header.replyEvent));
    }

    plugin.unload();

    if (SUCCEEDED (oleResult))
        OleUninitialize();

    return error == StartError::none ? 0 : 1;
}

//==============================================================================
void HelperApp::audioLoop()
{
    DWORD taskIndex = 0;

    if (AvSetMmThreadCharacteristicsW (L"Pro Audio", &taskIndex) == nullptr)
        SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    while (! quitting)
    {
        WaitForSingleObject (toHandle (shared.header.audioEvent), INFINITE);

        for (bool more = true; more && ! quitting;)
        {
            const std::lock_guard<std::mutex> lock (pluginLock);
            more = server.renderNext (plugin);
        }
    }
}

void HelperApp::commandLoop()
{
    while (WaitForSingleObject (toHandle (shared.header.commandEvent), INFINITE) == WAIT_OBJECT_0)
        PostMessageW (messageWindow, commandMessage, 0, 0);
}

void HelperApp::watchParent()
{
    WaitForSingleObject (toHandle (shared.header.parentProcess), INFINITE);
    PostMessageW (messageWindow, quitMessage, 0, 0);
    Sleep (graceAfterParentMs);
    TerminateProcess (GetCurrentProcess(), 3);
}

//==============================================================================
void HelperApp::handleCommand()
{
    auto& control = shared.control;
    const auto seq = control.commandSeq.load (std::memory_order_acquire);

    if (seq == control.replySeq.load (std::memory_order_relaxed))
        return;

    const auto command = static_cast<Command> (control.command);
    std::uint32_t replySize = 0;
    const bool ok = execute (command, replySize);

    control.payloadSize = replySize;
    control.succeeded = ok ? 1u : 0u;
    control.replySeq.store (seq, std::memory_order_release);
    SetEvent (toHandle (shared.header.replyEvent));

    if (command == Command::quit)
        PostMessageW (messageWindow, quitMessage, 0, 0);
}

bool HelperApp::execute (Command command, std::uint32_t& replySize)
{
    auto& control = shared.control;

    switch (command)
    {
        case Command::prepare:
        {
            const std::lock_guard<std::mutex> lock (pluginLock);
            server.reset();
            plugin.start (control.sampleRate, std::clamp (control.maxFrames, 1u, maxBlockFrames));
            return true;
        }

        case Command::release:
        {
            const std::lock_guard<std::mutex> lock (pluginLock);
            plugin.stop();
            return true;
        }

        case Command::getState:
        {
            const void* data = nullptr;
            const auto size = plugin.getState (data);

            if (size == 0 || size > maxPayloadBytes)
                return false;

            std::copy_n (static_cast<const std::uint8_t*> (data), size, control.payload);
            replySize = size;
            return true;
        }

        case Command::setState:
        {
            if (control.payloadSize == 0 || control.payloadSize > maxPayloadBytes)
                return false;

            const std::lock_guard<std::mutex> lock (pluginLock);
            plugin.setState (control.payload, control.payloadSize);
            return true;
        }

        case Command::showEditor:
            return showEditor();

        case Command::closeEditor:
            closeEditor();
            return true;

        case Command::quit:
            return true;

        case Command::none:
            break;
    }

    return false;
}

//==============================================================================
bool HelperApp::showEditor()
{
    if (editorWindow == nullptr)
    {
        int width = 0, height = 0;

        if (! plugin.getEditorSize (width, height))
            return false;

        constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
        RECT frame { 0, 0, width, height };
        AdjustWindowRect (&frame, style, FALSE);
        width = frame.right - frame.left;
        height = frame.bottom - frame.top;

        // Centred on the screen that has Glitter's window (or whatever the user clicked last).
        MONITORINFO monitor {};
        monitor.cbSize = sizeof (monitor);
        GetMonitorInfoW (MonitorFromWindow (GetForegroundWindow(), MONITOR_DEFAULTTOPRIMARY), &monitor);
        const auto& area = monitor.rcWork;

        editorWindow = CreateWindowExW (0, windowClassName, L"SQ8L", style,
                                        area.left + (area.right - area.left - width) / 2,
                                        area.top + (area.bottom - area.top - height) / 2,
                                        width, height, nullptr, nullptr, hInstance, this);

        if (editorWindow == nullptr)
            return false;

        if (! plugin.openEditor (editorWindow))
        {
            DestroyWindow (editorWindow);
            editorWindow = nullptr;
            return false;
        }

        SetTimer (editorWindow, idleTimerId, 30, nullptr);
        shared.header.editorOpen = 1;
    }

    ShowWindow (editorWindow, IsIconic (editorWindow) ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow (editorWindow);
    return true;
}

void HelperApp::closeEditor()
{
    if (editorWindow == nullptr)
        return;

    KillTimer (editorWindow, idleTimerId);
    plugin.closeEditor();
    DestroyWindow (editorWindow);
    editorWindow = nullptr;
    shared.header.editorOpen = 0;
}

LRESULT CALLBACK HelperApp::windowProc (HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_NCCREATE)
        SetWindowLongPtrW (window, GWLP_USERDATA,
                           reinterpret_cast<LONG_PTR> (reinterpret_cast<CREATESTRUCTW*> (lParam)->lpCreateParams));

    if (auto* app = reinterpret_cast<HelperApp*> (GetWindowLongPtrW (window, GWLP_USERDATA)))
    {
        switch (message)
        {
            case commandMessage:
                app->handleCommand();
                return 0;

            case quitMessage:
                EndMenu();              // leaves a menu's own message loop, if one is running
                PostQuitMessage (0);
                return 0;

            case WM_TIMER:
                if (wParam == idleTimerId)
                {
                    app->plugin.idleEditor();
                    return 0;
                }
                break;

            case WM_CLOSE:
                if (window == app->editorWindow)
                {
                    app->closeEditor();
                    return 0;
                }
                break;

            default:
                break;
        }
    }

    return DefWindowProcW (window, message, wParam, lParam);
}
} // namespace glitter::bridge
