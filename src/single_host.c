/*
 * SPDX-License-Identifier: MIT
 *
 * Keep the keyboard connected to the host of the active BT profile only.
 *
 * ZMK accepts a connection from any bonded host while it is advertising,
 * so a host bonded to another profile (e.g. the iPhone on BT1 while BT0 is
 * active) reconnects at power-on and stays "connected" without receiving
 * any input. This drops such connections right after they are made.
 * Connections to the split peripheral (where we are the BLE central) and
 * pairing on an open (empty) profile are left alone.
 */

#include <zephyr/kernel.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>
#include <zmk/ble.h>

LOG_MODULE_REGISTER(single_host, CONFIG_ZMK_LOG_LEVEL);

static void single_host_connected(struct bt_conn *conn, uint8_t err) {
    struct bt_conn_info info;

    if (err || bt_conn_get_info(conn, &info) != 0) {
        return;
    }

    // Only host connections (we are the BLE peripheral); never the split link
    if (info.role != BT_CONN_ROLE_PERIPHERAL) {
        return;
    }

    // An empty profile is waiting for a new host to pair: accept it
    if (zmk_ble_active_profile_is_open()) {
        return;
    }

    if (bt_addr_le_cmp(bt_conn_get_dst(conn), zmk_ble_active_profile_addr()) == 0) {
        return;
    }

    char addr[BT_ADDR_LE_STR_LEN];
    bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));
    LOG_INF("Dropping connection from %s: not the active profile's host", addr);

    int ret = bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
    if (ret) {
        LOG_WRN("Failed to drop connection from %s: %d", addr, ret);
    }
}

static struct bt_conn_cb single_host_conn_callbacks = {
    .connected = single_host_connected,
};

static int single_host_init(void) {
    bt_conn_cb_register(&single_host_conn_callbacks);
    return 0;
}

SYS_INIT(single_host_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
