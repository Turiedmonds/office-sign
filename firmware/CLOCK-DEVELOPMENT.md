# E1002 development build

This firmware extends the existing low-power OpenDisplay 3.3.2 build with authenticated PCF8563 clock read and verification after setting the clock. The development app can compile a 42-day Auckland calendar and confirm that the device stored its revision when paired with firmware that includes the schedule command. Schedule execution, scheduled screen updates, overrides and timed deep sleep are still under development. This is an intermediate build for development verification.

The app reports the clock reading at the time of the Bluetooth request. Seeed documents a CR1220 holder for clock backup after a full power cycle. Time retention with the power switch off and resilience through deep sleep still need testing on the physical unit.

The owner already has the verified original 32 MB backup and the working low-power app image on the Windows laptop. Keep both. An eventual installation must verify the active OTA slot on the actual unit. For manual recovery, use the known-good application-only image and its checksum, writing to the verified active slot via USB. Avoid an erase or writes to bootloader, partition table, NVS or Bluetooth credentials. See FIRMWARE-RECOVERY.md for partition context.
