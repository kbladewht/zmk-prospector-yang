#include <stdio.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/retention/bootmode.h>
#include <zephyr/settings/settings.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/sys/util.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zmk/ble.h>
#endif

#if IS_ENABLED(CONFIG_PROSPECTOR_PAIR_RESET_HOLD)

#define PAIR_RESET_HOLD_MS 5000

/* Use the same partition as the known-good zmk_settings_erase2() routine. */
#define SETTINGS_PARTITION FIXED_PARTITION_ID(storage_partition)

/* Each half uses its own local (0,0)/(0,1). On the central half these are
 * logical positions 0/1; on the offset right half they are 13/12. Only
 * ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL events are accepted, so events from
 * the other half are ignored. */
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#define DFU_HOLD_POSITION 0
#define PAIR_RESET_POSITION 1
#else
#define DFU_HOLD_POSITION 13
#define PAIR_RESET_POSITION 12
#endif

static void prospector_dfu_hold_work(struct k_work *work) {
    ARG_UNUSED(work);
    bootmode_set(BOOT_MODE_TYPE_BOOTLOADER);
    sys_reboot(SYS_REBOOT_WARM);
}

K_WORK_DELAYABLE_DEFINE(prospector_dfu_hold, prospector_dfu_hold_work);

static void prospector_full_erase_and_reboot(void) {
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    /* Central: clear ZMK host profiles too. */
    zmk_ble_clear_all_bonds();
#endif

    /* Clear bonds for every configured local identity. */
    for (uint8_t id = 0; id < CONFIG_BT_ID_MAX; id++) {
        bt_unpair(id, NULL);
    }

    /* Explicitly remove ZMK's persisted BLE settings before the raw erase. */
    for (int i = 0; i < 8; i++) {
        char setting_name[32];
        snprintf(setting_name, sizeof(setting_name), "ble/profiles/%d", i);
        (void)settings_delete(setting_name);
        snprintf(setting_name, sizeof(setting_name), "ble/peripheral_addresses/%d", i);
        (void)settings_delete(setting_name);
    }
    (void)settings_save();
    k_msleep(100);

    const struct flash_area *fa;
    int rc = flash_area_open(SETTINGS_PARTITION, &fa);
    if (rc == 0) {
        rc = flash_area_erase(fa, 0, fa->fa_size);
        if (rc != 0) {
            LOG_ERR("Failed to erase settings flash: %d", rc);
        }
        flash_area_close(fa);
    } else {
        LOG_ERR("Failed to open settings flash: %d", rc);
    }

    k_msleep(100);
    sys_reboot(SYS_REBOOT_WARM);
}

static void prospector_pair_reset_hold_work(struct k_work *work) {
    ARG_UNUSED(work);
    prospector_full_erase_and_reboot();
}

K_WORK_DELAYABLE_DEFINE(prospector_pair_reset_hold, prospector_pair_reset_hold_work);

static int prospector_pair_reset_position_listener(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *ev = as_zmk_position_state_changed(eh);
    if (ev == NULL || ev->source != ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    if (ev->position == DFU_HOLD_POSITION) {
        if (ev->state) {
            k_work_schedule(&prospector_dfu_hold, K_MSEC(PAIR_RESET_HOLD_MS));
        } else {
            k_work_cancel_delayable(&prospector_dfu_hold);
        }
        return ZMK_EV_EVENT_BUBBLE;
    }

    if (ev->position == PAIR_RESET_POSITION) {
        if (ev->state) {
            k_work_schedule(&prospector_pair_reset_hold, K_MSEC(PAIR_RESET_HOLD_MS));
        } else {
            k_work_cancel_delayable(&prospector_pair_reset_hold);
        }
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(prospector_pair_reset_position, prospector_pair_reset_position_listener);
ZMK_SUBSCRIPTION(prospector_pair_reset_position, zmk_position_state_changed);

#endif
