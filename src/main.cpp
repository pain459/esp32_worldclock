#include <Arduino.h>

#include "AppConfig.h"
#include "BoardConfig.h"

// Phase 0 scaffold (CLK-001): buildable skeleton for ESP32-S3-N16R8.
// Firmware logic (UTC engine, TM1638 driver, UI state machine) lands in
// subsequent phases per dual_timezone_clock_plan.md §6.

void setup() {
    Serial.begin(board::SERIAL_BAUD);
    delay(300);
    Serial.println();
    Serial.println("esp32_worldclock: Phase 0 scaffold build");
    Serial.printf("TM1638 pins: STB=%d CLK=%d DIO=%d\n", board::PIN_TM1638_STB,
                  board::PIN_TM1638_CLK, board::PIN_TM1638_DIO);
    Serial.printf("Flash: %u bytes\n", (unsigned)ESP.getFlashChipSize());
    Serial.printf("PSRAM: %u bytes\n", (unsigned)ESP.getPsramSize());
}

void loop() {
    delay(1000);
}
