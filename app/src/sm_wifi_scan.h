/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#ifndef SM_WIFI_SCAN_H__
#define SM_WIFI_SCAN_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <nrf_modem_wifi_scan.h>

/** A Wi-Fi access point found during a scan. */
struct sm_wifi_scan_ap {
	uint8_t mac_address[NRF_MODEM_WIFI_SCAN_MAC_ADDRESS_LEN];
	char ssid[NRF_MODEM_WIFI_SCAN_SSID_BUF_LEN];
	int16_t rssi;
	uint8_t channel;
};

/**
 * @brief Callback for an accepted scan.
 *
 * Called once on sm_work_q. The caller owns the AP buffer until this callback returns.
 * The callback may run before sm_wifi_scan_start() returns. A new scan cannot be
 * started until the callback has returned.
 *
 * @param status Zero on success, a positive nrf_modem_wifi_scan_status on modem
 *               scan failure, or -ESHUTDOWN if the modem library shuts down.
 * @param count Number of APs stored in the caller's buffer.
 * @param truncated True if an AP result did not fit in the buffer.
 * @param context Caller context passed to sm_wifi_scan_start().
 */
typedef void (*sm_wifi_scan_done_cb_t)(int status, size_t count, bool truncated, void *context);

/**
 * @brief Start a modem Wi-Fi scan.
 *
 * The caller must keep @p aps and @p context valid until the completion callback returns.
 * Parameters are copied before this function returns. The modem's ap_max_count is independent
 * of the buffer capacity; excess results are dropped and reported to the callback.
 * Call from a thread after sm_work_q is started. Only one scan may be active at a time.
 *
 * @param params Modem scan parameters.
 * @param aps Caller-owned result buffer.
 * @param capacity Number of entries in @p aps, must be nonzero.
 * @param callback Completion callback.
 * @param context Caller context, may be NULL.
 *
 * @retval 0 Scan accepted, callback will be called.
 * @retval -EINVAL Invalid argument.
 * @retval -EBUSY A scan or its callback is in progress.
 * @retval -ENODEV Modem scan handler is not available.
 * @return Otherwise, an error returned by nrf_modem_wifi_scan_start().
 */
int sm_wifi_scan_start(const struct nrf_modem_wifi_scan_start_params *params,
		       struct sm_wifi_scan_ap *aps, size_t capacity,
		       sm_wifi_scan_done_cb_t callback, void *context);

#endif /* SM_WIFI_SCAN_H__ */
