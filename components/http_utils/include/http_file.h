#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

esp_err_t http_file_get_handler(httpd_req_t *);
