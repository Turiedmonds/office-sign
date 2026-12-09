#pragma once

size_t officePowerReport(char* output, size_t capacity);

extern "C" od_cmd_result_t od_cmd_app_office_power(const od_cmd_ctx_t* ctx, od_span_t body)
{
    if (!officeBoardSupported()) return OD_CMD_UNKNOWN;
    constexpr uint8_t command = 0x62;
    if (ctx->rp.origin != OD_ORIGIN_BLE || !ctx->was_protected) {
        const uint8_t error[] = {0xff, command, 0xfe};
        od_reply_refusal(ctx->r, &ctx->rp, error, sizeof(error));
        return OD_CMD_AUTH_REJECTED;
    }

    constexpr size_t chunk = 96;
    static char report[4096];
    static size_t length = 0;
    static uint32_t tag = 0;
    if (body.n == 2 && body.p[0] == 1) {
        const uint8_t page = body.p[1];
        if (page == 0) {
            length = officePowerReport(report, sizeof(report));
            tag = ctx->rp.tag;
        }
        const size_t offset = size_t(page) * chunk;
        if (length && tag == ctx->rp.tag && offset < length) {
            const size_t size = length - offset < chunk ? length - offset : chunk;
            uint8_t reply[5 + chunk] = {0, command, 1, page, uint8_t(offset + size < length)};
            for (size_t i = 0; i < size; ++i) reply[i + 5] = uint8_t(report[offset + i]);
            od_reply(ctx->r, &ctx->rp, reply, uint16_t(5 + size));
            return OD_CMD_OK;
        }
    }
    const uint8_t error[] = {0xff, command, 1};
    od_reply(ctx->r, &ctx->rp, error, sizeof(error));
    return OD_CMD_NACK;
}
