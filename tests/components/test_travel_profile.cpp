#include "components/ratgdo/travel_profile.h"
#include <cassert>
#include <cmath>

using namespace esphome::ratgdo;

static void check_round_trips(const TravelProfile& curve, float duration_ms, bool opening)
{
    for (int i = 0; i < 100; i++) {
        for (int j = i + 1; j <= 100; j++) {
            float start = (opening ? i : 100 - i) / 100.f;
            float target = (opening ? j : 100 - j) / 100.f;
            float elapsed = curve.stop_after_ms(start, target, duration_ms) + curve.stop_lead_ms;
            assert(elapsed > 0 && elapsed <= duration_ms);
            assert(std::abs(curve.position_after(start, elapsed, duration_ms) - target) < 1e-5f);
        }
    }
}

int main()
{
    // Synthetic soft start and soft close with different breakpoints.
    const TravelPoint up[] = { { 0, 0 }, { .25f, .10f }, { .50f, .40f }, { 1, 1 } };
    const TravelPoint down[] = { { 0, 1 }, { .60f, .20f }, { 1, 0 } };
    const TravelProfile opening { up, 4, 0 };
    const TravelProfile closing { down, 3, 120 };
    assert(std::abs(opening.position_after(0, 5000, 20000) - .10f) < 1e-6f);
    assert(std::abs(opening.stop_after_ms(0, .25f, 20000) - 7500) < .01f);
    assert(std::abs(opening.stop_after_ms(.1f, .25f, 20000) - 2500) < .01f);
    assert(std::abs(closing.stop_after_ms(1, .20f, 15000) - 8880) < .01f);
    assert(std::abs(closing.position_after(.2f, 3000, 15000) - .1f) < 1e-6f);
    assert(closing.stop_after_ms(.201f, .2f, 15000) < 0);
    assert(opening.position_after(.25f, 30000, 20000) == 1);
    assert(closing.position_after(.75f, 30000, 15000) == 0);
    check_round_trips(opening, 20000, true);
    check_round_trips(closing, 15000, false);
}
