/* main.c - Application main entry point */

/*
 * SPDX-FileCopyrightText: 2017 Intel Corporation
 * SPDX-FileContributor: 2018-2021 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>
#include <inttypes.h>

#include "esp_log.h"
#include "esp_console.h"
#include "linenoise/linenoise.h"
#include "argtable3/argtable3.h"

#include "nvs.h"
#include "nvs_flash.h"

#include "esp_ble_mesh_common_api.h"
#include "esp_ble_mesh_provisioning_api.h"
#include "esp_ble_mesh_networking_api.h"
#include "esp_ble_mesh_config_model_api.h"
#include "esp_ble_mesh_generic_model_api.h"

#include "esp_http_server.h"

#include "cJSON.h"

#include "ble_mesh_example_init.h"
#include "ble_mesh_example_nvs.h"

#include "http_file.h"
#include "mesh_utils.h"

#include "cmd_system.h"
#include "cmd_wifi.h"
#include "cmd_nvs.h"

#include "board.h"
#include "console_settings.h"
#include "littlefs.h"
#include "wifi.h"

#define PROMPT_STR CONFIG_IDF_TARGET

/* Console command history can be stored to and loaded from a file.
 * The easiest way to do this is to use FATFS filesystem on top of
 * wear_levelling library.
 */
#define MOUNT_PATH "/data"
#define HISTORY_PATH MOUNT_PATH "/history.txt"

static const char *TAG = "onoff_client";

#define CID_ESP 0x02E5

static uint8_t dev_uuid[16] = { 0xdd, 0xdd };

static struct example_info_store {
	uint16_t net_idx; /* NetKey Index */
	uint16_t app_idx; /* AppKey Index */
	uint8_t onoff; /* Remote OnOff */
	uint8_t tid; /* Message TID */
} __attribute__((packed)) store = {
	.net_idx = ESP_BLE_MESH_KEY_UNUSED,
	.app_idx = ESP_BLE_MESH_KEY_UNUSED,
	.onoff = LED_OFF,
	.tid = 0x0,
};

static nvs_handle_t NVS_HANDLE;
static const char *NVS_KEY = "onoff_client";

static esp_ble_mesh_client_t onoff_client;

static esp_ble_mesh_cfg_srv_t config_server = {
	/* 3 transmissions with 20ms interval */
	.net_transmit = ESP_BLE_MESH_TRANSMIT(2, 20),
	.relay = ESP_BLE_MESH_RELAY_DISABLED,
	.relay_retransmit = ESP_BLE_MESH_TRANSMIT(2, 20),
	.beacon = ESP_BLE_MESH_BEACON_ENABLED,
#if defined(CONFIG_BLE_MESH_GATT_PROXY_SERVER)
	.gatt_proxy = ESP_BLE_MESH_GATT_PROXY_ENABLED,
#else
	.gatt_proxy = ESP_BLE_MESH_GATT_PROXY_NOT_SUPPORTED,
#endif
#if defined(CONFIG_BLE_MESH_FRIEND)
	.friend_state = ESP_BLE_MESH_FRIEND_ENABLED,
#else
	.friend_state = ESP_BLE_MESH_FRIEND_NOT_SUPPORTED,
#endif
	.default_ttl = 7,
};

ESP_BLE_MESH_MODEL_PUB_DEFINE(onoff_cli_pub, 2 + 1, ROLE_NODE);

static esp_ble_mesh_model_t root_models[] = {
	ESP_BLE_MESH_MODEL_CFG_SRV(&config_server),
	ESP_BLE_MESH_MODEL_GEN_ONOFF_CLI(&onoff_cli_pub, &onoff_client),
};

static esp_ble_mesh_elem_t elements[] = {
	ESP_BLE_MESH_ELEMENT(0, root_models, ESP_BLE_MESH_MODEL_NONE),
};

static esp_ble_mesh_comp_t composition = {
	.cid = CID_ESP,
	.element_count = ARRAY_SIZE(elements),
	.elements = elements,
};

/* Disable OOB security for SILabs Android app */
static esp_ble_mesh_prov_t provision = {
	.uuid = dev_uuid,
#if 0
    .output_size = 4,
    .output_actions = ESP_BLE_MESH_DISPLAY_NUMBER,
    .input_size = 4,
    .input_actions = ESP_BLE_MESH_PUSH,
#else
	.output_size = 0,
	.output_actions = 0,
#endif
};

static void mesh_example_info_store(void)
{
	ble_mesh_nvs_store(NVS_HANDLE, NVS_KEY, &store, sizeof(store));
}

static void mesh_example_info_restore(void)
{
	esp_err_t err = ESP_OK;
	bool exist = false;

	err = ble_mesh_nvs_restore(NVS_HANDLE, NVS_KEY, &store, sizeof(store), &exist);
	if (err != ESP_OK) {
		return;
	}

	if (exist) {
		ESP_LOGI(TAG, "Restore, net_idx 0x%04x, app_idx 0x%04x, onoff %u, tid 0x%02x", store.net_idx,
			 store.app_idx, store.onoff, store.tid);
	}
}

static void prov_complete(uint16_t net_idx, uint16_t addr, uint8_t flags, uint32_t iv_index)
{
	ESP_LOGI(TAG, "net_idx: 0x%04x, addr: 0x%04x", net_idx, addr);
	ESP_LOGI(TAG, "flags: 0x%02x, iv_index: 0x%08" PRIx32, flags, iv_index);
	board_led_operation(LED_G, LED_OFF);
	store.net_idx = net_idx;
	/* mesh_example_info_store() shall not be invoked here, because if the device
     * is restarted and goes into a provisioned state, then the following events
     * will come:
     * 1st: ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT
     * 2nd: ESP_BLE_MESH_PROV_REGISTER_COMP_EVT
     * So the store.net_idx will be updated here, and if we store the mesh example
     * info here, the wrong app_idx (initialized with 0xFFFF) will be stored in nvs
     * just before restoring it.
     */
}

static void example_ble_mesh_provisioning_cb(esp_ble_mesh_prov_cb_event_t event, esp_ble_mesh_prov_cb_param_t *param)
{
	switch (event) {
	case ESP_BLE_MESH_PROV_REGISTER_COMP_EVT:
		ESP_LOGI(TAG, "ESP_BLE_MESH_PROV_REGISTER_COMP_EVT, err_code %d", param->prov_register_comp.err_code);
		mesh_example_info_restore(); /* Restore proper mesh example info */
		break;
	case ESP_BLE_MESH_NODE_PROV_ENABLE_COMP_EVT:
		ESP_LOGI(TAG, "ESP_BLE_MESH_NODE_PROV_ENABLE_COMP_EVT, err_code %d",
			 param->node_prov_enable_comp.err_code);
		break;
	case ESP_BLE_MESH_NODE_PROV_LINK_OPEN_EVT:
		ESP_LOGI(TAG, "ESP_BLE_MESH_NODE_PROV_LINK_OPEN_EVT, bearer %s",
			 param->node_prov_link_open.bearer == ESP_BLE_MESH_PROV_ADV ? "PB-ADV" : "PB-GATT");
		break;
	case ESP_BLE_MESH_NODE_PROV_LINK_CLOSE_EVT:
		ESP_LOGI(TAG, "ESP_BLE_MESH_NODE_PROV_LINK_CLOSE_EVT, bearer %s",
			 param->node_prov_link_close.bearer == ESP_BLE_MESH_PROV_ADV ? "PB-ADV" : "PB-GATT");
		break;
	case ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT:
		ESP_LOGI(TAG, "ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT");
		prov_complete(param->node_prov_complete.net_idx, param->node_prov_complete.addr,
			      param->node_prov_complete.flags, param->node_prov_complete.iv_index);
		break;
	case ESP_BLE_MESH_NODE_PROV_RESET_EVT:
		break;
	case ESP_BLE_MESH_NODE_SET_UNPROV_DEV_NAME_COMP_EVT:
		ESP_LOGI(TAG, "ESP_BLE_MESH_NODE_SET_UNPROV_DEV_NAME_COMP_EVT, err_code %d",
			 param->node_set_unprov_dev_name_comp.err_code);
		break;
	default:
		break;
	}
}

void example_ble_mesh_send_gen_onoff_set(void)
{
	esp_ble_mesh_generic_client_set_state_t set = { 0 };
	esp_ble_mesh_client_common_param_t common = { 0 };
	esp_err_t err = ESP_OK;

	common.opcode = ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET_UNACK;
	common.model = onoff_client.model;
	common.ctx.net_idx = store.net_idx;
	common.ctx.app_idx = store.app_idx;
	common.ctx.addr = 0xFFFF; /* to all nodes */
	common.ctx.send_ttl = 3;
	common.msg_timeout = 0; /* 0 indicates that timeout value from menuconfig will be used */
#if ESP_IDF_VERSION < ESP_IDF_VERSION_VAL(5, 2, 0)
	common.msg_role = ROLE_NODE;
#endif

	set.onoff_set.op_en = false;
	set.onoff_set.onoff = store.onoff;
	set.onoff_set.tid = store.tid++;

	err = esp_ble_mesh_generic_client_set_state(&common, &set);
	if (err) {
		ESP_LOGE(TAG, "Send Generic OnOff Set Unack failed");
		return;
	}

	store.onoff = !store.onoff;
	mesh_example_info_store(); /* Store proper mesh example info */
}

static void example_ble_mesh_generic_client_cb(esp_ble_mesh_generic_client_cb_event_t event,
					       esp_ble_mesh_generic_client_cb_param_t *param)
{
	ESP_LOGI(TAG, "Generic client, event %u, error code %d, opcode is 0x%04" PRIx32, event, param->error_code,
		 param->params->opcode);

	switch (event) {
	case ESP_BLE_MESH_GENERIC_CLIENT_GET_STATE_EVT:
		ESP_LOGI(TAG, "ESP_BLE_MESH_GENERIC_CLIENT_GET_STATE_EVT");
		if (param->params->opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_GET) {
			ESP_LOGI(TAG, "ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_GET, onoff %d",
				 param->status_cb.onoff_status.present_onoff);
		}
		break;
	case ESP_BLE_MESH_GENERIC_CLIENT_SET_STATE_EVT:
		ESP_LOGI(TAG, "ESP_BLE_MESH_GENERIC_CLIENT_SET_STATE_EVT");
		if (param->params->opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET) {
			ESP_LOGI(TAG, "ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET, onoff %d",
				 param->status_cb.onoff_status.present_onoff);
		}
		break;
	case ESP_BLE_MESH_GENERIC_CLIENT_PUBLISH_EVT:
		ESP_LOGI(TAG, "ESP_BLE_MESH_GENERIC_CLIENT_PUBLISH_EVT");
		break;
	case ESP_BLE_MESH_GENERIC_CLIENT_TIMEOUT_EVT:
		ESP_LOGI(TAG, "ESP_BLE_MESH_GENERIC_CLIENT_TIMEOUT_EVT");
		if (param->params->opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET) {
			/* If failed to get the response of Generic OnOff Set, resend Generic OnOff Set  */
			example_ble_mesh_send_gen_onoff_set();
		}
		break;
	default:
		break;
	}
}

static void example_ble_mesh_config_server_cb(esp_ble_mesh_cfg_server_cb_event_t event,
					      esp_ble_mesh_cfg_server_cb_param_t *param)
{
	if (event == ESP_BLE_MESH_CFG_SERVER_STATE_CHANGE_EVT) {
		switch (param->ctx.recv_op) {
		case ESP_BLE_MESH_MODEL_OP_APP_KEY_ADD:
			ESP_LOGI(TAG, "ESP_BLE_MESH_MODEL_OP_APP_KEY_ADD");
			ESP_LOGI(TAG, "net_idx 0x%04x, app_idx 0x%04x", param->value.state_change.appkey_add.net_idx,
				 param->value.state_change.appkey_add.app_idx);
			ESP_LOG_BUFFER_HEX("AppKey", param->value.state_change.appkey_add.app_key, 16);
			break;
		case ESP_BLE_MESH_MODEL_OP_MODEL_APP_BIND:
			ESP_LOGI(TAG, "ESP_BLE_MESH_MODEL_OP_MODEL_APP_BIND");
			ESP_LOGI(TAG, "elem_addr 0x%04x, app_idx 0x%04x, cid 0x%04x, mod_id 0x%04x",
				 param->value.state_change.mod_app_bind.element_addr,
				 param->value.state_change.mod_app_bind.app_idx,
				 param->value.state_change.mod_app_bind.company_id,
				 param->value.state_change.mod_app_bind.model_id);
			if (param->value.state_change.mod_app_bind.company_id == 0xFFFF &&
			    param->value.state_change.mod_app_bind.model_id == ESP_BLE_MESH_MODEL_ID_GEN_ONOFF_CLI) {
				store.app_idx = param->value.state_change.mod_app_bind.app_idx;
				mesh_example_info_store(); /* Store proper mesh example info */
			}
			break;
		default:
			break;
		}
	}
}

static esp_err_t ble_mesh_init(void)
{
	esp_err_t err = ESP_OK;

	esp_ble_mesh_register_prov_callback(example_ble_mesh_provisioning_cb);
	esp_ble_mesh_register_generic_client_callback(example_ble_mesh_generic_client_cb);
	esp_ble_mesh_register_config_server_callback(example_ble_mesh_config_server_cb);

	err = esp_ble_mesh_init(&provision, &composition);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "Failed to initialize mesh stack (err %d)", err);
		return err;
	}

	err = esp_ble_mesh_node_prov_enable(
		(esp_ble_mesh_prov_bearer_t)(ESP_BLE_MESH_PROV_ADV | ESP_BLE_MESH_PROV_GATT));
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "Failed to enable mesh node (err %d)", err);
		return err;
	}

	ESP_LOGI(TAG, "BLE Mesh Node initialized");

	board_led_operation(LED_G, LED_ON);

	return err;
}

/* --- Mesh CTL Client JSON Endpoint --- */

static esp_err_t ctl_post_handler(httpd_req_t *req)
{
	char buf[512];
	int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
	if (ret <= 0) {
		httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "No data");
		return ESP_FAIL;
	}
	buf[ret] = '\0';

	ESP_LOGI(TAG, "Received JSON: %s", buf);

	cJSON *root = cJSON_Parse(buf);
	if (!root) {
		httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
		return ESP_FAIL;
	}

	uint16_t dst = (uint16_t)cJSON_GetObjectItem(root, "dst")->valuedouble;
	uint32_t lightness = (uint32_t)cJSON_GetObjectItem(root, "lightness")->valuedouble;
	uint32_t temperature = (uint32_t)cJSON_GetObjectItem(root, "temperature")->valuedouble;
	int32_t delta_uv = (int32_t)cJSON_GetObjectItem(root, "delta_uv")->valuedouble;
	uint32_t transition_ms = (uint32_t)cJSON_GetObjectItem(root, "transition_ms")->valuedouble;

	cJSON_Delete(root);

	example_ble_mesh_send_gen_onoff_set();
	//mesh_ctl_client_send(dst, lightness, temperature, delta_uv, transition_ms);

	httpd_resp_set_type(req, "application/json");
	httpd_resp_sendstr(req, "{\"status\":\"ok\"}");

	return ESP_OK;
}

static httpd_handle_t start_webserver(void)
{
	httpd_config_t config = HTTPD_DEFAULT_CONFIG();
	config.stack_size = 5120;
	config.uri_match_fn = httpd_uri_match_wildcard;
	httpd_handle_t server = NULL;

	if (httpd_start(&server, &config) == ESP_OK) {
		// Register specific endpoints first (higher priority)
		httpd_register_uri_handler(server, &(httpd_uri_t){ .uri = "/ctl",
								   .method = HTTP_POST,
								   .handler = ctl_post_handler,
								   .user_ctx = NULL });

		// Register catch-all file serving handler last
		httpd_register_uri_handler(server, &(httpd_uri_t){ .uri = "/*",
								   .method = HTTP_GET,
								   .handler = http_file_get_handler,
								   .user_ctx = "/www" });
		ESP_LOGI(TAG, "HTTP server started on port %d", config.server_port);
	} else {
		ESP_LOGE(TAG, "Failed to start HTTP server");
	}
	return server;
}

static void nvs_init(void)
{
	esp_err_t err;

	err = nvs_flash_init();
	if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
		ESP_ERROR_CHECK(nvs_flash_erase());
		err = nvs_flash_init();
	}
	ESP_ERROR_CHECK(err);
}

void app_main(void)
{
	ESP_LOGI(TAG, "Initializing...");

	board_init();
	nvs_init();
	wifi_init();
	littlefs_init();

	ESP_ERROR_CHECK(bluetooth_init());

	/* Open nvs namespace for storing/restoring mesh example info */
	ESP_ERROR_CHECK(ble_mesh_nvs_open(&NVS_HANDLE));

	ESP_ERROR_CHECK(mesh_utils_dev_uuid_init(dev_uuid));

	/* Initialize the Bluetooth Mesh Subsystem */
	ESP_ERROR_CHECK(ble_mesh_init());

	start_webserver();

	/* Initialize console output periheral (UART, USB_OTG, USB_JTAG) */
	initialize_console_peripheral();

	/* Initialize linenoise library and esp_console*/
	initialize_console_library(HISTORY_PATH);

	/* Prompt to be printed before each line.
	 * This can be customized, made dynamic, etc.
	 */
	const char *prompt = setup_prompt(PROMPT_STR ">");

	/* Register commands */
	esp_console_register_help_command();
	register_system_common();
#if SOC_LIGHT_SLEEP_SUPPORTED
	register_system_light_sleep();
#endif
#if SOC_DEEP_SLEEP_SUPPORTED
	register_system_deep_sleep();
#endif
#if (CONFIG_ESP_WIFI_ENABLED || CONFIG_ESP_HOST_WIFI_ENABLED)
	register_wifi();
#endif
	register_nvs();

	printf("\n"
	       "This is an example of ESP-IDF console component.\n"
	       "Type 'help' to get the list of commands.\n"
	       "Use UP/DOWN arrows to navigate through command history.\n"
	       "Press TAB when typing command name to auto-complete.\n"
	       "Ctrl+C will terminate the console environment.\n");

	if (linenoiseIsDumbMode()) {
		printf("\n"
		       "Your terminal application does not support escape sequences.\n"
		       "Line editing and history features are disabled.\n"
		       "On Windows, try using Windows Terminal or Putty instead.\n");
	}

	/* Main loop */
	while (true) {
		/* Get a line using linenoise.
		 * The line is returned when ENTER is pressed.
		 */
		char *line = linenoise(prompt);

		if (line == NULL) { /* Ignore empty lines */
			continue;
			;
		}

		/* Add the command to the history if not empty*/
		if (strlen(line) > 0) {
			linenoiseHistoryAdd(line);
			/* Save command history to filesystem */
			linenoiseHistorySave(HISTORY_PATH);
		}

		/* Try to run the command */
		int ret;
		esp_err_t err = esp_console_run(line, &ret);
		if (err == ESP_ERR_NOT_FOUND) {
			printf("Unrecognized command\n");
		} else if (err == ESP_ERR_INVALID_ARG) {
			// command was empty
		} else if (err == ESP_OK && ret != ESP_OK) {
			printf("Command returned non-zero error code: 0x%x (%s)\n", ret, esp_err_to_name(ret));
		} else if (err != ESP_OK) {
			printf("Internal error: %s\n", esp_err_to_name(err));
		}
		/* linenoise allocates line buffer on the heap, so need to free it */
		linenoiseFree(line);
	}

	ESP_LOGE(TAG, "Error or end-of-input, terminating console");
	esp_console_deinit();
}
