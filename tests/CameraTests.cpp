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
    PassengerOrbit orbit;
    const Vec3 requested{1.02f, 1.69f, 5.53f};
    orbit.Observe(requested, {0, 1, 0}, 1000);
    orbit.Observe(requested, requested, 1200);
    orbit.Observe(requested, {0, 1, 0}, 1400);
    if (orbit.raised)
        return 6;
    orbit.Observe(requested, {0, 1, 0}, 1650);
    Vec3 desired = target + requested, pivot = target;
    orbit.ClearRoof(desired, pivot, target);
    if (!orbit.raised || pivot.y < target.y + 2.1f || std::abs(desired.y - pivot.y - requested.y) > 0.001f)
        return 7;
    Vec3 aim = target;
    Vec3 roof = target + Vec3{0, 1.2f, 0.2f};
    if (!RecoverPassengerView(roof, aim, up, target, {0, 0, 1}) || roof.z - target.z < 4 ||
        RecoverPassengerView(roof, aim, up, target, {0, 0, 1}))
        return 4;
    Vec3 overhead = target + Vec3{0, 6, 0};
    if (RecoverPassengerView(overhead, aim, up, target, {0, 0, 1}))
        return 5;
    Vec3 eye = target;
    return RaiseCamera(eye, target, up, 0.7f) ? 3 : 0;
}
