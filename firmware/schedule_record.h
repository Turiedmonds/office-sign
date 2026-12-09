#pragma once

#include "schedule_core.h"

namespace office_schedule {
// Version 1: version, enabled, initial mode and image, revision, window
// start and end, followed by zero or more (UTC, mode, image) events.
// Persist the validated wire representation, independent of C++ padding.
constexpr size_t RECORD_HEADER = 16;
constexpr size_t EVENT_BYTES = 6;
constexpr size_t MAX_RECORD_BYTES = RECORD_HEADER + MAX_EVENTS * EVENT_BYTES;

inline uint32_t read_u32(const uint8_t* bytes) {
    return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) |
           (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24);
}

inline bool image_valid(uint8_t image) {
    return image <= 4 || image == 255;
}

inline bool decode_record(const uint8_t* bytes, size_t length, Schedule& output) {
    if (!bytes || length < RECORD_HEADER || length > MAX_RECORD_BYTES ||
        (length - RECORD_HEADER) % EVENT_BYTES != 0 ||
        bytes[0] != 1 || bytes[1] > 1 || bytes[2] > OffAwake || !image_valid(bytes[3])) {
        return false;
    }

    Schedule candidate{};
    candidate.enabled = bytes[1] != 0;
    candidate.initial_mode = static_cast<Mode>(bytes[2]);
    candidate.initial_image = bytes[3];
    candidate.revision = read_u32(bytes + 4);
    candidate.valid_from = read_u32(bytes + 8);
    candidate.valid_until = read_u32(bytes + 12);
    candidate.count = (length - RECORD_HEADER) / EVENT_BYTES;
    if (candidate.revision == 0) return false;
    for (size_t i = 0; i < candidate.count; ++i) {
        const uint8_t* event = bytes + RECORD_HEADER + i * EVENT_BYTES;
        if (event[4] > OffAwake || !image_valid(event[5])) return false;
        candidate.events[i] = {read_u32(event), static_cast<Mode>(event[4]), event[5]};
    }
    if (!valid(candidate)) return false;
    output = candidate;
    return true;
}
}
