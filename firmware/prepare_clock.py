"""Wire the Office Sign clock command into a checkout of OpenDisplay 3.3.2."""
from pathlib import Path
from shutil import copyfile

sources = Path(__file__).resolve().parent
target = Path("targets/esp32-idf/src")


def insert(path, marker, addition):
    original = path.read_text()
    if original.count(marker) != 1:
        raise RuntimeError(f"Unexpected source layout in {path}")
    path.write_text(original.replace(marker, addition + marker))


for name in ("e1002_clock_command.h", "office_clock.h", "schedule_core.h",
             "schedule_record.h", "e1002_schedule_store.h", "e1002_schedule_command.h",
             "e1002_scheduler.h", *(item.name for item in sources.glob("office_image_*.h"))):
    copyfile(sources / name, target / name)

insert(target / "od_cmd_app.cpp", '#include "buzzer_control.h"',
       '#include "e1002_clock_command.h"\n#include "e1002_schedule_command.h"\n')
insert(Path("shared/core/od_cmd_app.h"), "od_cmd_result_t od_cmd_app_deep_sleep",
       "od_cmd_result_t od_cmd_app_office_clock(const od_cmd_ctx_t *ctx, od_span_t body);\n"
       "od_cmd_result_t od_cmd_app_office_schedule(const od_cmd_ctx_t *ctx, od_span_t body);\n")
insert(Path("shared/core/od_dispatch.c"), "#define OD_ROUTE_CASE",
       "#ifdef ESP_PLATFORM\n    case 0x0060u: return od_cmd_app_office_clock(ctx, body);\n"
       "    case 0x0061u: return od_cmd_app_office_schedule(ctx, body);\n#endif\n")

main = target / "main.cpp"
insert(main, "void setup() {", '#include "e1002_scheduler.h"\n\n')
insert(main, "    if (is_deep_sleep_wake) {\n        // Arm the awake window",
       "    officeSchedulerBoot(is_deep_sleep_wake, woke_by_button);\n")
insert(main, "    if (platformLoopPrologue()) return;",
       "    if (s_officeBoard) advertising_timeout_active = false;\n")
insert(main, "    const bool workInFlight =",
       "    officeSchedulerTick();\n")
insert(main, "    if (globalConfig.power_option.deep_sleep_time_seconds > 0",
       "    if (s_officeBoard) {\n        idleDelay(5);\n        return;\n    }\n")
body = main.read_text()
old = "globalConfig.power_option.deep_sleep_time_seconds == 0 && !lowBatterySleepPending()"
if body.count(old) != 1:
    raise RuntimeError("Unexpected deep-sleep guard")
main.write_text(body.replace(old, old + " &&\n        !(s_officeBoard && force && overrideSleepSeconds)"))

insert(main, "    const LinkId displaced = linkMarkTerminal();\n    abortToKnownState(\"deep sleep\"",
       """    if (s_officeBoard && force && overrideSleepSeconds &&
        esp_sleep_enable_timer_wakeup(uint64_t(overrideSleepSeconds) * 1000000) != ESP_OK) {
        od_log_warn("Office Sign could not arm the sleep timer; keeping Bluetooth available");
        return;
    }
""")

display = target / "display_service.cpp"
insert(display, 'extern "C" bool od_xfer_app_refresh(',
       "void officeManualRefresh();\n\n")
insert(display, "    *completed = ok;",
       "    if (ok) officeManualRefresh();\n")
