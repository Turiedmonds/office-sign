"""Apply the E1002 power changes and instrument the pinned ESP-IDF PM profiler."""
from pathlib import Path
import os
from shutil import copyfile

sources = Path(__file__).resolve().parent
target = Path("targets/esp32-idf/src")


def edit(path, before, after):
    content = path.read_text()
    if content.count(before) != 1:
        raise RuntimeError(f"Unexpected source layout in {path}: {before}")
    path.write_text(content.replace(before, after))


board = Path("targets/esp32-idf/boards/s3-n16r8.sdkconfig")
with board.open("a") as config:
    config.write("\nCONFIG_PM_PROFILING=y\n")

# Keep ESP-IDF's accounted residency separate from elapsed time in successful
# light-sleep calls. A LIGHT_SLEEP mode can be selected without entering sleep.
pm = Path(os.environ["IDF_PATH"]) / "components/esp_pm/pm_impl.c"
edit(pm, "static uint32_t s_light_sleep_counts, s_light_sleep_reject_counts;",
     "static uint32_t s_light_sleep_counts, s_light_sleep_reject_counts;\n"
     "static uint64_t s_office_light_sleep_us;")
edit(pm, """            if (esp_light_sleep_start() != ESP_OK){
#ifdef WITH_PROFILING
                s_light_sleep_reject_counts++;
            } else {
                s_light_sleep_counts++;
#endif
            }
            slept_us = esp_timer_get_time() - sleep_start;""", """            const esp_err_t result = esp_light_sleep_start();
            slept_us = esp_timer_get_time() - sleep_start;
#ifdef WITH_PROFILING
            if (result == ESP_OK) {
                s_light_sleep_counts++;
                s_office_light_sleep_us += (uint64_t)slept_us;
            } else {
                s_light_sleep_reject_counts++;
            }
#endif""")
edit(pm, "    uint32_t light_sleep_counts = s_light_sleep_counts;",
     "    uint64_t office_light_sleep_us = s_office_light_sleep_us;\n"
     "    uint32_t light_sleep_counts = s_light_sleep_counts;")
edit(pm, '        fprintf(out, "\\nSleep stats:\\n");',
     '        fprintf(out, "\\nSleep stats:\\n");\n'
     '        fprintf(out, "Successful light-sleep calls elapsed: %" PRIu64 " us\\n", office_light_sleep_us);')

for name in ("e1002_power_report.h", "e1002_power_command.h"):
    copyfile(sources / name, target / name)

main = target / "main.cpp"
edit(main, '#include "e1002_scheduler.h"', '#include "e1002_scheduler.h"\n#include "e1002_power_report.h"')
edit(main, "    const esp_err_t office_pm_result = esp_pm_configure(&office_pm);",
     "    const esp_err_t office_pm_result = esp_pm_configure(&office_pm);\n"
     "    officeRecordPmApply(office_pm_result);")
edit(main, """    if (s_officeBoard) {
        idleDelay(5);
        return;
    }""", """    if (s_officeBoard) {
        idleDelay(officeQuietWaitMs());
        return;
    }""")
edit(main, """    if (workInFlight) {
        od_hal_delay_ms(1);
    } else""", """    if (workInFlight) {
        const bool servicingWire = od_rxq_pending() || od_txq_depth() || od_config_read_active() ||
            od_sec2_tx_active() || ble.eventPending() || s_advertisingRestartPending ||
            epdRefreshInProgress || transferActive() || wifiLanSession || od_smp_upload_held();
        od_hal_delay_ms(s_officeBoard && !servicingWire ? officeQuietWaitMs() : 1);
    } else""")

ble = Path("targets/esp32-idf/ble/od_ble_nimble.cpp")
edit(ble, "static int od_ble_start_now(void)", "bool officeBoardSupported();\n\nstatic int od_ble_start_now(void)")
edit(ble, "    adv.itvl_max = fast ? OD_ADV_BOOST_ITVL_MAX : OD_ADV_IDLE_ITVL_MAX;",
     """    adv.itvl_max = fast ? OD_ADV_BOOST_ITVL_MAX : OD_ADV_IDLE_ITVL_MAX;
    if (!fast && officeBoardSupported()) {
        adv.itvl_min = 800;  // 500 ms
        adv.itvl_max = 1000; // 625 ms
    }""")
edit(ble, """    request_fast_interval(conn_handle);
    ESP_LOGD(TAG, "Requested fast link: 2M PHY + 251-octet DLE + 7.5-15 ms interval");""",
     """    if (officeBoardSupported()) {
        // Advisory. Bluefy's central chooses the actual interval.
        const struct ble_gap_upd_params everyday = {
            .itvl_min = 24, .itvl_max = 36, .latency = 0,
            .supervision_timeout = 400, .min_ce_len = 0, .max_ce_len = 0,
        };
        const int update = ble_gap_update_params(conn_handle, &everyday);
        if (update != 0) ESP_LOGW(TAG, "30-45 ms interval request rejected (rc=%d)", update);
    } else {
        request_fast_interval(conn_handle);
    }""")

app = target / "od_cmd_app.cpp"
edit(app, '#include "e1002_schedule_command.h"', '#include "e1002_schedule_command.h"\n#include "e1002_power_command.h"')
commands = Path("shared/core/od_cmd_app.h")
edit(commands, "od_cmd_result_t od_cmd_app_office_schedule",
     "od_cmd_result_t od_cmd_app_office_power(const od_cmd_ctx_t *ctx, od_span_t body);\n"
     "od_cmd_result_t od_cmd_app_office_schedule")
dispatch = Path("shared/core/od_dispatch.c")
edit(dispatch, "    case 0x0061u: return od_cmd_app_office_schedule(ctx, body);",
     "    case 0x0061u: return od_cmd_app_office_schedule(ctx, body);\n"
     "    case 0x0062u: return od_cmd_app_office_power(ctx, body);")

# Keep the complete powered panel session outside automatic light sleep.
# Covers boot, manual and autonomous updates, transfer abort and warm timeout.
# DFS remains enabled; the DFS-only hardware test passed.
if os.environ.get("GITHUB_REF_NAME") == "e1002-display-trace":
    panel = target / "od_display_esp.cpp"
    edit(panel, '#include "od_display_esp.h"', '#include "od_display_esp.h"\n#include "esp_pm.h"\n#include "esp_check.h"')
    edit(panel, "static bool s_spi_raw_open;", """static esp_pm_lock_handle_t s_officePanelLock = nullptr;
static bool s_officePanelHeld = false;
static bool officeBoardSupported();

static void officePanelPmAcquire()
{
    // The lock must exist before panel power/reset/SPI operations begin.
    if (s_officePanelHeld) return;
    if (!s_officePanelLock) {
        ESP_ERROR_CHECK(esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "office_epd", &s_officePanelLock));
    }
    ESP_ERROR_CHECK(esp_pm_lock_acquire(s_officePanelLock));
    s_officePanelHeld = true;
}
static void officePanelPmRelease()
{
    if (!s_officePanelHeld) return;
    ESP_ERROR_CHECK(esp_pm_lock_release(s_officePanelLock));
    s_officePanelHeld = false;
}

static bool s_spi_raw_open;""".replace("static bool officeBoardSupported();\n", ""))
    edit(panel, "static void rail_on(void)\n{", "static void rail_on(void)\n{\n    officePanelPmAcquire();")
    edit(panel, """    if (pwrmgmState == PWR_OFF) {
        return;
    }
    od_watchdog_app_phase(OD_WDT_PHASE_FORCE_OFF);
    pwrmgm(false);
    od_watchdog_app_phase(OD_WDT_PHASE_IDLE_OFF);""", """    if (pwrmgmState != PWR_OFF) {
        od_watchdog_app_phase(OD_WDT_PHASE_FORCE_OFF);
        pwrmgm(false);
        od_watchdog_app_phase(OD_WDT_PHASE_IDLE_OFF);
    }
    officePanelPmRelease();""")

# Manual-only E1002 candidate. Preserve the hardware-tested panel guard and
# power reporting. Do not load/evaluate saved device calendars or access RTC.
# Keep original OpenDisplay security and ordinary manual display commands.
if os.environ.get("GITHUB_REF_NAME") == "e1002-display-trace":
    edit(main, "    officeSchedulerBoot(is_deep_sleep_wake, woke_by_button);",
         "    s_officeBoard = officeBoardSupported(); // manual-only; no RTC or calendar")
    edit(main, "    officeSchedulerTick();\n", "")
    edit(target / "display_service.cpp", "    if (ok) officeManualRefresh();\n", "")
    edit(dispatch, "    case 0x0060u: return od_cmd_app_office_clock(ctx, body);\n", "")
    edit(dispatch, "    case 0x0061u: return od_cmd_app_office_schedule(ctx, body);\n", "")
