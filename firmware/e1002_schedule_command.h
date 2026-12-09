#pragma once

#include "e1002_schedule_store.h"

void officeScheduleChanged();
bool officeScheduleOverride(uint8_t operation, uint16_t minutes, uint32_t& until);
void officeScheduleDiagnostics(uint8_t* response);

namespace {
constexpr uint8_t OFFICE_SCHEDULE_OPCODE = 0x61;
constexpr uint8_t OFFICE_SCHEDULE_VERSION = 1;
constexpr size_t OFFICE_SCHEDULE_CHUNK = 64;

struct OfficeScheduleTransfer {
    uint32_t tag;
    size_t length;
    uint8_t bytes[office_schedule::MAX_RECORD_BYTES];
};

OfficeScheduleTransfer officeTransfer{};
}

extern "C" od_cmd_result_t od_cmd_app_office_schedule(const od_cmd_ctx_t* ctx, od_span_t body)
{
    if (!officeBoardSupported()) return OD_CMD_UNKNOWN;
    if (ctx->rp.origin != OD_ORIGIN_BLE || !ctx->was_protected) {
        const uint8_t failure[] = {0xFF, OFFICE_SCHEDULE_OPCODE, 0xFE};
        od_reply_refusal(ctx->r, &ctx->rp, failure, sizeof(failure));
        return OD_CMD_AUTH_REJECTED;
    }

    uint8_t error = 0;
    uint32_t value = 0;
    if (body.n < 2 || body.p[0] != OFFICE_SCHEDULE_VERSION) {
        error = 1;
    } else if (body.p[1] == 0 && body.n == 2) {
        // Read back the committed revision (0 if no valid record is present).
        office_schedule::Schedule current{};
        if (office_plan::load(current)) value = current.revision;
    } else if (body.p[1] == 1 && body.n >= 5 && body.n <= 4 + OFFICE_SCHEDULE_CHUNK) {
        const size_t offset = size_t(body.p[2]) | (size_t(body.p[3]) << 8);
        const size_t chunk = body.n - 4;
        if (offset == 0) {
            officeTransfer.tag = ctx->rp.tag;
            officeTransfer.length = 0;
        }
        if (officeTransfer.tag != ctx->rp.tag || offset != officeTransfer.length ||
            offset + chunk > sizeof(officeTransfer.bytes)) {
            error = 1;
        } else {
            memcpy(officeTransfer.bytes + offset, body.p + 4, chunk);
            officeTransfer.length += chunk;
            value = officeTransfer.length;
        }
    } else if (body.p[1] == 2 && body.n == 4 && officeTransfer.tag == ctx->rp.tag) {
        const size_t expected = size_t(body.p[2]) | (size_t(body.p[3]) << 8);
        if (expected != officeTransfer.length ||
            !office_plan::save(officeTransfer.bytes, officeTransfer.length, value)) {
            error = 2;
        }
        officeTransfer.length = 0;
        if (!error) officeScheduleChanged();
    } else if (body.p[1] == 3 && body.n == 5) {
        const uint16_t minutes = uint16_t(body.p[3]) | (uint16_t(body.p[4]) << 8);
        if (!officeScheduleOverride(body.p[2], minutes, value)) error = 3;
    } else if (body.p[1] == 4 && body.n == 2) {
        uint8_t status[43] = {0, OFFICE_SCHEDULE_OPCODE, OFFICE_SCHEDULE_VERSION, 4};
        officeScheduleDiagnostics(status + 4);
        od_reply(ctx->r, &ctx->rp, status, sizeof(status));
        return OD_CMD_OK;
    } else {
        error = 1;
    }

    if (error) {
        const uint8_t failure[] = {0xFF, OFFICE_SCHEDULE_OPCODE, error};
        od_reply(ctx->r, &ctx->rp, failure, sizeof(failure));
        return OD_CMD_NACK;
    }
    uint8_t response[] = {0, OFFICE_SCHEDULE_OPCODE, OFFICE_SCHEDULE_VERSION, body.p[1], 0, 0, 0, 0};
    for (unsigned i = 0; i < 4; ++i) response[i + 4] = uint8_t(value >> (8 * i));
    od_reply(ctx->r, &ctx->rp, response, sizeof(response));
    return OD_CMD_OK;
}
