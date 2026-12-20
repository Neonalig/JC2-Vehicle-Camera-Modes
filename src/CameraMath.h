#pragma once

#include <cmath>

struct Vec3
{
    float x, y, z;
};

inline Vec3 operator+(Vec3 a, Vec3 b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

inline Vec3 operator-(Vec3 a, Vec3 b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

inline Vec3 operator*(Vec3 a, float scale)
{
    return {a.x * scale, a.y * scale, a.z * scale};
}

inline bool Finite(Vec3 v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

struct PassengerOrbit
{
    unsigned long long closeSince{};
    bool raised{};

    void Observe(Vec3 requested, Vec3 actual, unsigned long long now)
    {
        if (!Finite(actual) || !Finite(requested) || std::hypot(requested.x, requested.z) < 3 ||
            std::hypot(actual.x, actual.z) > 2.25f || actual.y < -1.2f || actual.y > 2.6f)
            closeSince = 0;
        else if (!closeSince)
            closeSince = now;
        else if (now - closeSince >= 200)
            raised = true;
    }

    void ClearRoof(Vec3& eye, Vec3& target, Vec3 rider) const
    {
        if (!raised || !Finite(target) || !Finite(eye) || !Finite(rider))
            return;
        // Keep the collision ray above the cabin for the rest of this ride.
        const float lift = std::fmin(2.5f, std::fmax(0.0f, rider.y + 2.2f - std::fmin(eye.y, target.y)));
        eye.y += lift;
        target.y += lift;
    }
};

inline bool RecoverPassengerView(Vec3& eye, Vec3& target, Vec3& up, Vec3 rider, Vec3 back)
{
    if (!Finite(eye) || !Finite(target) || !Finite(rider) || !Finite(back))
        return false;
    const Vec3 offset = eye - rider;
    if (std::hypot(offset.x, offset.z) > 1.85f || offset.y < -1.2f || offset.y > 2.4f)
        return false;
    const Vec3 orbit = eye - target;
    if (std::hypot(orbit.x, orbit.z) > 0.45f)
        back = orbit;
    const float length = std::hypot(back.x, back.z);
    if (length < 0.01f)
        return false;
    const Vec3 heading{back.x / length, 0, back.z / length};
    target = rider + Vec3{0, 0.9f, 0};
    eye = target + heading * 4.8f + Vec3{0, 2.0f, 0};
    up = Vec3{0, 12.0f / 13.0f, 0} - heading * (5.0f / 13.0f);
    return true;
}

/// Downward view pitch of High Chase, in radians.
constexpr float kHighChaseLook = 0.2094395f;
/// High Chase eye distance from the orbit pivot, as a multiple of the stock distance.
constexpr float kHighChaseDistance = 1.3f;

/// Moves the eye up and back from the stock orbit and aims ahead of the vehicle.
/// <param name="elevation">Eye angle above the orbit pivot, in radians.</param>
inline bool HighChase(Vec3& eye, Vec3& target, Vec3& up, float elevation)
{
    const Vec3 back = eye - target;
    const float horizontal = std::hypot(back.x, back.z);
    const float distance = kHighChaseDistance * std::hypot(horizontal, back.y);
    if (!std::isfinite(distance) || horizontal < 0.001f)
        return false;

    const Vec3 heading{back.x / horizontal, 0, back.z / horizontal};
    const float height = distance * std::sin(elevation);
    const float behind = distance * std::cos(elevation);
    eye = target + heading * behind + Vec3{0, height, 0};
    // Aim where the view line meets the pivot height ahead of the vehicle.
    target = target - heading * (height / std::tan(kHighChaseLook) - behind);
    up = Vec3{0, std::cos(kHighChaseLook), 0} - heading * std::sin(kHighChaseLook);
    return true;
}

inline bool RaiseCamera(Vec3& eye, Vec3 target, Vec3& up, float pitch)
{
    const Vec3 back = eye - target;
    const float horizontal = std::hypot(back.x, back.z);
    const float distance = std::hypot(horizontal, back.y);
    if (!std::isfinite(distance) || horizontal < 0.001f)
        return false;

    const Vec3 heading{back.x / horizontal, 0, back.z / horizontal};
    const float sine = std::sin(pitch);
    const float cosine = std::cos(pitch);
    eye = target + (heading * cosine + Vec3{0, sine, 0}) * distance;
    up = Vec3{0, cosine, 0} - heading * sine;
    return true;
}
