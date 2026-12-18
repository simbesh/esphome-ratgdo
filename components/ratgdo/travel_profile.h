#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace esphome::ratgdo {

// Time is a fraction of the full run in this direction. Position is always
// the fraction open, so a closing curve runs from position 1 down to 0.
struct TravelPoint {
    float time;
    float position;
};

struct TravelProfile {
    const TravelPoint* points;
    size_t count;
    float stop_lead_ms;

    // Use the same segments for timing and reporting. A partial run starts
    // at the time coordinate of its actual starting position on this curve.
    float position_after(float start, float elapsed_ms, float full_ms) const
    {
        return interpolate(time_at(start) + elapsed_ms / full_ms, &TravelPoint::time, &TravelPoint::position);
    }

    float stop_after_ms(float start, float target, float full_ms) const
    {
        return (time_at(target) - time_at(start)) * full_ms - stop_lead_ms;
    }

private:
    float time_at(float position) const
    {
        return interpolate(position, &TravelPoint::position, &TravelPoint::time);
    }

    // Code generation guarantees strictly monotone axes and both endpoints.
    float interpolate(float value, float TravelPoint::* x, float TravelPoint::* y) const
    {
        const bool ascending = points[0].*x < points[count - 1].*x;
        for (size_t i = 1; i < count; ++i) {
            const auto& a = points[i - 1];
            const auto& b = points[i];
            if (ascending ? value <= b.*x : value >= b.*x) {
                const float fraction = (value - a.*x) / (b.*x - a.*x);
                return a.*y + fraction * (b.*y - a.*y);
            }
        }
        return points[count - 1].*y;
    }
};

// A tape measurement calibrates the interval between command dispatches.
// The OPENING and STOPPED reports can each arrive with different latency.
struct OpeningTimer {
    uint32_t delay_ms { 0 };
    std::optional<uint32_t> command_ms;
    std::optional<uint32_t> stop_ms;

    float stop_after_ms(float travel_ms, bool from_closed) const
    {
        return travel_ms + (from_closed ? delay_ms : 0);
    }

    void begin(uint32_t now, bool from_closed)
    {
        reset();
        if (from_closed && delay_ms != 0)
            command_ms = now;
    }

    void record_stop(uint32_t now)
    {
        if (command_ms)
            stop_ms = now;
    }

    // Only use the measured interval for a prompt acknowledgement of our
    // timed STOP. A manual stop or missing reply must not pin the position.
    uint32_t elapsed_ms(uint32_t now, uint32_t motion_ms, bool stopped) const
    {
        if (!command_ms || !stopped || !stop_ms || now - *stop_ms > 1000)
            return motion_ms;
        const uint32_t interval = *stop_ms - *command_ms;
        return interval > delay_ms ? interval - delay_ms : 0;
    }

    void reset()
    {
        command_ms.reset();
        stop_ms.reset();
    }
};

} // namespace esphome::ratgdo
