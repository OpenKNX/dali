# ESP-IDF component (ignored by PlatformIO/Arduino builds).
# The test sketch src/main.cpp is not part of the component.
idf_component_register(
    SRCS
        "src/Dali/DataLinkLayer.cpp"
        "src/Dali/Master.cpp"
        "src/Dali/Slave.cpp"
        "src/Dali/Receiver/Base.cpp"
        "src/Dali/Receiver/Rmt.cpp"
        "src/Dali/Transmitter/Base.cpp"
        "src/Dali/Transmitter/Rmt.cpp"
    INCLUDE_DIRS "src"
    REQUIRES esp_driver_rmt esp_driver_gpio esp_timer esp_hw_support
)
