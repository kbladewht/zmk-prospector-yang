#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/retention/bootmode.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/sys/util.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/ble.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/settings.h>

#if IS_ENABLED(CONFIG_PROSPECTOR_PAIR_RESET_HOLD)

#define PAIR_RESET_HOLD_MS 5000
#define PAIR_RESET_FINALIZE_DELAY_MS 1000
#define PAIR_RESET_REBOOT_DELAY_MS 100
/* Right local (0,0) is the top-right key; with col-offset = 7 it maps to
 * logical position 13. Right local (0,1) maps to logical position 12. */
#define DFU_HOLD_POSITION 13
#define PAIR_RESET_POSITION 12

struct prospector_pair_reset_event {
    uint8_t source;
};

ZMK_EVENT_DECLARE(prospector_pair_reset_event);
ZMK_EVENT_IMPL(prospector_pair_reset_event);

#if IS_ENABLED(CONFIG_ZMK_SPLIT_RELAY_EVENT)
ZMK_RELAY_EVENT_HANDLE(prospector_pair_reset_event, prs, source);
ZMK_RELAY_EVENT_PERIPHERAL_TO_CENTRAL(prospector_pair_reset_event, prs, source);
#endif

static void prospector_pair_reset_reboot_work(struct k_work *work) {
    ARG_UNUSED(work);
    sys_reboot(SYS_REBOOT_WARM);
}

K_WORK_DELAYABLE_DEFINE(prospector_pair_reset_reboot, prospector_pair_reset_reboot_work);

static void prospector_pair_reset_finalize_work(struct k_work *work) {
    ARG_UNUSED(work);
    /* Peripheral side: full wipe, same as the most thorough factory reset. */
    bt_unpair(BT_ID_DEFAULT, NULL);
    zmk_settings_erase();
    k_work_schedule(&prospector_pair_reset_reboot, K_MSEC(PAIR_RESET_REBOOT_DELAY_MS));
}

K_WORK_DELAYABLE_DEFINE(prospector_pair_reset_finalize, prospector_pair_reset_finalize_work);

#if !IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
static void prospector_dfu_hold_work(struct k_work *work) {
    ARG_UNUSED(work);
    bootmode_set(BOOT_MODE_TYPE_BOOTLOADER);
    sys_reboot(SYS_REBOOT_WARM);
}

K_WORK_DELAYABLE_DEFINE(prospector_dfu_hold, prospector_dfu_hold_work);

static void prospector_pair_reset_hold_work(struct k_work *work) {
    ARG_UNUSED(work);
    struct prospector_pair_reset_event ev = {
        .source = ZMK_RELAY_EVENT_SOURCE_SELF,
    };
    raise_prospector_pair_reset_event(ev);
    k_work_schedule(&prospector_pair_reset_finalize, K_MSEC(PAIR_RESET_FINALIZE_DELAY_MS));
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

static int prospector_pair_reset_event_listener(const zmk_event_t *eh) {
    struct prospector_pair_reset_event *ev = as_prospector_pair_reset_event(eh);
    if (ev == NULL) {
        return ZMK_EV_EVENT_BUBBLE;
    }

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    /* Central side: full wipe too, including host profiles and split bonds. */
    bt_unpair(BT_ID_DEFAULT, NULL);
    zmk_settings_erase();
    k_work_schedule(&prospector_pair_reset_reboot, K_MSEC(PAIR_RESET_REBOOT_DELAY_MS));
#endif
    return ZMK_EV_EVENT_HANDLED;
}

ZMK_LISTENER(prospector_pair_reset_event, prospector_pair_reset_event_listener);
ZMK_SUBSCRIPTION(prospector_pair_reset_event, prospector_pair_reset_event);

#endif
