#pragma once
// Platform abstraction: the library builds with Arduino (ESP32, RP2040) and with plain ESP-IDF.

#if defined(ARDUINO)
  #include <Arduino.h>
  #if defined(ARDUINO_ARCH_ESP32)
    #define DALI_ARCH_ESP32
  #elif defined(ARDUINO_ARCH_RP2040)
    #define DALI_ARCH_RP2040
  #endif
#elif defined(ESP_PLATFORM)
  // plain ESP-IDF
  #define DALI_ARCH_ESP32
  #include <math.h>
  #include <stdint.h>
  #include <stdio.h>
  #include <vector>
  #include "esp_timer.h"

  typedef unsigned int uint;

  static inline unsigned long micros()
  {
      return (unsigned long)esp_timer_get_time();
  }
#else
  #error "Dali: unsupported platform"
#endif

#if defined(DALI_ARCH_ESP32)
  #include "esp_random.h"
#endif

/** 32 bit random number (hardware RNG on ESP32). */
static inline uint32_t daliRandom32()
{
#if defined(DALI_ARCH_ESP32)
    return esp_random();
#elif defined(DALI_ARCH_RP2040)
    return rp2040.hwrand32();
#else
    return (uint32_t)random();
#endif
}

// Logging: ESP_LOG with tag "dali" on ESP32, printf elsewhere. Format without trailing newline.
#define DALI_LOG_TAG "dali"
#if defined(DALI_ARCH_ESP32)
  #include "esp_log.h"
  #define DALI_LOGE(format, ...) ESP_LOGE(DALI_LOG_TAG, format, ##__VA_ARGS__)
  #define DALI_LOGW(format, ...) ESP_LOGW(DALI_LOG_TAG, format, ##__VA_ARGS__)
  #define DALI_LOGI(format, ...) ESP_LOGI(DALI_LOG_TAG, format, ##__VA_ARGS__)
  #define DALI_LOGD(format, ...) ESP_LOGD(DALI_LOG_TAG, format, ##__VA_ARGS__)
#else
  #define DALI_LOGE(format, ...) printf("E " DALI_LOG_TAG ": " format "\n", ##__VA_ARGS__)
  #define DALI_LOGW(format, ...) printf("W " DALI_LOG_TAG ": " format "\n", ##__VA_ARGS__)
  #define DALI_LOGI(format, ...) printf("I " DALI_LOG_TAG ": " format "\n", ##__VA_ARGS__)
  #define DALI_LOGD(format, ...) printf("D " DALI_LOG_TAG ": " format "\n", ##__VA_ARGS__)
#endif

/** Pass as rxTaskCore to let the library choose the core of the RX task. */
#define DALI_TASK_CORE_AUTO -1
