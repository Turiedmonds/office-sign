#pragma once

#include <cstdio>
#include "esp_pm.h"
#include "esp_private/esp_clk.h"

static esp_err_t s_officePmApply = ESP_ERR_INVALID_STATE;

static void officeRecordPmApply(esp_err_t result)
{
    s_officePmApply = result;
}

static uint32_t officeQuietWaitMs()
{
    // Keep quiet waits comfortably above the compiled tickless threshold.
    constexpr uint32_t quietMs = 20;
    static_assert(quietMs * CONFIG_FREERTOS_HZ / 1000 >
                  CONFIG_FREERTOS_IDLE_TIME_BEFORE_SLEEP);
    if (s_officeEvaluateAt == 0 || s_officeEvaluateAt == UINT64_MAX) return quietMs;
    const uint64_t now = officeMicros();
    if (s_officeEvaluateAt <= now) return quietMs;
    const uint64_t remainingMs = (s_officeEvaluateAt - now + 999) / 1000;
    return remainingMs < quietMs ? static_cast<uint32_t>(remainingMs) : quietMs;
}

size_t officePowerReport(char* output, size_t capacity)
{
    // One on-demand snapshot in RAM. No UART output, sampling task or flash writes.
    FILE* stream = fmemopen(output, capacity, "w");
    if (!stream) return 0;
    esp_pm_config_t config{};
    const esp_err_t status = esp_pm_get_configuration(&config);
    const LinkId owner = linkOwnerId();
    const uint16_t conn = owner.who == OWNER_BLE ? od_ble_conn_interval_units(owner.handle) : 0;
    fprintf(stream, "Device report at %.3f s uptime\n", officeMicros() / 1000000.0);
    fprintf(stream, "PM startup: %s | config readback: %s\n",
            esp_err_to_name(s_officePmApply), esp_err_to_name(status));
    if (status == ESP_OK) {
        fprintf(stream, "CPU now %d MHz (report handling); configured %d–%d MHz\n",
                esp_clk_cpu_freq() / 1000000, config.min_freq_mhz, config.max_freq_mhz);
        fprintf(stream, "Automatic light sleep configured: %s\n",
                config.light_sleep_enable ? "yes" : "no");
    }
    fprintf(stream, "Tickless threshold: %d ticks at %d Hz\n",
            CONFIG_FREERTOS_IDLE_TIME_BEFORE_SLEEP, CONFIG_FREERTOS_HZ);
    fprintf(stream, "BLE controller build: modem sleep mode %d, main crystal retained in light sleep\n",
            CONFIG_BT_CTRL_SLEEP_MODE_EFF);
    if (conn) fprintf(stream, "Negotiated BLE interval: %.2f ms\n", conn * 1.25);
    fprintf(stream, "PM mode time includes eligible idle time. Successful sleep call time includes entry/exit.\n");
    const esp_err_t dump = esp_pm_dump_locks(stream);
    if (dump != ESP_OK) fprintf(stream, "PM profiler error: %s\n", esp_err_to_name(dump));
    (void)fflush(stream);
    const long written = ftell(stream);
    (void)fclose(stream);
    if (written < 0 || size_t(written) >= capacity - 1) return 0;
    return size_t(written);
}
