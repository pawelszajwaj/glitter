#include "bridge/HelperApp.h"

#include <windows.h>

#include <cwchar>

/** GlitterBridge32.exe <handle>: started by Glitter (audio/BridgeProcess) with the inherited
    handle of the shared memory. Does nothing when started by hand. */
int WINAPI wWinMain (_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ LPWSTR commandLine, _In_ int)
{
    using namespace glitter::bridge;

    // A crash must end this process at once, not stop it behind an error dialog.
    SetErrorMode (SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    SetUnhandledExceptionFilter ([] (EXCEPTION_POINTERS* e) -> LONG
    {
        TerminateProcess (GetCurrentProcess(), e->ExceptionRecord->ExceptionCode);
        return EXCEPTION_EXECUTE_HANDLER;
    });

    const auto mapping = reinterpret_cast<HANDLE> (static_cast<std::uintptr_t> (std::wcstoul (commandLine, nullptr, 10)));

    if (mapping == nullptr)
        return 2;

    auto* header = static_cast<BridgeHeader*> (MapViewOfFile (mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof (BridgeHeader)));

    if (header == nullptr || header->magic != protocolMagic)
        return 2;

    if (header->version != protocolVersion || header->totalSize != sizeof (BridgeShared))
    {
        header->startError = static_cast<std::uint32_t> (StartError::wrongVersion);
        header->state = static_cast<std::uint32_t> (HelperState::failed);
        return 2; // Glitter sees the process end
    }

    auto* shared = static_cast<BridgeShared*> (MapViewOfFile (mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof (BridgeShared)));

    if (shared == nullptr)
        return 2;

    // Windows slows down processes without a visible window; this one makes sound.
    PROCESS_POWER_THROTTLING_STATE throttling {};
    throttling.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    throttling.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    SetProcessInformation (GetCurrentProcess(), ProcessPowerThrottling, &throttling, sizeof (throttling));

    // Never deleted, and no normal exit: the helper's other threads are still waiting on it,
    // and an exit that hangs in some DLL's shutdown code would leave an orphan.
    auto* app = new HelperApp (*shared);
    TerminateProcess (GetCurrentProcess(), static_cast<UINT> (app->run (instance)));
    return 0;
}
