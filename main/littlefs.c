#include <stdio.h>

#include "esp_log.h"
#include "esp_err.h"

#include "esp_littlefs.h"

static const char *TAG = "littlefs";

/* --- LittleFS Mount --- */
#define LITTLEFS_BASE_PATH "/www"

void littlefs_init(void)
{
	ESP_LOGI(TAG, "Mounting LittleFS partition");

	esp_vfs_littlefs_conf_t conf = {
		.base_path = LITTLEFS_BASE_PATH,
		.partition_label = "littlefs",
		.format_if_mount_failed = false,
		.dont_mount = false,
	};

	esp_err_t ret = esp_vfs_littlefs_register(&conf);
	if (ret != ESP_OK) {
		if (ret == ESP_FAIL) {
			ESP_LOGE(TAG, "Failed to mount or format filesystem");
		} else if (ret == ESP_ERR_NOT_FOUND) {
			ESP_LOGE(TAG, "Failed to find LittleFS partition");
		} else {
			ESP_LOGE(TAG, "Failed to initialize LittleFS (%s)", esp_err_to_name(ret));
		}
		return;
	}

	size_t total = 0, used = 0;
	ret = esp_littlefs_info(conf.partition_label, &total, &used);
	if (ret == ESP_OK) {
		ESP_LOGI(TAG, "LittleFS: %d KB total, %d KB used", total / 1024, used / 1024);
	}
}
