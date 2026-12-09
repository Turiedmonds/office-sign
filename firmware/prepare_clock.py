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
             "schedule_record.h", "e1002_schedule_store.h", "e1002_schedule_command.h"):
    copyfile(sources / name, target / name)

insert(target / "od_cmd_app.cpp", '#include "buzzer_control.h"',
       '#include "e1002_clock_command.h"\n#include "e1002_schedule_command.h"\n')
insert(Path("shared/core/od_cmd_app.h"), "od_cmd_result_t od_cmd_app_deep_sleep",
       "od_cmd_result_t od_cmd_app_office_clock(const od_cmd_ctx_t *ctx, od_span_t body);\n"
       "od_cmd_result_t od_cmd_app_office_schedule(const od_cmd_ctx_t *ctx, od_span_t body);\n")
insert(Path("shared/core/od_dispatch.c"), "#define OD_ROUTE_CASE",
       "#ifdef ESP_PLATFORM\n    case 0x0060u: return od_cmd_app_office_clock(ctx, body);\n"
       "    case 0x0061u: return od_cmd_app_office_schedule(ctx, body);\n#endif\n")
