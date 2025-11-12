set(srcs "main.c"
        "board.c"
        "littlefs.c"
        "wifi.c"
        "console_settings.c")

idf_component_register(SRCS "${srcs}"
                    INCLUDE_DIRS  "."
		    REQUIRES esp_driver_gpio esp_http_server
		    PRIV_REQUIRES json console esp_driver_uart esp_driver_usb_serial_jtag)
