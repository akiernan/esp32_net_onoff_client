set(srcs "main.c"
        "board.c"
        "littlefs.c"
        "wifi.c")

idf_component_register(SRCS "${srcs}"
                    INCLUDE_DIRS  "."
		    REQUIRES esp_driver_gpio esp_http_server
		    PRIV_REQUIRES json)
