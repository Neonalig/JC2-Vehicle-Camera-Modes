#include "../src/CameraMath.h"

int main()
{
    const Vec3 target{2000, 80, 3500};
    Vec3 up{};
    for (int i = 0; i <= 100; ++i)
    {
        Vec3 eye = target + Vec3{3, 5 - i * 0.05f, -4};
        const float distance = std::hypot(5.0f, eye.y - target.y);
        constexpr float pitch = 0.7330383f;
        if (!RaiseCamera(eye, target, up, pitch))
            return 1;
        const Vec3 back = eye - target;
        const float horizontal = std::hypot(back.x, back.z);
        if (std::abs(std::atan2(back.y, horizontal) - pitch) > 0.001f ||
            std::abs(std::hypot(horizontal, back.y) - distance) > 0.001f ||
            std::abs(back.x / back.z + 0.75f) > 0.001f ||
            std::abs(back.x * up.x + back.y * up.y + back.z * up.z) > 0.001f)
            return 2;
    }
    Vec3 eye = target;
    return RaiseCamera(eye, target, up, 0.7f) ? 3 : 0;
}
