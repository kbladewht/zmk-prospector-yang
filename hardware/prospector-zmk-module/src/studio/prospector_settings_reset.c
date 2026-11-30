#include <zephyr/kernel.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/sys/util.h>

#include <zmk/ble.h>
#include <zmk/studio/rpc.h>

#if IS_ENABLED(CONFIG_ZMK_STUDIO) && IS_ENABLED(CONFIG_ZMK_BLE)

#if IS_ENABLED(CONFIG_REBOOT)
static void prospector_settings_reboot_work(struct k_work *work) {
    ARG_UNUSED(work);
    sys_reboot(SYS_REBOOT_WARM);
}

K_WORK_DELAYABLE_DEFINE(prospector_settings_reboot, prospector_settings_reboot_work);
#endif

static int prospector_ble_bonds_settings_reset(void) {
    zmk_ble_clear_all_bonds();
#if IS_ENABLED(CONFIG_REBOOT)
    /* Let the Studio RPC response leave before the keyboard reboots. */
    k_work_schedule(&prospector_settings_reboot, K_MSEC(1000));
#endif
    return 0;
}

ZMK_RPC_SUBSYSTEM_SETTINGS_RESET(prospector_ble_bonds, prospector_ble_bonds_settings_reset);

#endif
