# Office Sign — development roadmap

## Current direction (8 December 2026)

Keep the working Bluetooth controller and existing OpenDisplay firmware. Prioritise a clean, practical manual workflow. Do not require additional hardware, a server or Wi-Fi for everyday use.

- Start work: manually select IN.
- Finish Work: immediately send CLOSED or the applicable upcoming planned absence, with the calculated return date and time.
- Retain editable working days/hours, national public holidays and planned leave/WFH date ranges for return calculations. Review calendar accuracy and edge cases before relying on them.
- Review remaining controls individually before a combined UI cleanup. Remove excessive helper text and misleading automatic controls; keep essential connection/error feedback.
- Use 24-hour time, native e-paper colours, static return times, custom messages, and battery readings/history. Do not add a live clock.
- Aim for 7–14 days between charges, subject to actual measurements.

## Current limitation

Phone-based scheduling requires Bluefy to be open, the schedule enabled, and an active Bluetooth connection. It cannot reliably execute when the phone is away or the browser is suspended. The display retains the last image. Settings are currently local to the browser, not an autonomous device calendar.

## Future development: autonomous device scheduling

Investigate extending the existing OpenDisplay firmware rather than replacing the proven workflow without a rollback path.

- Synchronise the device clock with the phone; handle NZ local time and daylight saving.
- Persist working days/hours and date-range exceptions on the device.
- Planned leave takes effect at the end of the previous working day if selected; retain the leave image until the next scheduled working day after the absence.
- Example defaults: weekdays 08:00–17:30, CLOSED after hours, IN at start, weekends and holidays excluded.
- Support manual overrides, explicit resume, leave/WFH/closed exceptions and correct precedence.
- Store or render the required sign images on-device. Avoid needless refreshes.
- Verify timed wake, deep sleep, Bluetooth availability during working hours and safe recovery. Do not enable an unverified sleep mode that strands the device.
- Preserve secure Bluetooth authentication, battery reporting and original firmware recovery path. Test clock drift, power cycles, missed events, overlapping absences, weekends and holidays.

## Alternative future development: internet remote control

Investigate cloud-connected firmware (e.g. authenticated outbound connection to a managed service such as Firebase) or a local gateway/scheduling server using OpenDisplay TCP. Desired behaviour resembles a smart switch: control from another network, server/device executes schedules independently of phone, secure remote access and Bluetooth fallback. GitHub Pages alone is static hosting and cannot provide this backend. Verify network access, authentication, operating costs, connection recovery and battery impact before selecting a design. Do not store device credentials or private workplace information in this public repository.

## Status

Future features above are requirements and investigation items, not implemented or verified functionality. No firmware change is planned for the current manual-use release.
