# QMC5883P logger: microSD plus Wi-Fi SoftAP.
idf_component_register(
    SRCS "main.cpp" "app_mag.cpp" "app_sd_log.cpp" "app_wifi.cpp"
         "app_cbor.cpp" "mag_fft.cpp"
    INCLUDE_DIRS "." "${CMAKE_SOURCE_DIR}/include"
    REQUIRES
        driver
        freertos
        log
        esp-dsp
        esp_wifi
        esp_event
        esp_netif
        nvs_flash
        esp_timer
        lwip
)
