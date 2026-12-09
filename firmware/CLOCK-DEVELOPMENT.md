# E1002 Office Sign candidate

The branch app pairs with this application-only OpenDisplay 3.3.2 image. Use the same branch revision for the app and firmware. Automatic scheduling starts disabled. The device stores a validated calendar for up to 42 days, draws built-in templates and uses OpenDisplay's ESP32 timer and button wake paths. The app keeps its existing local calendar and sends changes when you choose Save schedule to display. Resave before the reported expiry. The templates use fixed captions. Manual sign updates still support custom messages and return dates. A button wake holds the device awake for 90 minutes. Use Extend by 1 hour, Sleep now or Resume schedule for other exceptions.

The clock and schedule status are Bluetooth snapshots. Battery history stays in the app. This build retains the baseline DFS, automatic light sleep and BLE modem sleep settings. Light-sleep residency and expected working-week runtime require hardware measurement.

## Physical acceptance after software verification

Use a development copy of the app. Before flashing, verify the backup checksums and the active application slot on the actual unit. Keep the original 32 MB backup and the known-good application-only low-power build. Use manual USB application-only recovery to the verified active slot if needed. Preserve the bootloader, partition table and NVS. FIRMWARE-RECOVERY.md lists the original partition offsets.

1. Connect from Bluefy. Read the clock, sync phone time, disconnect, reconnect and confirm the device clock advances.
2. Record the original app settings. Set temporary working hours ending two minutes ahead, enable automatic scheduling and deep sleep, and save to the display. Close Bluefy and check that FINISHED WORK appears and the device stops advertising after the refresh.
3. Press a front button. Check that Bluefy reconnects and reports Button as the wake reason. Leave the display awake long enough to send a manual OUT and confirm it stays visible. Exercise Extend by 1 hour and Resume schedule separately.
4. Test timer wake independently. Temporarily set the working start several minutes ahead and finish later. Save the calendar while outside working hours. Check that the sign wakes and shows IN after the start time with Bluefy closed.
5. Verify custom text, return time, Finish Work, battery history, secure reconnect and last-sent preview. Restore the original hours and resend the schedule.
6. Compare measured battery use across a working day and a deep-sleep interval. Check switch-off clock retention separately. Seeed documents a CR1220 holder for clock backup after a full power cycle. Automatic wake requires the physical switch to remain on.
