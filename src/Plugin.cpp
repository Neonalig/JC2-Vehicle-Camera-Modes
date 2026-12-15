#include <Windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <cstring>

namespace
{
constexpr DWORD kTimestamp = 0x4C1B5791;
constexpr DWORD kImageSize = 0x10D2000;
constexpr DWORD kLandCameraUpdateSlot = 0xAB87F4;
constexpr DWORD kLandCameraUpdate = 0x146810;
constexpr DWORD kResolveCameraPositions = 0x288380;
constexpr DWORD kPlayerManager = 0xD8FB24;
constexpr DWORD kPlayerVtable = 0xAB881C;
constexpr DWORD kInputSettings = 0xD96074;
constexpr DWORD kHudManager = 0xD8FC20;

struct Vec3
{
    float x, y, z;
};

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
};

static_assert(offsetof(CameraFrame, primaryOffset) == 0x88);
static_assert(offsetof(CameraFrame, secondaryOffset) == 0x94);

enum class Mode { Orbit, Raised, FirstPerson };

struct CameraSession
{
    const void* camera{};
    const void* vehicle{};
    ULONGLONG updated{};
    bool keyHeld{true};
    Mode mode{Mode::Orbit};
};

using CameraUpdate = void(__thiscall*)(void*, CameraFrame*);

BYTE* image;
LONG initialized;
int cycleKey = VK_RIGHT;
unsigned nativeCycleKey = 58;
float chasePitch = -0.7330383f;
float eyeHeight = 0.75f;
float eyeForward = 0.42f;
wchar_t logPath[MAX_PATH];

template<class T>
T& Field(void* object, size_t offset)
{
    return *reinterpret_cast<T*>(static_cast<BYTE*>(object) + offset);
}

void Log(const char* message)
{
    if (!logPath[0])
        return;
    FILE* file = nullptr;
    if (_wfopen_s(&file, logPath, L"a") == 0)
    {
        std::fputs(message, file);
        std::fclose(file);
    }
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

bool InteractionUsesCycleKey()
{
    const auto* hud = Field<const BYTE*>(image, kHudManager);
    if (!hud)
        return false;

    auto* buttons = const_cast<BYTE*>(hud) + 0x1C0;
    // The HUD publishes one buffer while gameplay fills the other.
    for (unsigned slot = 0; slot < 6; ++slot)
    {
        for (unsigned buffer = 0; buffer < 2; ++buffer)
        {
            if (Field<unsigned>(buttons, 0x10 + slot * 8 + buffer * 4) != nativeCycleKey)
                continue;
            auto* label = buttons + 0x70 + slot * 0x38 + buffer * 0x1C;
            const auto length = Field<unsigned>(label, 0x14);
            const auto capacity = Field<unsigned>(label, 0x18);
            if (!length || capacity < 15 || length > capacity)
                continue;
            const auto* text = capacity == 15 ? reinterpret_cast<const char*>(label + 4)
                                              : Field<const char*>(label, 4);
            if (text && !(length == 2 && std::memcmp(text, "-1", 2) == 0))
                return true;
        }
    }
    return false;
}
bool Finite(Vec3 point)
{
    return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}

void RaisedChase(void* camera, CameraFrame* frame, CameraUpdate native)
{
    auto& pitch = Field<float>(camera, 0x0C);
    auto& autoPitch = Field<float>(camera, 0x94);
    auto& lowerPitch = Field<float>(camera, 0x18);
    auto& upperPitch = Field<float>(camera, 0x1C);
    const float previousPitch = pitch;
    const float previousAutoPitch = autoPitch;
    const float previousLowerPitch = lowerPitch;
    const float previousUpperPitch = upperPitch;
    const float pitchDelta = frame->pitchDelta;
    pitch = chasePitch;
    autoPitch = 0.0f;
    lowerPitch = upperPitch = chasePitch;
    frame->pitchDelta = 0.0f;

    native(camera, frame);

    frame->pitchDelta = pitchDelta;
    upperPitch = previousUpperPitch;
    lowerPitch = previousLowerPitch;
    autoPitch = previousAutoPitch;
    pitch = previousPitch;
}

void FirstPerson(void* camera, CameraFrame* frame, const Transform& vehicleBasis, const BYTE* player)
{
    const auto seat = Field<Vec3>(const_cast<BYTE*>(player), 0x18C);
    const auto up = vehicleBasis.up;
    const auto back = vehicleBasis.back;
    if (!Finite(seat) || !Finite(up) || !Finite(back))
        return;

    const Vec3 eye{
        seat.x + up.x * eyeHeight - back.x * eyeForward,
        seat.y + up.y * eyeHeight - back.y * eyeForward,
        seat.z + up.z * eyeHeight - back.z * eyeForward,
    };
    frame->primary = frame->secondary = vehicleBasis;
    frame->primary.position = frame->secondary.position = eye;
    const auto primaryOffset = frame->primaryOffset;
    const auto secondaryOffset = frame->secondaryOffset;
    frame->primaryOffset = frame->secondaryOffset = {};
    reinterpret_cast<CameraUpdate>(image + kResolveCameraPositions)(camera, frame);
    frame->primaryOffset = primaryOffset;
    frame->secondaryOffset = secondaryOffset;
}

void __fastcall UpdateLandCamera(void* camera, void*, CameraFrame* frame)
{
    const auto native = reinterpret_cast<CameraUpdate>(image + kLandCameraUpdate);
    const auto* player = LocalPlayer();
    auto* target = Field<BYTE*>(camera, 0x98);
    const auto* vehicle = target ? Field<void*>(target, 0x78) : nullptr;
    static thread_local CameraSession session;
    const auto now = GetTickCount64();
    const bool keyDown = (GetAsyncKeyState(cycleKey) & 0x8000) != 0;
    if (!player || !vehicle || session.camera != camera || session.vehicle != vehicle ||
        now - session.updated > 750)
    {
        session = {camera, vehicle, now, keyDown, Mode::Orbit};
    }
    session.updated = now;

    if (!player || !vehicle || !GameplayFocused())
    {
        session.keyHeld = keyDown;
        native(camera, frame);
        return;
    }

    if (keyDown && !session.keyHeld && !InteractionUsesCycleKey())
    {
        switch (session.mode)
        {
        case Mode::Orbit: session.mode = Mode::Raised; Log("Raised Chase selected.\n"); break;
        case Mode::Raised: session.mode = Mode::FirstPerson; Log("First Person selected.\n"); break;
        case Mode::FirstPerson: session.mode = Mode::Orbit; Log("Stock Orbit selected.\n"); break;
        }
    }
    session.keyHeld = keyDown;

    if (session.mode == Mode::Raised)
        RaisedChase(camera, frame, native);
    else
    {
        const auto vehicleBasis = frame->primary;
        native(camera, frame);
        if (session.mode == Mode::FirstPerson)
            FirstPerson(camera, frame, vehicleBasis, player);
    }
}

bool SupportedGame()
{
    if (!image || Field<WORD>(image, 0) != IMAGE_DOS_SIGNATURE)
        return false;
    const auto& nt = Field<IMAGE_NT_HEADERS32>(image, Field<DWORD>(image, 0x3C));
    return nt.Signature == IMAGE_NT_SIGNATURE && nt.FileHeader.Machine == IMAGE_FILE_MACHINE_I386 &&
        nt.FileHeader.TimeDateStamp == kTimestamp && nt.OptionalHeader.SizeOfImage == kImageSize;
}

void LoadSettings()
{
    wchar_t path[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (!length || length >= ARRAYSIZE(path))
        return;
    auto* separator = std::wcsrchr(path, L'\\');
    if (!separator)
        return;
    const size_t directory = separator + 1 - path;
    if (wcscpy_s(separator + 1, ARRAYSIZE(path) - directory, L"JC2VehicleCameraModes.ini") != 0)
        return;

    constexpr auto section = L"Camera";
    const unsigned key = GetPrivateProfileIntW(section, L"CycleKey", VK_RIGHT, path);
    const int nativeKey = NativeKey(key);
    if (nativeKey >= 0)
    {
        cycleKey = static_cast<int>(key);
        nativeCycleKey = static_cast<unsigned>(nativeKey);
    }
    const auto setting = [&](const wchar_t* name, int fallback, int low, int high) {
        const auto value = static_cast<int>(GetPrivateProfileIntW(section, name, fallback, path));
        return static_cast<float>(std::clamp(value, low, high));
    };
    chasePitch = -0.01745329252f * setting(L"ChasePitch", 42, 20, 75);
    eyeHeight = 0.01f * setting(L"EyeHeightCm", 75, 0, 200);
    eyeForward = 0.01f * setting(L"EyeForwardCm", 42, 0, 200);

    if (GetPrivateProfileIntW(section, L"Logging", 0, path) == 1 &&
        wcscpy_s(separator + 1, ARRAYSIZE(path) - directory, L"JC2VehicleCameraModes.log") == 0)
    {
        wcscpy_s(logPath, path);
        DeleteFileW(logPath);
    }
}
}

extern "C" __declspec(dllexport) void __cdecl InitializeASI()
{
    if (InterlockedExchange(&initialized, 1) != 0)
        return;
    LoadSettings();
    image = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if (!SupportedGame())
    {
        Log("Unsupported Just Cause 2 executable.\n");
        return;
    }

    auto* slot = reinterpret_cast<void* volatile*>(image + kLandCameraUpdateSlot);
    DWORD protection{};
    if (!VirtualProtect(image + kLandCameraUpdateSlot, sizeof(void*), PAGE_READWRITE, &protection))
    {
        Log("Could not access the land vehicle camera callback.\n");
        return;
    }
    const auto original = image + kLandCameraUpdate;
    const auto previous = InterlockedCompareExchangePointer(slot, reinterpret_cast<void*>(&UpdateLandCamera), original);
    DWORD ignored{};
    VirtualProtect(image + kLandCameraUpdateSlot, sizeof(void*), protection, &ignored);
    Log(previous == original ? "Land vehicle camera callback installed.\n" :
                              "The land vehicle camera callback is already modified.\n");
}
