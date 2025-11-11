/* --- Mesh CTL Client JSON Endpoint --- */
static void mesh_ctl_client_send(uint16_t dst_addr, uint32_t lightness, uint32_t temperature, int32_t delta_uv,
				 uint32_t transition_ms)
{
	ESP_LOGI(TAG, "Send CTL -> dst=0x%04X light=%u temp=%u duv=%d trans_ms=%u", dst_addr, lightness, temperature,
		 delta_uv, transition_ms);

	esp_ble_mesh_client_common_param_t common = {
		.opcode = ESP_BLE_MESH_MODEL_OP_LIGHT_CTL_SET,
		.model = light_ctl_client.model,
		.ctx.net_idx = 0,
		.ctx.app_idx = 0,
		.ctx.addr = dst_addr,
		.ctx.send_ttl = 3,
	};

	esp_ble_mesh_light_ctl_set_t set = {
		.ctl_lightness = (uint16_t)lightness,
		.ctl_temperature = (uint16_t)temperature,
		.ctl_delta_uv = (int16_t)delta_uv,
		.tid = (uint8_t)(esp_random() & 0xFF),
	};

	// Use the generic light client API
	esp_err_t err = esp_ble_mesh_light_client_set_state(&common, (esp_ble_mesh_light_client_set_state_t *)&set);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "Failed to send CTL Set: %s", esp_err_to_name(err));
	}
}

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

	mesh_ctl_client_send(dst, lightness, temperature, delta_uv, transition_ms);

	httpd_resp_set_type(req, "application/json");
	httpd_resp_sendstr(req, "{\"status\":\"ok\"}");

	return ESP_OK;
}

static const httpd_uri_t ctl_post_uri = { .uri = "/ctl",
					  .method = HTTP_POST,
					  .handler = ctl_post_handler,
					  .user_ctx = NULL };
