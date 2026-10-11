#pragma once
#include <Arduino.h>

// ==========================================
// Keypad Matrix Configuration (ESP32-S3)
// ==========================================

constexpr uint8_t NUM_ROWS = 4;
constexpr uint8_t NUM_COLS = 3;

// GPIO assignments for ESP32-S3
// NOTE: Adjust these pins to match your physical wiring.
// Columns act as OUTPUTS (drive HIGH)
constexpr uint8_t COLUMN_PINS[NUM_COLS] = {4, 5, 6};

// Rows act as INPUTS with internal PULLDOWN (read HIGH when key pressed)
constexpr uint8_t ROW_PINS[NUM_ROWS] = {7, 8, 9, 10};

// Keypad mapping (3 columns x 4 rows)
// Row 0: 1, 2, 3
// Row 1: 4, 5, 6
// Row 2: 7, 8, 9
// Row 3: *, 0, #
constexpr char KEY_MAP[NUM_ROWS][NUM_COLS] = {
    {'1', '2', '3'},
    {'4', '5', '6'},
    {'7', '8', '9'},
    {'*', '0', '#'}
};

// Debounce settling time in milliseconds
constexpr unsigned long DEBOUNCE_DELAY_MS = 25;
