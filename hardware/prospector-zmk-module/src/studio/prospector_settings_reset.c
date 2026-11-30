#include <zephyr/sys/util.h>

#include <zmk/ble.h>
#include <zmk/studio/rpc.h>

#if IS_ENABLED(CONFIG_ZMK_STUDIO) && IS_ENABLED(CONFIG_ZMK_BLE)

static int prospector_ble_bonds_settings_reset(void) {
    zmk_ble_clear_all_bonds();
    return 0;
}

ZMK_RPC_SUBSYSTEM_SETTINGS_RESET(prospector_ble_bonds, prospector_ble_bonds_settings_reset);

#endif
