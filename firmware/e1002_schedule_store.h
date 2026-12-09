#pragma once

#include <string.h>
#include "nvs.h"
#include "schedule_record.h"

namespace office_plan {
constexpr char STORE[] = "office_sign";
constexpr char KEY[] = "schedule_v1";

inline bool load(office_schedule::Schedule& schedule) {
    nvs_handle_t nvs;
    if (nvs_open(STORE, NVS_READONLY, &nvs) != ESP_OK) return false;
    uint8_t bytes[office_schedule::MAX_RECORD_BYTES];
    size_t length = sizeof(bytes);
    const esp_err_t result = nvs_get_blob(nvs, KEY, bytes, &length);
    nvs_close(nvs);
    return result == ESP_OK && office_schedule::decode_record(bytes, length, schedule);
}

inline bool save(const uint8_t* bytes, size_t length, uint32_t& revision) {
    office_schedule::Schedule candidate{};
    if (!office_schedule::decode_record(bytes, length, candidate)) return false;

    nvs_handle_t nvs;
    if (nvs_open(STORE, NVS_READWRITE, &nvs) != ESP_OK) return false;
    uint8_t previous[office_schedule::MAX_RECORD_BYTES];
    size_t previousLength = sizeof(previous);
    const auto read = nvs_get_blob(nvs, KEY, previous, &previousLength);
    const bool same = read == ESP_OK && previousLength == length &&
                      memcmp(bytes, previous, length) == 0;
    const bool saved = same || (nvs_set_blob(nvs, KEY, bytes, length) == ESP_OK &&
                               nvs_commit(nvs) == ESP_OK);
    nvs_close(nvs);
    if (saved) revision = candidate.revision;
    return saved;
}
}
