#pragma once

#include "esp_timer.h"
#include "od_smp.h"
#include "e1002_schedule_store.h"
#include "od_display.h"
#include "od_drive_app.h"
#include "od_zlib_pump.h"

#include "office_image_in.h"
#include "office_image_closed.h"
#include "office_image_leave.h"
#include "office_image_wfh.h"
#include "office_image_away.h"

enum class OfficeClockState : uint8_t { Invalid, Valid, IoError };
bool officeBoardSupported();
OfficeClockState officeReadClock(uint32_t& utc);
uint32_t officeLastClockSync();

static bool s_officeBoard;
static bool s_officeButtonWake;
static bool s_officeNeedLoad = true;
static office_schedule::Schedule s_officeSchedule{};
static uint64_t s_officeEvaluateAt;
static uint32_t s_officeOverrideUntil;
static uint32_t s_officeSleepUntil;
static uint64_t s_officeSleepAfter;
static uint8_t s_officeShown = 255;
static uint32_t s_officeShownRevision;
static bool s_officeRenderFailed;
static uint8_t s_officeWakeReason;
static uint32_t s_officeLastSleepSeconds;
RTC_DATA_ATTR static uint8_t s_officeBeforeSleepImage = 255;
RTC_DATA_ATTR static uint32_t s_officeBeforeSleepRevision;
RTC_DATA_ATTR static uint32_t s_officeSleptAt;

static uint64_t officeMicros() { return static_cast<uint64_t>(esp_timer_get_time()); }

void officeScheduleChanged()
{
    s_officeNeedLoad = true;
    // Leave time for the app to read back the committed revision before applying it.
    s_officeEvaluateAt = officeMicros() + 5000000;
    s_officeRenderFailed = false;
    s_officeSleepUntil = 0;
}

void officeManualRefresh()
{
    s_officeShown = 255;
}

void officeClockChanged()
{
    s_officeEvaluateAt = 0;
}

static bool officeWriteFrame(void* context, od_mut_span_t bytes)
{
    auto& offset = *static_cast<uint32_t*>(context);
    if (!od_display_write(offset, bytes.p, bytes.n)) return false;
    offset += bytes.n;
    return true;
}

static bool officeShow(uint8_t id)
{
    const od_span_t frames[] = {
        od_span_make(office_image_in, sizeof(office_image_in)),
        od_span_make(office_image_closed, sizeof(office_image_closed)),
        od_span_make(office_image_leave, sizeof(office_image_leave)),
        od_span_make(office_image_wfh, sizeof(office_image_wfh)),
        od_span_make(office_image_away, sizeof(office_image_away)),
    };
    const auto* display = od_drive_app_display();
    if (id >= sizeof(frames) / sizeof(frames[0]) ||
        !display || display->panel_ic_type != 0x23 || display->color_scheme != 4 ||
        display->pixel_width != 800 || display->pixel_height != 480 ||
        !od_color_layout_is_linear(display)) return false;

    od_color_geometry_t geometry{};
    if (od_color_direct_geometry(4, 800, 480, &geometry) != OD_COLOR_OK ||
        od_display_begin_full(&geometry) != OD_DISPLAY_OK) return false;

    uint8_t scratch[1024];
    uint32_t offset = 0;
    od_zlib_pump_reset(geometry.total_bytes);
    const auto result = od_zlib_pump_push(frames[id], true, {scratch, sizeof(scratch)},
                                         officeWriteFrame, &offset);
    if (result != OD_ZLIB_PUMP_DONE || offset != geometry.total_bytes) {
        od_display_abort();
        return false;
    }
    return od_display_refresh(0);
}

static void officeSchedulerBoot(bool slept, bool button)
{
    s_officeBoard = officeBoardSupported();
    if (!s_officeBoard) return;
    s_officeButtonWake = button;
    s_officeWakeReason = button ? 2 : slept ? 1 : 0;
    uint32_t now = 0;
    if (slept && s_officeSleptAt &&
        officeReadClock(now) == OfficeClockState::Valid && now >= s_officeSleptAt) {
        s_officeLastSleepSeconds = now - s_officeSleptAt;
    }
    if (slept) {
        s_officeShown = s_officeBeforeSleepImage;
        s_officeShownRevision = s_officeBeforeSleepRevision;
    }
}

// 1 = wake override in minutes, 2 = sleep until next awake event, 3 = resume.
bool officeScheduleOverride(uint8_t operation, uint16_t minutes, uint32_t& until)
{
    uint32_t now = 0;
    if (officeReadClock(now) != OfficeClockState::Valid) return false;
    if (operation == 1 && minutes >= 5 && minutes <= 720) {
        const auto current = office_schedule::decide(s_officeSchedule, now, true);
        uint32_t base = now;
        if (current.valid && current.mode == office_schedule::Awake) {
            for (size_t i = 0; i < s_officeSchedule.count; ++i) {
                const auto& event = s_officeSchedule.events[i];
                if (event.at > now && event.mode != office_schedule::Awake) {
                    base = uint32_t(event.at);
                    break;
                }
            }
        }
        if (s_officeOverrideUntil > base) base = s_officeOverrideUntil;
        s_officeOverrideUntil = base + uint32_t(minutes) * 60;
        s_officeSleepUntil = 0;
        until = s_officeOverrideUntil;
    } else if (operation == 2 && !minutes && !s_officeNeedLoad) {
        if (!office_schedule::valid(s_officeSchedule) || now < s_officeSchedule.valid_from ||
            now >= s_officeSchedule.valid_until) return false;
        int64_t wake = s_officeSchedule.valid_until;
        for (size_t i = 0; i < s_officeSchedule.count; ++i) {
            const auto& event = s_officeSchedule.events[i];
            if (event.at > now && event.mode == office_schedule::Awake) {
                wake = event.at;
                break;
            }
        }
        s_officeOverrideUntil = 0;
        s_officeSleepUntil = uint32_t(wake);
        s_officeSleepAfter = officeMicros() + 1000000;
        until = s_officeSleepUntil;
    } else if (operation == 3 && !minutes) {
        s_officeOverrideUntil = 0;
        s_officeSleepUntil = 0;
        s_officeShown = 255;
        s_officeRenderFailed = false;
        until = 0;
    } else {
        return false;
    }
    s_officeEvaluateAt = 0;
    return true;
}

static void officeSchedulerTick()
{
    if (!s_officeBoard || officeMicros() < s_officeEvaluateAt ||
        s_officeRenderFailed || transferActive() || od_display_active() ||
        od_txq_depth() || od_rxq_pending() || od_config_read_active() ||
        od_claim_mode_active() || od_smp_upload_held()) return;

    if (s_officeNeedLoad) {
        s_officeNeedLoad = false;
        s_officeSchedule = {};
        (void)office_plan::load(s_officeSchedule);
    }
    uint32_t now = 0;
    if ((!s_officeSchedule.enabled && !s_officeSleepUntil) ||
        officeReadClock(now) != OfficeClockState::Valid) {
        s_officeEvaluateAt = UINT64_MAX;
        return;
    }
    if (s_officeButtonWake) {
        s_officeButtonWake = false;
        s_officeOverrideUntil = now + 90 * 60;
    }
    auto decision = office_schedule::decide(s_officeSchedule, now, true, s_officeOverrideUntil);
    if (s_officeSleepUntil > now) {
        if (officeMicros() < s_officeSleepAfter) {
            s_officeEvaluateAt = s_officeSleepAfter;
            return;
        }
        decision = {office_schedule::Sleep, 1, s_officeSleepUntil, true, false};
    }
    if (!decision.valid) {
        s_officeEvaluateAt = UINT64_MAX;
        return;
    }
    if (decision.image != 255 &&
        (decision.image != s_officeShown || s_officeShownRevision != s_officeSchedule.revision)) {
        if (!officeShow(decision.image)) {
            s_officeRenderFailed = true;
            return;
        }
        s_officeShown = decision.image;
        s_officeShownRevision = s_officeSchedule.revision;
    }

    // Re-read after a full colour refresh, which can take tens of seconds.
    if (officeReadClock(now) != OfficeClockState::Valid) {
        s_officeEvaluateAt = UINT64_MAX;
        return;
    }
    if (decision.next_at <= now) {
        s_officeEvaluateAt = 0;
        return;
    }
    const uint32_t remaining = uint32_t(decision.next_at - now);
    if (remaining > 2 && decision.mode == office_schedule::Sleep &&
        !od_rxq_pending() && !od_txq_depth() && !transferActive()) {
        // Reuse OpenDisplay's panel, secure-link and wake-button teardown.
        s_officeBeforeSleepImage = s_officeShown;
        s_officeBeforeSleepRevision = s_officeShownRevision;
        s_officeSleptAt = now;
        enterDeepSleep(true, remaining);
        // A health/claim/power gate can decline the request.
        s_officeSleptAt = 0;
        s_officeEvaluateAt = officeMicros() + 5000000;
        return;
    }
    s_officeEvaluateAt = officeMicros() +
        uint64_t(decision.mode == office_schedule::Sleep ? 1 : remaining) * 1000000;
}

void officeScheduleDiagnostics(uint8_t* response)
{
    uint32_t now = 0;
    const bool clockValid = officeReadClock(now) == OfficeClockState::Valid;
    const auto decision = office_schedule::decide(s_officeSchedule, now, clockValid,
                                                    s_officeOverrideUntil);
    uint32_t nextSleep = 0;
    uint32_t nextWorkingWake = 0;
    if (decision.valid) {
        for (size_t i = 0; i < s_officeSchedule.count; ++i) {
            const auto& event = s_officeSchedule.events[i];
            if (event.at <= now) continue;
            if (event.mode == office_schedule::Sleep && !nextSleep &&
                (!decision.overridden || event.at >= s_officeOverrideUntil)) {
                nextSleep = uint32_t(event.at);
            }
            if (event.mode == office_schedule::Awake && !nextWorkingWake) {
                nextWorkingWake = uint32_t(event.at);
            }
        }
    }
    if (decision.overridden &&
        office_schedule::decide(s_officeSchedule, s_officeOverrideUntil, true).mode ==
            office_schedule::Sleep &&
        (!nextSleep || s_officeOverrideUntil < nextSleep)) {
        nextSleep = s_officeOverrideUntil;
    }
    response[0] = (s_officeSchedule.enabled ? 1 : 0) | (decision.valid ? 2 : 0) |
                  (decision.overridden ? 4 : 0) | (s_officeRenderFailed ? 8 : 0);
    response[1] = s_officeWakeReason;
    response[2] = s_officeShown;
    const uint32_t values[] = {s_officeSchedule.revision,
                               uint32_t(decision.next_at), uint32_t(s_officeSchedule.valid_until),
                               s_officeLastSleepSeconds, s_officeOverrideUntil,
                               nextSleep, nextWorkingWake, s_officeSleepUntil,
                               officeLastClockSync()};
    for (unsigned word = 0; word < sizeof(values) / sizeof(values[0]); ++word) {
        for (unsigned byte = 0; byte < 4; ++byte) {
            response[3 + word * 4 + byte] = uint8_t(values[word] >> (8 * byte));
        }
    }
}
