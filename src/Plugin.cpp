#include "JC2Settings.h"
#include <Windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <cstring>
#include "CameraMath.h"
#include "JC2Logging.h"
#include "JC2Startup.h"
#include "JC2Handlers.h"
#include "JC2Controls.h"
#include "JC2Callbacks.h"

namespace
{
constexpr DWORD kLandCameraUpdateSlot = 0xAB87F4;
constexpr DWORD kLandCameraUpdate = 0x146810;
/// Camera update the hook forwards to: the stock method, or another mod's hook found in the slot.
void* nextLandCameraUpdate{};
constexpr DWORD kBoneWorldTransform = 0x277D60;
constexpr DWORD kPlayerManager = 0xD8FB24;
constexpr DWORD kPlayerVtable = 0xAB881C;
constexpr DWORD kInputSettings = 0xD96074;


struct Transform
{
    Vec3 right;
    float rightW;
    Vec3 up;
    float upW;
    Vec3 back;
    float backW;
    Vec3 position;
    float positionW;
};

struct CameraFrame
{
    Transform primary;
    Transform secondary;
    float yawDelta;
    float pitchDelta;
    Vec3 primaryOffset;
    Vec3 secondaryOffset;
    Vec3 eye;
    Vec3 target;
    Vec3 up;
};

static_assert(offsetof(CameraFrame, primaryOffset) == 0x88);
static_assert(offsetof(CameraFrame, secondaryOffset) == 0x94);
static_assert(offsetof(CameraFrame, eye) == 0xA0);
static_assert(offsetof(CameraFrame, target) == 0xAC);
static_assert(offsetof(CameraFrame, up) == 0xB8);

enum class Mode { Orbit, High, Raised, FirstPerson };

struct CameraSession
{
    const void* camera{};
    const void* vehicle{};
    ULONGLONG updated{};
    int key{};
    bool keyHeld{true};
    Mode mode{Mode::Orbit};
    ULONGLONG nextLog{};
    PassengerOrbit passenger{};
};

using CameraUpdate = void(__thiscall*)(void*, CameraFrame*);

BYTE* image;
const jc2::ControlsV2* controls;
LONG initialized;
std::atomic<int> cycleKey{VK_RIGHT};
std::atomic<float> chasePitch{0.7330383f};
std::atomic<float> highPitch{0.4188790f};
std::atomic<float> eyeHeight{0.06f};
std::atomic<float> eyeForward{0.12f};
jc2::logging::Live pluginLog;
jc2::LiveSettings liveSettings{"jc2.vehicle-camera-modes"};
std::filesystem::path root;
SRWLOCK settingsLock = SRWLOCK_INIT;
ULONGLONG nextSettingsCheck;

template<class T>
T& Field(void* object, size_t offset)
{
    return *reinterpret_cast<T*>(static_cast<BYTE*>(object) + offset);
}

void Log(const char* message)
{
    pluginLog.Write(message);
}

const BYTE* LocalPlayer()
{
    auto* manager = Field<BYTE*>(image, kPlayerManager);
    auto* player = manager ? Field<BYTE*>(manager, 0x3570) : nullptr;
    auto* owner = player ? Field<BYTE*>(player, 0x48) : nullptr;
    return owner && Field<BYTE*>(owner, 0) == image + kPlayerVtable &&
        Field<float>(owner, 0xE8) > 0.0f ? owner : nullptr;
}

bool GameplayFocused()
{
    DWORD process{};
    const HWND window = GetForegroundWindow();
    if (!window || !GetWindowThreadProcessId(window, &process) || process != GetCurrentProcessId())
        return false;
    auto* input = Field<BYTE*>(image, kInputSettings);
    const auto context = input ? Field<unsigned>(input, 0x164) : 2;
    return context != 2 && context != 3;
}

int NativeKey(unsigned key)
{
    if (key >= 'A' && key <= 'Z')
        return static_cast<int>(key - 'A');
    if (key >= '1' && key <= '9')
        return static_cast<int>(26 + key - '1');
    if (key >= VK_F1 && key <= VK_F12)
        return static_cast<int>(36 + key - VK_F1);

    switch (key)
    {
    case '0': return 35;
    case VK_SPACE: return 48;
    case VK_RETURN: return 50;
    case VK_LSHIFT: return 51;
    case VK_RSHIFT: return 52;
    case VK_LCONTROL: return 53;
    case VK_RCONTROL: return 54;
    case VK_UP: return 55;
    case VK_DOWN: return 56;
    case VK_LEFT: return 57;
    case VK_RIGHT: return 58;
    case VK_ESCAPE: return 62;
    case VK_TAB: return 65;
    case VK_LMENU: return 77;
    case VK_RMENU: return 84;
    case VK_LBUTTON: return 109;
    case VK_RBUTTON: return 110;
    case VK_MBUTTON: return 111;
    default: return -1;
    }
}

bool FirstPerson(CameraFrame* frame, const Transform& vehicleBasis, const BYTE* player)
{
    auto* character = const_cast<BYTE*>(player);
    auto* animation = Field<BYTE*>(character, 0x2F8);
    const int headIndex = Field<int>(character, 0x434);
    if (!animation || !Field<void*>(animation, 0x6C) || headIndex < 0)
        return false;

    using BoneTransform = void(__thiscall*)(const BYTE*, int, Transform*);
    Transform head{};
    reinterpret_cast<BoneTransform>(image + kBoneWorldTransform)(player, headIndex, &head);
    if (!Finite(head.position) || head.positionW == 0.0f ||
        !Finite(vehicleBasis.back) || !Finite(vehicleBasis.up))
        return false;

    // Follow the animated head without inheriting glances away from the road.
    frame->eye = head.position + vehicleBasis.up * eyeHeight.load() - vehicleBasis.back * eyeForward.load();
    frame->target = frame->eye - vehicleBasis.back;
    frame->up = vehicleBasis.up;
    return true;
}

bool TaxiPassenger(const BYTE* player)
{
    const auto transport = GetModuleHandleW(L"JC2CutContentTransport.asi");
    if (!transport)
        return false;
    using Passenger = bool(__cdecl*)(const void*);
    const auto passenger = reinterpret_cast<Passenger>(GetProcAddress(transport, "JC2TaxiPassengerV1"));
    return passenger && passenger(player);
}

void ReadSettings(const std::filesystem::path& config)
{
    constexpr auto section = L"Camera";
    // Zero leaves the cycle unbound. Codes outside the virtual-key range keep the current key.
    const unsigned key = GetPrivateProfileIntW(section, L"CycleKey", VK_RIGHT, config.c_str());
    if (key <= 0xFE)
        cycleKey = static_cast<int>(key);
    const auto setting = [&](const wchar_t* name, int fallback, int low, int high) {
        const auto value = static_cast<int>(GetPrivateProfileIntW(section, name, fallback, config.c_str()));
        return static_cast<float>(std::clamp(value, low, high));
    };
    chasePitch = 0.01745329252f * setting(L"ChasePitch", 42, 20, 75);
    highPitch = 0.01745329252f * setting(L"HighChasePitch", 24, 15, 40);
    eyeHeight = 0.01f * setting(L"HeadHeightCm", 6, -30, 30);
    eyeForward = 0.01f * setting(L"HeadForwardCm", 12, -30, 30);
    pluginLog.Enable(jc2::logging::Enabled(config.c_str(), section));
}

/// Re-reads the saved settings after a Mods menu save.
/// <remarks>Checks at most once a second. Skips while another thread checks.</remarks>
void RefreshSettings()
{
    if (root.empty() || !TryAcquireSRWLockExclusive(&settingsLock))
        return;
    const auto now = GetTickCount64();
    const bool due = now >= nextSettingsCheck;
    if (due)
        nextSettingsCheck = now + 1000;
    if (due && liveSettings.Changed())
    {
        ReadSettings(jc2::SettingsFile(root, "jc2.vehicle-camera-modes", L"JC2VehicleCameraModes.ini"));
        char message[200];
        sprintf_s(message, "Applied saved settings: cycle key %d (native %d), high chase pitch %.0f degrees, chase pitch %.0f degrees, "
            "head height %.0f cm, head forward %.0f cm.\n",
            cycleKey.load(), NativeKey(static_cast<unsigned>(cycleKey.load())), highPitch.load() / 0.01745329252f,
            chasePitch.load() / 0.01745329252f, eyeHeight.load() * 100.0f, eyeForward.load() * 100.0f);
        Log(message);
    }
    ReleaseSRWLockExclusive(&settingsLock);
}

void __fastcall UpdateLandCamera(void* camera, void*, CameraFrame* frame)
{
    const jc2::HandlerScope handler("VehicleCameraModes::UpdateLandCamera");
    RefreshSettings();
    const auto native = reinterpret_cast<CameraUpdate>(nextLandCameraUpdate);
    const auto* player = LocalPlayer();
    auto* target = Field<BYTE*>(camera, 0x98);
    const auto* vehicle = target ? Field<void*>(target, 0x78) : nullptr;
    static thread_local CameraSession session;
    const auto now = GetTickCount64();
    const int key = cycleKey.load();
    const int nativeCycleKey = NativeKey(static_cast<unsigned>(key));
    const bool keyDown = key && (GetAsyncKeyState(key) & 0x8000) != 0;
    if (!player || !vehicle || session.camera != camera || session.vehicle != vehicle ||
        now - session.updated > 750)
    {
        session = {camera, vehicle, now, key, keyDown, Mode::Orbit};
    }
    // A rebound key that is already down must be released before it cycles.
    if (session.key != key)
    {
        session.key = key;
        session.keyHeld = keyDown;
    }
    session.updated = now;

    if (!player || !vehicle || !GameplayFocused())
    {
        session.keyHeld = keyDown;
        native(camera, frame);
        return;
    }

    // Only keys with a native code can be checked against the active interaction prompt.
    if (keyDown && !session.keyHeld &&
        (nativeCycleKey < 0 || !controls->occupied(static_cast<unsigned>(nativeCycleKey), nullptr)))
    {
        session.nextLog = 0;
        switch (session.mode)
        {
        case Mode::Orbit: session.mode = Mode::High; Log("High Chase selected.\n"); break;
        case Mode::High: session.mode = Mode::Raised; Log("Raised Chase selected.\n"); break;
        case Mode::Raised: session.mode = Mode::FirstPerson; Log("First Person selected.\n"); break;
        case Mode::FirstPerson: session.mode = Mode::Orbit; Log("Stock Orbit selected.\n"); break;
        }
    }
    session.keyHeld = keyDown;

    const auto vehicleBasis = frame->primary;
    native(camera, frame);
    if (session.mode != Mode::FirstPerson && TaxiPassenger(player))
    {
        const auto rider = Field<Vec3>(const_cast<BYTE*>(player), 0x18C);
        const auto relative = frame->eye - rider;
        auto* manager = Field<BYTE*>(image, 0xD919F4);
        auto* active = manager ? Field<BYTE*>(manager, 0x10) : nullptr;
        const Vec3 actual = active ? Field<Transform>(active, 0x24).position - rider : relative;
        session.passenger.Observe(relative, actual, now);
        const bool recovered = RecoverPassengerView(frame->eye, frame->target, frame->up, rider, vehicleBasis.back);
        session.passenger.ClearRoof(frame->eye, frame->target, rider);
        if (pluginLog.Enabled() && now >= session.nextLog)
        {
            char message[220];
            sprintf_s(message, "Taxi orbit requested (%.2f %.2f %.2f), active (%.2f %.2f %.2f), recovery %d, raised %d.\n",
                relative.x, relative.y, relative.z, actual.x, actual.y, actual.z, recovered, session.passenger.raised);
            Log(message);
            session.nextLog = now + 500;
        }
    }
    else
        session.passenger = {};
    if (session.mode == Mode::Orbit)
        return;

    // Apply the view after the native orbit, speed smoothing and recentering.
    const auto stock = frame->eye;
    const bool applied = session.mode == Mode::High ? HighChase(frame->eye, frame->target, frame->up, highPitch.load())
        : session.mode == Mode::Raised ? RaiseCamera(frame->eye, frame->target, frame->up, chasePitch.load())
        : FirstPerson(frame, vehicleBasis, player);
    if (pluginLog.Enabled() && now >= session.nextLog)
    {
        char message[256];
        sprintf_s(message, "%s %s. Stock (%.2f %.2f %.2f), eye (%.2f %.2f %.2f), target (%.2f %.2f %.2f).\n",
            session.mode == Mode::High ? "High Chase" : session.mode == Mode::Raised ? "Raised Chase" : "First Person",
            applied ? "active" : "unavailable",
            stock.x, stock.y, stock.z, frame->eye.x, frame->eye.y, frame->eye.z,
            frame->target.x, frame->target.y, frame->target.z);
        Log(message);
        session.nextLog = now + 2000;
    }
}

void LoadSettings()
{
    wchar_t path[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (!length || length >= ARRAYSIZE(path))
        return;
    const auto folder = std::filesystem::path(path).parent_path();
    const auto config = jc2::SettingsFile(folder, "jc2.vehicle-camera-modes", L"JC2VehicleCameraModes.ini");
    pluginLog.Begin((folder / L"JC2VehicleCameraModes.log").c_str(), jc2::logging::Enabled(config.c_str(), L"Camera"));
    ReadSettings(config);
    root = folder;
    char message[96];
    sprintf_s(message, "Cycle key %d, native key %d.\n", cycleKey.load(), NativeKey(static_cast<unsigned>(cycleKey.load())));
    Log(message);
}
}

extern "C" __declspec(dllexport) void __cdecl InitializeASI()
{
    if (InterlockedExchange(&initialized, 1) != 0)
        return;
    LoadSettings();
    image = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));

    controls = jc2::GetControlsV2();
    if (!controls)
    {
        Log("Vehicle Camera Modes requires Asset Composition 0.7.12 or later.\n");
        return;
    }
    jc2::QueueStartup("VehicleCameraModes::Install", [] {
        auto** slot = reinterpret_cast<void**>(image + kLandCameraUpdateSlot);
        nextLandCameraUpdate = *slot;
        if (nextLandCameraUpdate != image + kLandCameraUpdate)
        {
            char message[96];
            sprintf_s(message, "Land vehicle camera slot already leads to %p. Chained to it.\n", nextLandCameraUpdate);
            Log(message);
        }
        const bool installed =
            jc2::ReplaceCallback(slot, nextLandCameraUpdate, reinterpret_cast<void*>(&UpdateLandCamera));
        Log(installed ? "Land vehicle camera callback installed.\n" :
                        "Could not replace the land vehicle camera callback.\n");
        return installed;
    }, pluginLog.Enabled() ? pluginLog.Path() : nullptr);
}
