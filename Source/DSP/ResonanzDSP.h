#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace resonanz
{
// ---------- Safety helpers ----------
inline float sanitize (float x) noexcept
{
    if (! std::isfinite (x)) return 0.0f;           // NaN / Inf
    if (std::abs (x) < 1.0e-20f) return 0.0f;       // denormal flush
    return x;
}

// Topology-preserving-transform state variable filter (stable under modulation)
struct SVF
{
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    void set (double fs, float freq, float q)
    {
        freq = std::clamp (freq, 20.0f, (float) (fs * 0.45));
        g  = (float) std::tan (3.14159265358979 * freq / fs);
        k  = 1.0f / std::max (0.1f, q);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }
    // returns band-pass, writes low & high
    inline float process (float v0, float& lp, float& hp) noexcept
    {
        float v3 = v0 - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = sanitize (2.0f * v1 - ic1);
        ic2 = sanitize (2.0f * v2 - ic2);
        lp = v2; hp = v0 - k * v1 - v2;
        return v1;
    }
};

// Physical modal resonator: discretised damped mass-spring (2-pole resonator).
// A bank of these models the acoustic resonances of the vocal tract that
// produce sibilance ("s", "sh", "ch"), giving a tonal-aware detector.
struct ModalResonator
{
    float b0 = 0, a1 = 0, a2 = 0, y1 = 0, y2 = 0;
    void set (double fs, float freq, float decayMs)
    {
        freq = std::clamp (freq, 20.0f, (float) (fs * 0.45));
        const double r = std::exp (-1.0 / (std::max (0.05f, decayMs) * 0.001 * fs));
        const double w = 2.0 * 3.14159265358979 * freq / fs;
        a1 = (float) (2.0 * r * std::cos (w));
        a2 = (float) (-r * r);
        b0 = (float) ((1.0 - r * r) * 0.5);  // normalised gain
    }
    void reset() { y1 = y2 = 0; }
    inline float process (float x) noexcept
    {
        float y = b0 * x + a1 * y1 + a2 * y2;
        y2 = y1; y1 = sanitize (y);
        return y;
    }
};

// Mass-spring-damper gain-reduction actuator.
// The detector "force" pulls a virtual mass; its displacement is the gain
// reduction in dB. Mass = inertia (attack feel), Damping = release/overshoot.
struct MassSpringActuator
{
    float x = 0, v = 0;
    void reset() { x = v = 0; }
    inline float process (float target, float stiffness, float damping, float mass, float dt) noexcept
    {
        // semi-implicit Euler, unconditionally well-behaved for our ranges
        const float force = stiffness * (target - x) - damping * v;
        v += (force / mass) * dt;
        x += v * dt;
        x = std::clamp (x, 0.0f, 60.0f);
        if (x == 0.0f && v < 0.0f) v = 0.0f;
        v = sanitize (v); x = sanitize (x);
        return x;
    }
};

// Safety stage: soft clipper + fast peak limiter with smooth release.
struct SafetyLimiter
{
    float env = 1.0f, relCoef = 0.999f;
    void prepare (double fs) { relCoef = (float) std::exp (-1.0 / (0.08 * fs)); env = 1.0f; }
    inline float process (float x, float ceiling, bool clip) noexcept
    {
        x = sanitize (x);
        if (clip) // cubic soft clip region above 0.8 * ceiling
        {
            const float t = 0.8f * ceiling, a = std::abs (x);
            if (a > t)
            {
                const float over = (a - t) / (ceiling - t + 1.0e-9f);
                const float shaped = t + (ceiling - t) * std::tanh (over);
                x = std::copysign (shaped, x);
            }
        }
        const float a = std::abs (x);
        const float needed = a > ceiling ? ceiling / a : 1.0f;
        env = needed < env ? needed : needed + relCoef * (env - needed);
        float y = x * env;
        return sanitize (std::clamp (y, -ceiling, ceiling)); // hard brickwall guarantee
    }
};
} // namespace resonanz
