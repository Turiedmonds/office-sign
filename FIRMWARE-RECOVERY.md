# E1002 firmware recovery and upgrade plan

## Known working baseline
OpenDisplay 3.3.2, board s3-n16r8, Seeed reTerminal E1002. Office Sign web app remains unchanged. Official release: https://github.com/OpenDisplay/Firmware_Unified/releases/tag/3.3.2
Original application: https://github.com/OpenDisplay/Firmware_Unified/releases/download/3.3.2/opendisplay-s3-n16r8-app.bin
Original merged image: https://github.com/OpenDisplay/Firmware_Unified/releases/download/3.3.2/opendisplay-s3-n16r8-merged.bin
Checksums: https://github.com/OpenDisplay/Firmware_Unified/releases/download/3.3.2/SHA256SUMS

## Mandatory before flashing
On owner's Windows laptop, verify USB bootloader access, flash size and security/eFuse state; save a complete 16 MiB flash readback privately if permitted, verify size and checksum, and retain the device configuration and authentication key privately. Never upload flash dumps, credentials or configuration containing secrets to this public repository. Obtain and verify the official release binaries. Verify restoration instructions for the actual flash/security state. Do not erase flash or overwrite NVS as a routine update. The original partition table has NVS at 0x9000 and dual OTA application slots at 0x10000 and 0x650000; identify the active slot before any application-only flash. Dual slots do not establish automatic rollback support. USB recovery remains the independent fallback, subject to bootloader/security verification. Full merged image alone may not restore settings or credentials. No backup of the physical unit has yet been taken.

## Combined candidate
Target version 3.3.2 source, same board, same partition layout, same SEC2 protocol. Enable compatible BLE modem sleep and CPU frequency scaling, automatic light sleep only with a verified supported clock and wake configuration; review idle polling, locks and peripheral timing. Preserve existing advertising responsiveness and all image transfer/display completion behavior. Do not enable deep sleep during working hours. Scheduled overnight/weekend deep sleep with reliable wake and manual override is a separate functional requirement; do not claim supported until device-side scheduling, clock and wake implementation are verified. Build a single candidate for user acceptance after build/config checks; no requirement for user to install multiple incremental prototypes. No custom firmware built yet.

## Acceptance
Secure cold-start and foreground reconnect via existing Action Button; six normal status updates, custom messages, panel refresh completion, battery reporting, power-cycle recovery, reliable standby, and working USB restore. Compare energy use to original firmware; target 7–14 days under normal use, not a guarantee. Do not sacrifice Bluetooth availability for battery life. No firmware or web app installation changes made by this document.

## Other requirements
Autonomous calendar scheduling (clock sync, NZ daylight saving, working days/hours, leave/WFH, holidays, manual override, stored images) is future work; current phone app handles Finish Work manually. Apple Watch direct control is a separate controller project, not intrinsically a firmware change. Remote control over internet or a physical remote is optional, not needed for this release. See ROADMAP.md.
