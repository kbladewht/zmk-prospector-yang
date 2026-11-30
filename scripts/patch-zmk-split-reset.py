"""Temporary ZMK + BLE-management patches applied at build time:

1. "Reset Split Connection" clears only the central<->peripheral bond/address,
   leaving host HID profiles intact.
2. "Reset all settings" also clears all host HID profile bonds.

Patched files are restored after the build by corne-l.sh.
"""
from pathlib import Path
import shutil
import sys

TRACKED = []


def replace(path, old, new, marker):
    path = Path(path)
    if not path.exists():
        raise FileNotFoundError(path)
    text = path.read_text()
    if marker in text:
        return
    if text.count(old) != 1:
        raise ValueError(f"Unexpected ZMK anchor: {path}: {old!r}")
    backup = path.with_suffix(path.suffix + ".corne_l_orig")
    if not backup.exists():
        shutil.copy2(path, backup)
        TRACKED.append((path, backup))
    path.write_text(text.replace(old, new, 1))


def apply(workspace):
    workspace = Path(workspace)
    app = workspace / "zmk/app"
    ble_mgmt = workspace / "zmk-module-ble-management"

    # 1) Add the central-side clear function in ble.c.
    replace(
        app / "src/ble.c",
        """    return -ENOMEM;
}

#endif /* IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) */""",
        """    return -ENOMEM;
}

void zmk_ble_clear_split_peripheral_bonds(void) {
    for (int i = 0; i < ZMK_SPLIT_BLE_PERIPHERAL_COUNT; i++) {
        if (bt_addr_le_cmp(&peripheral_addrs[i], BT_ADDR_LE_ANY) == 0) {
            continue;
        }
        bt_unpair(BT_ID_DEFAULT, &peripheral_addrs[i]);
        char setting_name[32];
        sprintf(setting_name, "ble/peripheral_addresses/%d", i);
        settings_delete(setting_name);
        bt_addr_le_copy(&peripheral_addrs[i], BT_ADDR_LE_ANY);
    }
}

#endif /* IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) */""",
        "zmk_ble_clear_split_peripheral_bonds(void)",
    )

    # 2) Declare it in ble.h.
    replace(
        app / "include/zmk/ble.h",
        """#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
int zmk_ble_put_peripheral_addr(const bt_addr_le_t *addr);
#endif /* IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) */""",
        """#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
int zmk_ble_put_peripheral_addr(const bt_addr_le_t *addr);
void zmk_ble_clear_split_peripheral_bonds(void);
#endif /* IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) */""",
        "void zmk_ble_clear_split_peripheral_bonds(void);",
    )

    # 3) Make the existing DYA button call the split-only clear.
    replace(
        ble_mgmt / "src/studio/ble_management_handler.c",
        """#if IS_ENABLED(CONFIG_ZMK_SPLIT_BLE)
    // Clear all bonds to reset split connection
    zmk_ble_clear_all_bonds();
    result.success = true;
#else""",
        """#if IS_ENABLED(CONFIG_ZMK_SPLIT_BLE)
    // CORNE_L_SPLIT_RESET: clear only the split peripheral bond/address.
    // Host HID profile bonds are intentionally preserved.
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    zmk_ble_clear_split_peripheral_bonds();
    result.success = true;
#else
    bt_unpair(BT_ID_DEFAULT, NULL);
    result.success = true;
#endif
#else""",
        "CORNE_L_SPLIT_RESET",
    )

    # 4) Make "Reset all settings" clear all host HID profile bonds too.
    replace(
        app / "src/studio/core_subsystem.c",
        """#include <pb_encode.h>
#include <zmk/studio/core.h>
#include <zmk/studio/rpc.h>""",
        """#include <pb_encode.h>
#include <zmk/ble.h>
#include <zmk/studio/core.h>
#include <zmk/studio/rpc.h>""",
        "CORNE_L_RESET_CLEARS_BLE_BONDS",
    )
    replace(
        app / "src/studio/core_subsystem.c",
        """    ZMK_RPC_SUBSYSTEM_SETTINGS_RESET_FOREACH(sub) {
        int ret = sub->callback();
        if (ret < 0) {
            LOG_ERR("Failed to reset settings: %d", ret);
            return CORE_RESPONSE(reset_settings, false);
        }
    }

    return CORE_RESPONSE(reset_settings, true);""",
        """    ZMK_RPC_SUBSYSTEM_SETTINGS_RESET_FOREACH(sub) {
        int ret = sub->callback();
        if (ret < 0) {
            LOG_ERR("Failed to reset settings: %d", ret);
            return CORE_RESPONSE(reset_settings, false);
        }
    }

#if IS_ENABLED(CONFIG_ZMK_BLE)
    // CORNE_L_RESET_CLEARS_BLE_BONDS: "Reset all settings" should also forget
    // every host HID profile, not just registered settings subsystems.
    zmk_ble_clear_all_bonds();
#endif

    return CORE_RESPONSE(reset_settings, true);""",
        "CORNE_L_RESET_CLEARS_BLE_BONDS",
    )


def restore(workspace):
    workspace = Path(workspace)
    roots = [workspace / "zmk/app", workspace / "zmk-module-ble-management"]
    for root in roots:
        if not root.is_dir():
            continue
        for path in root.rglob("*.corne_l_orig"):
            original = path.with_suffix("")
            shutil.copy2(path, original)
            path.unlink()


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[1] not in ("apply", "restore"):
        raise SystemExit(f"Usage: {sys.argv[0]} apply|restore <workspace>")
    globals()[sys.argv[1]](sys.argv[2])
