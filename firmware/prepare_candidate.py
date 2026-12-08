from pathlib import Path
p=Path("targets/esp32-idf/boards/s3-n16r8.sdkconfig")
p.write_text(p.read_text()+"""
# Office Sign low-power candidate; preserve main crystal for reliable BLE timing.
CONFIG_PM_ENABLE=y
CONFIG_FREERTOS_USE_TICKLESS_IDLE=y
CONFIG_BT_CTRL_MODEM_SLEEP=y
CONFIG_BT_CTRL_MODEM_SLEEP_MODE_1=y
CONFIG_BT_CTRL_LPCLK_SEL_MAIN_XTAL=y
CONFIG_BT_CTRL_MAIN_XTAL_PU_DURING_LIGHT_SLEEP=y
""")
p=Path("targets/esp32-idf/src/main.cpp")
s=p.read_text()
needle='    od_health_app_boot();'
assert s.count(needle)==1
s=s.replace(needle,'''    // Office Sign: use DFS and automatic light sleep; retain fast CPU on demand.
#if CONFIG_PM_ENABLE
    const esp_pm_config_t office_pm = {
        .max_freq_mhz = 240, .min_freq_mhz = 40, .light_sleep_enable = true
    };
    const esp_err_t office_pm_result = esp_pm_configure(&office_pm);
    od_log_info("Office Sign power management result: %d", (int)office_pm_result);
#endif
'''+needle)
p.write_text(s)
