#include <stdio.h>
#include <string.h>

#include "http_file.h"

#include "esp_log.h"
#include "esp_err.h"

#include "esp_http_server.h"

static const char *TAG = "http_file";

/* --- HTTP File Serving --- */
static const char *get_content_type(const char *path)
{
	const char *ext = strrchr(path, '.');
	if (!ext)
		return "text/plain";
	if (strcmp(ext, ".html") == 0)
		return "text/html";
	if (strcmp(ext, ".htm") == 0)
		return "text/html";
	if (strcmp(ext, ".css") == 0)
		return "text/css";
	if (strcmp(ext, ".js") == 0)
		return "application/javascript";
	if (strcmp(ext, ".json") == 0)
		return "application/json";
	if (strcmp(ext, ".png") == 0)
		return "image/png";
	if (strcmp(ext, ".jpg") == 0)
		return "image/jpeg";
	if (strcmp(ext, ".jpeg") == 0)
		return "image/jpeg";
	if (strcmp(ext, ".svg") == 0)
		return "image/svg+xml";
	if (strcmp(ext, ".ico") == 0)
		return "image/x-icon";
	if (strcmp(ext, ".txt") == 0)
		return "text/plain";
	return "application/octet-stream";
}

esp_err_t http_file_get_handler(httpd_req_t *req)
{
	char filepath[520];
	const char *uri = req->uri;

	// Serve index.html for root path
	if (strcmp(uri, "/") == 0) {
		uri = "/index.html";
	}

	snprintf(filepath, sizeof(filepath), "%s%s", (const char *)req->user_ctx, uri);
	ESP_LOGI(TAG, "Serving file: %s", filepath);

	// Open file
	FILE *file = fopen(filepath, "r");
	if (!file) {
		ESP_LOGW(TAG, "File not found: %s", filepath);
		httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "File not found");
		return ESP_FAIL;
	}

	// Set content type
	const char *content_type = get_content_type(filepath);
	httpd_resp_set_type(req, content_type);

	// Send file in chunks
	char chunk[1024];
	size_t read_bytes;
	do {
		read_bytes = fread(chunk, 1, sizeof(chunk), file);
		if (read_bytes > 0) {
			if (httpd_resp_send_chunk(req, chunk, read_bytes) != ESP_OK) {
				fclose(file);
				ESP_LOGE(TAG, "File sending failed");
				httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to send file");
				return ESP_FAIL;
			}
		}
	} while (read_bytes > 0);

	// Close file and finish response
	fclose(file);
	httpd_resp_send_chunk(req, NULL, 0);
	return ESP_OK;
}

#if 0
static const httpd_uri_t file_get_uri = { .uri = "/*",
					  .method = HTTP_GET,
					  .handler = http_file_get_handler,
					  .user_ctx = LITTLEFS_BASE_PATH };

static httpd_handle_t start_webserver(void)
{
	httpd_config_t config = HTTPD_DEFAULT_CONFIG();
	config.uri_match_fn = httpd_uri_match_wildcard;
	httpd_handle_t server = NULL;

	if (httpd_start(&server, &config) == ESP_OK) {
		// Register specific endpoints first (higher priority)
		httpd_register_uri_handler(server, &ctl_post_uri);
		// Register catch-all file serving handler last
		httpd_register_uri_handler(server, &file_get_uri);
		ESP_LOGI(TAG, "HTTP server started on port %d", config.server_port);
	} else {
		ESP_LOGE(TAG, "Failed to start HTTP server");
	}
	return server;
}

static httpd_handle_t start_webserver(void)
{
	httpd_config_t config = HTTPD_DEFAULT_CONFIG();
	config.uri_match_fn = httpd_uri_match_wildcard;
	httpd_handle_t server = NULL;

	if (httpd_start(&server, &config) == ESP_OK) {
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
#endif
