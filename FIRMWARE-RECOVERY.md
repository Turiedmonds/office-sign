# E1002 USB recovery

## Working baseline

This sign uses OpenDisplay 3.3.2 for the ESP32-S3 s3-n16r8 target. The installed low-power build from [Actions run 48135640588](https://github.com/Turiedmonds/office-sign/actions/runs/48135640588) passed an initial secure Bluefy connection and a physical OUT refresh. Workshop and overnight battery measurements are separate hardware checks.

The owner keeps the original 32 MB flash backup privately on the Windows laptop and has the working application-only image, checksum and build files in Downloads. Keep both recovery options. Keep flash dumps, authentication keys and device configuration with the owner.

The [original OpenDisplay release](https://github.com/OpenDisplay/Firmware_Unified/releases/tag/3.3.2) also provides the baseline application image and published checksums.

## Application-only recovery

Before a candidate installation or recovery, verify USB bootloader access, the COM port, the actual partition table, the active OTA slot and the application image checksum. The baseline 16 MiB partition layout has NVS at `0x9000`, app0 at `0x10000` and app1 at `0x650000`. Each app slot is `0x640000` bytes. The flash chip's physical size and partition layout are separate.

The previous installation used esptool to write the application-only image to the verified active app0 slot at `0x10000`. If a new installation fails, use USB to write the verified working low-power application image back to the slot that was overwritten. Confirm the port and target offset on the device before issuing the write. A dual-slot partition table alone does not provide automatic rollback from a USB write to the active slot.

Use application-only recovery first. Keep the bootloader, partition table and NVS intact. The private 32 MB backup is the fallback for restoring the full device when needed. A vendor merged image alone cannot restore this unit's original settings and Bluetooth credentials.
