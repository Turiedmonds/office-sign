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
