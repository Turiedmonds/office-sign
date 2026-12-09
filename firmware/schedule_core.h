#pragma once
#include <stdint.h>
#include <stddef.h>

namespace office_schedule {
constexpr size_t MAX_EVENTS = 128;
constexpr int64_t MIN_TIME = 1767225600; // 2026-01-01 UTC
constexpr int64_t MAX_TIME = 4102444800LL; // 2100-01-01 UTC
enum Mode : uint8_t { Awake = 0, Sleep = 1, OffAwake = 2 };
struct Event { int64_t at; Mode mode; uint8_t image; };
struct Schedule {
    bool enabled;
    uint32_t revision;
    int64_t valid_from, valid_until;
    Mode initial_mode;
    uint8_t initial_image;
    size_t count;
    Event events[MAX_EVENTS];
};
struct Decision { Mode mode; uint8_t image; int64_t next_at; bool valid; bool overridden; };
inline bool valid(const Schedule& s) {
    if (s.count > MAX_EVENTS || s.valid_from < MIN_TIME ||
        s.valid_until > MAX_TIME || s.valid_from >= s.valid_until ||
        s.initial_mode > OffAwake) return false;
    int64_t previous = s.valid_from;
    for (size_t i = 0; i < s.count; ++i) {
        const Event& e = s.events[i];
        if (e.at <= previous || e.at >= s.valid_until || e.mode > OffAwake) return false;
        previous = e.at;
    }
    return true;
}
// override_until is an absolute UTC deadline; 0 means no override.
// Invalid time, expired schedule, or disabled schedule always fails awake.
// Image 255 means retain current image on a fail-awake or override.
inline Decision decide(const Schedule& s, int64_t now, bool clock_valid,
                       int64_t override_until = 0) {
    Decision d{Awake, 255, 0, false, false};
    if (!clock_valid || !s.enabled || !valid(s) ||
        now < s.valid_from || now >= s.valid_until) return d;
    d = {s.initial_mode, s.initial_image, s.valid_until, true, false};
    for (size_t i = 0; i < s.count; ++i) {
        const Event& e = s.events[i];
        if (e.at > now) { d.next_at = e.at; break; }
        d.mode = e.mode; d.image = e.image;
    }
    if (override_until > now) {
        d.mode = Awake; d.image = 255; d.overridden = true;
        if (override_until < d.next_at) d.next_at = override_until;
    }
    return d;
}
}
