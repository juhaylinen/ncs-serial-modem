/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include "sm_at_host.h"
#include "sm_wifi_scan.h"

LOG_MODULE_REGISTER(sm_at_wifi, CONFIG_SM_LOG_LEVEL);

#define WIFI_SCAN_MAX_APS      20
#define WIFI_SCAN_CHANNEL_MASK 0x3fff
#define WIFI_SCAN_ACTION_MASK                                                                  \
	(NRF_MODEM_WIFI_SCAN_ACTIONS_IGNORE_PROBES |                                               \
	 NRF_MODEM_WIFI_SCAN_ACTIONS_IGNORE_LOCAL_ADDR |                                           \
	 NRF_MODEM_WIFI_SCAN_ACTIONS_INCREASE_MAX_GAIN |                                           \
	 NRF_MODEM_WIFI_SCAN_ACTIONS_ENABLE_OFFLINE_PROCESSING)

static atomic_t scan_busy;
static struct {
	struct modem_pipe *pipe;
	struct sm_wifi_scan_ap aps[WIFI_SCAN_MAX_APS];
} scan_request;

static void wifi_scan_done(int status, size_t count, bool truncated, void *context)
{
	struct modem_pipe *pipe = scan_request.pipe;

	ARG_UNUSED(context);

	for (size_t i = 0; i < count; i++) {
		const struct sm_wifi_scan_ap *ap = &scan_request.aps[i];
		char ssid_hex[(NRF_MODEM_WIFI_SCAN_SSID_BUF_LEN - 1) * 2 + 1];
		size_t ssid_len = strlen(ap->ssid);
		size_t hex_len;

		hex_len = bin2hex((const uint8_t *)ap->ssid, ssid_len, ssid_hex, sizeof(ssid_hex));
		if (ssid_len && hex_len == 0) {
			LOG_ERR("Wi-Fi SSID encoding failed: %d", -ENOMEM);
			continue;
		}

		urc_send_to(pipe,
			    "\r\n#XWIFIAP: \"%02x:%02x:%02x:%02x:%02x:%02x\","
			    "%d,%u,\"%s\"\r\n",
			    ap->mac_address[0], ap->mac_address[1], ap->mac_address[2],
			    ap->mac_address[3], ap->mac_address[4], ap->mac_address[5], ap->rssi,
			    ap->channel, ssid_hex);
	}
	urc_send_to(pipe, "\r\n#XWIFISCAN: %d,%zu,%d\r\n", status, count, truncated);
	atomic_clear(&scan_busy);
}

SM_AT_CMD_CUSTOM(xwifiscan, "AT#XWIFISCAN", handle_at_wifi_scan);
STATIC int handle_at_wifi_scan(enum at_parser_cmd_type cmd_type, struct at_parser *parser,
			       uint32_t param_count)
{
	struct nrf_modem_wifi_scan_start_params params = {
		.channels_bitmap = NRF_MODEM_WIFI_SCAN_WIFI_ALL_CHANNELS,
		.ap_max_count = WIFI_SCAN_MAX_APS,
	};
	uint16_t op;
	uint16_t max_aps = WIFI_SCAN_MAX_APS;
	int err;

	if (cmd_type == AT_PARSER_CMD_TYPE_TEST) {
		rsp_send("\r\n#XWIFISCAN: (1),<channels>,<dwell_ms>,<actions>,(1-%d)\r\n",
			 WIFI_SCAN_MAX_APS);
		return 0;
	}
	if (cmd_type != AT_PARSER_CMD_TYPE_SET || param_count < 2 || param_count > 6) {
		return -EINVAL;
	}

	err = at_parser_num_get(parser, 1, &op);
	if (err || op != 1) {
		return err ? err : -EINVAL;
	}
	if (param_count > 2) {
		err = at_parser_num_get(parser, 2, &params.channels_bitmap);
		if (err) {
			return err;
		}
		if (params.channels_bitmap == 0 ||
		    (params.channels_bitmap != NRF_MODEM_WIFI_SCAN_WIFI_ALL_CHANNELS &&
		     (params.channels_bitmap & ~WIFI_SCAN_CHANNEL_MASK) != 0)) {
			return -EINVAL;
		}
	}
	if (param_count > 3) {
		err = at_parser_num_get(parser, 3, &params.scan_time_desired_ms);
		if (err) {
			return err;
		}
		if (params.scan_time_desired_ms != 0 &&
		    params.scan_time_desired_ms < NRF_MODEM_WIFI_SCAN_TIME_MS_MIN) {
			return -EINVAL;
		}
	}
	if (param_count > 4) {
		err = at_parser_num_get(parser, 4, &params.actions);
		if (err) {
			return err;
		}
		if ((params.actions & ~WIFI_SCAN_ACTION_MASK) != 0) {
			return -EINVAL;
		}
	}
	if (param_count > 5) {
		err = at_parser_num_get(parser, 5, &max_aps);
		if (err) {
			return err;
		}
		if (max_aps == 0 || max_aps > WIFI_SCAN_MAX_APS) {
			return -EINVAL;
		}
		params.ap_max_count = max_aps;
	}

	if (!atomic_cas(&scan_busy, 0, 1)) {
		return -EBUSY;
	}
	scan_request.pipe = sm_at_host_get_current_pipe();
	if (!scan_request.pipe) {
		atomic_clear(&scan_busy);
		return -ENODEV;
	}
	err = sm_wifi_scan_start(&params, scan_request.aps, max_aps, wifi_scan_done, NULL);
	if (err) {
		atomic_clear(&scan_busy);
	}
	return err;
}
