# ESP-IDF component (ignored by PlatformIO/Arduino builds).
# The test sketch src/main.cpp is not part of the component.
idf_component_register(
    SRCS
        "src/Dali/DataLinkLayer/Hardware.cpp"
        "src/Dali/DataLinkLayer/Loop.cpp"
        "src/Dali/Master.cpp"
        "src/Dali/Slave.cpp"
        "src/Dali/DeviceTypes/Dt6Led.cpp"
        "src/Dali/DeviceTypes/Dt7Switching.cpp"
        "src/Dali/Outputs/Gpio.cpp"
        "src/Dali/Outputs/Pwm.cpp"
        "src/Dali/Receiver/Base.cpp"
        "src/Dali/Receiver/Rmt.cpp"
        "src/Dali/Transmitter/Base.cpp"
        "src/Dali/Transmitter/Rmt.cpp"
    INCLUDE_DIRS "src"
    REQUIRES esp_driver_rmt esp_driver_gpio esp_driver_ledc esp_timer esp_hw_support
)
