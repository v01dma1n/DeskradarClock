# DeskradarClock app.

idf_component_register(
    SRCS
        "main.cpp"
        "deskradar_clock_app.cpp"
        "deskradar_clock_preferences.cpp"
        "deskradar_clock_access_point_manager.cpp"
        "disp_driver_gc9a01_deskradar.cpp"
        "radar_face.cpp"
        "flip_board.cpp"
        "flipdot_font.cpp"
        "radar_range.cpp"
        "radar_math.cpp"
        "view_controller.cpp"
        "adsb_manager.cpp"
        "large_airports_data.cpp"
    INCLUDE_DIRS
        "."
    REQUIRES
        esp32_ntp_clock
        esp32_wifi
        nvs_flash
        driver
        esp_lcd
        esp_http_client
        esp-tls
        json
        lvgl__lvgl
        espressif__esp_lvgl_port
        espressif__esp_lcd_gc9a01
    PRIV_REQUIRES
        esp_app_format
)

target_compile_options(${COMPONENT_LIB} PUBLIC -std=gnu++17)
