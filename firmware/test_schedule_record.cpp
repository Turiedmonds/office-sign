#include "schedule_record.h"
#include <cassert>

int main() {
    using namespace office_schedule;
    // One event, 60 seconds into a 120-second window.
    uint8_t bytes[] = {
        1, 1, Sleep, 1, 1, 0, 0, 0,
        0x00, 0xb9, 0x55, 0x6a, 0x78, 0xb9, 0x55, 0x6a,
        0x3c, 0xb9, 0x55, 0x6a, Awake, 0,
    };
    Schedule schedule{};
    assert(decode_record(bytes, sizeof(bytes), schedule));
    assert(schedule.count == 1);
    assert(schedule.revision == 1);
    assert(decide(schedule, schedule.valid_from, true).mode == Sleep);
    assert(decide(schedule, schedule.valid_from + 60, true).mode == Awake);
    assert(!decode_record(bytes, sizeof(bytes) - 1, schedule));
    bytes[20] = 2;
    assert(!decode_record(bytes, sizeof(bytes), schedule));
    bytes[20] = Awake;
    bytes[21] = 100;
    assert(!decode_record(bytes, sizeof(bytes), schedule));
    bytes[21] = 0;
    bytes[16] = 0;
    assert(!decode_record(bytes, sizeof(bytes), schedule));
    assert(schedule.count == 1 && schedule.events[0].at == schedule.valid_from + 60);
}
