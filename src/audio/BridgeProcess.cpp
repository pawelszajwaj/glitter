#include "audio/BridgeProcess.h"

#include <windows.h>

#include <cstring>
#include <vector>

namespace glitter::audio
{
namespace
{
constexpr int startTimeoutMs = 15000;
constexpr int quitTimeoutMs = 3000;

std::uint32_t toSharedHandle (HANDLE handle) noexcept
{
    return static_cast<std::uint32_t> (reinterpret_cast<std::uintptr_t> (handle)); // always fits (Windows interop rule)
}

void closeHandle (void*& handle) noexcept
{
    if (handle != nullptr)
        CloseHandle (handle);

    handle = nullptr;
}

juce::String describe (bridge::StartError error, const bridge::BridgeHeader& header, const juce::File& dll)
{
    const auto file = dll.getFullPathName();

    switch (error)
    {
        case bridge::StartError::wrongVersion:
            return "GlitterBridge32.exe is from another version of Glitter";
        case bridge::StartError::cannotLoadFile:
            return "Windows could not load " + file + " (error " + juce::String (header.systemError) + ")";
        case bridge::StartError::noEntryPoint:
        case bridge::StartError::notAPlugin:
            return file + " is not a plugin the helper can use";
        case bridge::StartError::wrongPlugin:
            return file + " is not SQ8L (plugin ID " + juce::String::toHexString (static_cast<int> (header.foundPluginId)) + ")";
        case bridge::StartError::noSound:
            return file + " has no usable stereo output";
        case bridge::StartError::none:
            break;
    }

    return "the SQ8L helper ended while starting";
}
} // namespace

juce::File BridgeProcess::getHelperFile()
{
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("GlitterBridge32.exe");
}

BridgeProcess::~BridgeProcess()
{
    if (process != nullptr)
    {
        if (isRunning())
        {
            send (bridge::Command::quit, quitTimeoutMs);

            // SQ8L saves its sound banks while it closes; give it the time.
            if (WaitForSingleObject (process, static_cast<DWORD> (isStuck() ? 0 : quitTimeoutMs)) != WAIT_OBJECT_0)
            {
                TerminateProcess (process, 4);
                WaitForSingleObject (process, 1000);
            }
        }

        closeHandle (process);
    }

    if (shared != nullptr)
        UnmapViewOfFile (shared);

    closeHandle (mapping);
    closeHandle (audioEvent);
    closeHandle (commandEvent);
    closeHandle (replyEvent);
}

juce::String BridgeProcess::start (const juce::File& dll)
{
    jassert (process == nullptr);

    if (! getHelperFile().existsAsFile())
        return getHelperFile().getFullPathName() + " is missing";

    const auto error = launch (dll);
    return error.isNotEmpty() ? error : waitUntilReady (dll);
}

juce::String BridgeProcess::launch (const juce::File& dll)
{
    const auto failed = [] (const char* what)
    {
        return "could not start the SQ8L helper: " + juce::String (what) + " (error " + juce::String (static_cast<int> (GetLastError())) + ")";
    };

    SECURITY_ATTRIBUTES inheritable { sizeof (SECURITY_ATTRIBUTES), nullptr, TRUE };

    mapping = CreateFileMappingW (INVALID_HANDLE_VALUE, &inheritable, PAGE_READWRITE, 0, sizeof (bridge::BridgeShared), nullptr);
    audioEvent = CreateEventW (&inheritable, FALSE, FALSE, nullptr);
    commandEvent = CreateEventW (&inheritable, FALSE, FALSE, nullptr);
    replyEvent = CreateEventW (&inheritable, FALSE, FALSE, nullptr);

    if (mapping == nullptr || audioEvent == nullptr || commandEvent == nullptr || replyEvent == nullptr)
        return failed ("no shared memory");

    // A new mapping is all zeros, which is a valid start for every field.
    shared = static_cast<bridge::BridgeShared*> (MapViewOfFile (mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof (bridge::BridgeShared)));

    if (shared == nullptr)
        return failed ("no shared memory");

    void* parent = nullptr;

    if (! DuplicateHandle (GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &parent, SYNCHRONIZE, TRUE, 0))
        return failed ("no process handle");

    auto& header = shared->header;
    header.magic = bridge::protocolMagic;
    header.version = bridge::protocolVersion;
    header.totalSize = sizeof (bridge::BridgeShared);
    header.parentProcess = toSharedHandle (parent);
    header.audioEvent = toSharedHandle (audioEvent);
    header.commandEvent = toSharedHandle (commandEvent);
    header.replyEvent = toSharedHandle (replyEvent);
    dll.getFullPathName().copyToUTF16 (reinterpret_cast<juce::CharPointer_UTF16::CharType*> (shared->control.payload),
                                       bridge::maxPayloadBytes);

    // Only these handles are inherited, whatever else in this process is inheritable.
    HANDLE inherited[] { mapping, audioEvent, commandEvent, replyEvent, parent };
    SIZE_T attributeSize = 0;
    InitializeProcThreadAttributeList (nullptr, 1, 0, &attributeSize);
    std::vector<std::uint8_t> attributeMemory (attributeSize);
    auto* attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST> (attributeMemory.data());

    STARTUPINFOEXW startup {};
    startup.StartupInfo.cb = sizeof (startup);
    startup.StartupInfo.dwFlags = STARTF_FORCEOFFFEEDBACK;
    startup.lpAttributeList = attributes;

    const auto helper = getHelperFile();
    juce::String commandLine = helper.getFullPathName().quoted() + " " + juce::String (toSharedHandle (mapping));
    PROCESS_INFORMATION info {};

    const bool hasAttributes = InitializeProcThreadAttributeList (attributes, 1, 0, &attributeSize) != 0;
    const bool created = hasAttributes
        && UpdateProcThreadAttribute (attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited, sizeof (inherited), nullptr, nullptr)
        && CreateProcessW (helper.getFullPathName().toWideCharPointer(), const_cast<wchar_t*> (commandLine.toWideCharPointer()),
                           nullptr, nullptr, TRUE, EXTENDED_STARTUPINFO_PRESENT, nullptr,
                           helper.getParentDirectory().getFullPathName().toWideCharPointer(),
                           &startup.StartupInfo, &info);
    const auto error = created ? juce::String() : failed (helper.getFileName().toRawUTF8());

    if (hasAttributes)
        DeleteProcThreadAttributeList (attributes);

    closeHandle (parent);

    if (created)
    {
        CloseHandle (info.hThread);
        process = info.hProcess;
        processId = info.dwProcessId;
    }

    return error;
}

juce::String BridgeProcess::waitUntilReady (const juce::File& dll)
{
    HANDLE handles[] { replyEvent, process };
    const auto result = WaitForMultipleObjects (2, handles, FALSE, startTimeoutMs);
    const auto& header = shared->header;

    if (static_cast<bridge::HelperState> (header.state.load()) == bridge::HelperState::ready)
        return {};

    if (result == WAIT_TIMEOUT)
    {
        TerminateProcess (process, 4);
        return "SQ8L did not start within " + juce::String (startTimeoutMs / 1000) + " s";
    }

    return describe (static_cast<bridge::StartError> (header.startError.load()), header, dll);
}

//==============================================================================
bool BridgeProcess::isRunning() const
{
    return process != nullptr && WaitForSingleObject (process, 0) == WAIT_TIMEOUT;
}

bool BridgeProcess::isStuck() const
{
    return shared != nullptr && shared->control.commandSeq.load() != shared->control.replySeq.load();
}

bool BridgeProcess::isEditorOpen() const
{
    return isRunning() && shared->header.editorOpen.load() != 0;
}

void BridgeProcess::allowForeground()
{
    AllowSetForegroundWindow (processId);
}

void BridgeProcess::signalAudio() const noexcept
{
    SetEvent (audioEvent);
}

bool BridgeProcess::sendPrepare (double sampleRate, int maxFrames, int timeoutMs)
{
    const juce::ScopedLock sl (commandLock);

    if (! isRunning() || isStuck())
        return false;

    shared->control.sampleRate = sampleRate;
    shared->control.maxFrames = static_cast<std::uint32_t> (maxFrames);
    return send (bridge::Command::prepare, timeoutMs);
}

bool BridgeProcess::send (bridge::Command command, int timeoutMs, const void* payload, size_t payloadSize, juce::MemoryBlock* reply)
{
    const juce::ScopedLock sl (commandLock);

    if (! isRunning() || isStuck() || payloadSize > bridge::maxPayloadBytes)
        return false;

    auto& control = shared->control;

    if (payloadSize > 0)
        std::memcpy (control.payload, payload, payloadSize);

    control.command = static_cast<std::uint32_t> (command);
    control.payloadSize = static_cast<std::uint32_t> (payloadSize);
    control.succeeded = 0;
    control.commandSeq.fetch_add (1, std::memory_order_release);
    SetEvent (commandEvent);

    if (! waitForReply (timeoutMs) || control.succeeded == 0)
        return false;

    if (reply != nullptr)
        reply->replaceAll (control.payload, juce::jmin (control.payloadSize, bridge::maxPayloadBytes));

    return true;
}

bool BridgeProcess::waitForReply (int timeoutMs)
{
    const auto end = GetTickCount64() + static_cast<ULONGLONG> (timeoutMs);
    HANDLE handles[] { replyEvent, process };

    // The event may still be set from an earlier, late answer, so the numbers decide.
    while (isStuck())
    {
        const auto now = GetTickCount64();

        if (now >= end || WaitForMultipleObjects (2, handles, FALSE, static_cast<DWORD> (end - now)) != WAIT_OBJECT_0)
            return ! isStuck();
    }

    return true;
}
} // namespace glitter::audio
