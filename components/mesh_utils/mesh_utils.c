#include <stdio.h>
#include <assert.h>

#include "mesh_utils.h"

#include "esp_compiler.h"
#include "esp_log.h"
#include "esp_err.h"

#include "esp_app_desc.h"
#include "esp_efuse.h"
#include "esp_efuse_table.h"

#include "sha3.h"

esp_err_t mesh_utils_dev_uuid_init(uint8_t *dev_uuid)
{
	const esp_app_desc_t *app_desc;
	uint8_t optional_unique_id[16];
	sha3_xof_t ctx;
	esp_err_t err;

	app_desc = esp_app_get_description();
	err = esp_efuse_read_field_blob(ESP_EFUSE_OPTIONAL_UNIQUE_ID, optional_unique_id,
					sizeof optional_unique_id * 8);
	if (err != ESP_OK)
		return err;

	shake128_init(&ctx);

	if (unlikely(!shake128_absorb(&ctx, optional_unique_id, sizeof optional_unique_id)))
		return ESP_ERR_INVALID_STATE;

	if (unlikely(!shake128_absorb(&ctx, (const uint8_t *)app_desc->project_name, strlen(app_desc->project_name))))
		return ESP_ERR_INVALID_STATE;

	shake128_squeeze(&ctx, dev_uuid, 16);

	// Set the version to 4 (most significant 4 bits of 7th byte)
	dev_uuid[6] = (dev_uuid[6] & 0x0f) | 0x40;

	// Set the variant to RFC 4122
	dev_uuid[8] = (dev_uuid[8] & 0x3f) | 0x80;

	return ESP_OK;
}
