#pragma once

#include "office_clock.h"
#include "nvs.h"
#include "od_cmd_app.h"
#include "od_hal_i2c.h"
#include "od_reply.h"
#include "structs.h"

extern struct od_config globalConfig;

constexpr uint8_t OFFICE_CLOCK_OPCODE = 0x60;
constexpr uint8_t OFFICE_CLOCK_VERSION = 1;
constexpr uint8_t OFFICE_RTC_BUS = 0;
constexpr uint8_t OFFICE_RTC_ADDRESS = 0x51;

// Reply: status, opcode, version, RTC state, UTC seconds (uint32 little-endian).
bool officeBoardSupported()
{
    const auto* bus = od_config_data_bus(&globalConfig, OFFICE_RTC_BUS);
    return globalConfig.manufacturer_data.manufacturer_id == 1 &&
           globalConfig.manufacturer_data.board_type == 13 &&
           bus && bus->bus_type == OD_BUS_TYPE_I2C && bus->pin_1 == 20 && bus->pin_2 == 19;
}

enum class OfficeClockState : uint8_t { Invalid, Valid, IoError };
OfficeClockState officeReadClock(uint32_t& utc)
{
    // One burst includes the oscillator stop bit and all seven calendar registers.
    const uint8_t first = 0;
    uint8_t registers[9]{};
    if (od_hal_i2c_write_read(OFFICE_RTC_BUS, OFFICE_RTC_ADDRESS,
                              &first, 1, registers, sizeof(registers)) != OD_HAL_I2C_OK) {
        return OfficeClockState::IoError;
    }
    int64_t decoded;
    if ((registers[0] & 0x20) || !office_clock::decode(registers + 2, decoded)) {
        return OfficeClockState::Invalid;
    }
    utc = static_cast<uint32_t>(decoded);
    return OfficeClockState::Valid;
}

uint32_t officeLastClockSync()
{
    uint32_t lastSync = 0;
    nvs_handle_t nvs;
    if (nvs_open("office_sign", NVS_READONLY, &nvs) == ESP_OK) {
        (void)nvs_get_u32(nvs, "clock_sync", &lastSync);
        nvs_close(nvs);
    }
    return lastSync;
}

void officeClockChanged();

static void rememberClockSync(uint32_t utc)
{
    nvs_handle_t nvs;
    if (nvs_open("office_sign", NVS_READWRITE, &nvs) == ESP_OK) {
        if (nvs_set_u32(nvs, "clock_sync", utc) == ESP_OK) (void)nvs_commit(nvs);
        nvs_close(nvs);
    }
}

extern "C" od_cmd_result_t od_cmd_app_office_clock(const od_cmd_ctx_t* ctx, od_span_t body)
{
    if (!officeBoardSupported()) return OD_CMD_UNKNOWN;
    if (ctx->rp.origin != OD_ORIGIN_BLE || !ctx->was_protected) {
        const uint8_t failure[] = {0xFF, OFFICE_CLOCK_OPCODE, 0xFE};
        od_reply_refusal(ctx->r, &ctx->rp, failure, sizeof(failure));
        return OD_CMD_AUTH_REJECTED;
    }

    // Version alone reads the clock. Version followed by four bytes synchronises it.
    uint32_t requested = 0;
    uint8_t error = 0;
    if ((body.n != 1 && body.n != 5) || body.p[0] != OFFICE_CLOCK_VERSION) {
        error = 1;
    } else if (body.n == 5) {
        for (unsigned i = 0; i < 4; ++i) requested |= uint32_t(body.p[i + 1]) << (8 * i);
        uint8_t write[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        // Start the oscillator, clear unused interrupt flags and set the calendar in one burst.
        if (!office_clock::encode(requested, write + 3)) {
            error = 1;
        } else if (od_hal_i2c_write(OFFICE_RTC_BUS, OFFICE_RTC_ADDRESS,
                                    write, sizeof(write)) != OD_HAL_I2C_OK) {
            error = 2;
        }
    }

    uint32_t actual = 0;
    const auto state = error ? OfficeClockState::Invalid : officeReadClock(actual);
    if (!error && body.n == 5 &&
        (state != OfficeClockState::Valid || actual < requested || actual - requested > 2)) {
        error = 2;
    }
    if (error) {
        const uint8_t failure[] = {0xFF, OFFICE_CLOCK_OPCODE, error};
        od_reply(ctx->r, &ctx->rp, failure, sizeof(failure));
        return OD_CMD_NACK;
    }

    if (body.n == 5) {
        rememberClockSync(actual);
        officeClockChanged();
    }
    uint8_t response[] = {0, OFFICE_CLOCK_OPCODE, OFFICE_CLOCK_VERSION, uint8_t(state), 0, 0, 0, 0};
    for (unsigned i = 0; i < 4; ++i) response[i + 4] = uint8_t(actual >> (8 * i));
    od_reply(ctx->r, &ctx->rp, response, sizeof(response));
    return OD_CMD_OK;
}
