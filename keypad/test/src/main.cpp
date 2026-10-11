#include <Arduino.h>
#include "keypad_config.h"

// State tracking for each key
struct KeyState {
    bool rawState;          // Current raw instantaneous reading
    bool debouncedState;    // Confirmed debounced state (true = pressed)
    unsigned long lastChangeTime; // Timestamp of last raw state transition
};

KeyState keyMatrix[NUM_ROWS][NUM_COLS];

void initKeypad() {
    // Columns are outputs that source power (HIGH) one at a time
    for (uint8_t c = 0; c < NUM_COLS; c++) {
        pinMode(COLUMN_PINS[c], OUTPUT);
        digitalWrite(COLUMN_PINS[c], LOW);
    }

    // Rows are inputs with internal pull-down resistors
    // Current flows: Column (HIGH) -> Diode -> Switch -> Row (INPUT_PULLDOWN)
    for (uint8_t r = 0; r < NUM_ROWS; r++) {
        pinMode(ROW_PINS[r], INPUT_PULLDOWN);
    }

    // Initialize state structures
    for (uint8_t r = 0; r < NUM_ROWS; r++) {
        for (uint8_t c = 0; c < NUM_COLS; c++) {
            keyMatrix[r][c].rawState = false;
            keyMatrix[r][c].debouncedState = false;
            keyMatrix[r][c].lastChangeTime = 0;
        }
    }
}

void onKeyPressed(uint8_t row, uint8_t col, char key) {
    Serial.printf("[PRESS] Key: '%c'  (Row: %u [GPIO %u], Col: %u [GPIO %u])\n",
                  key, row, ROW_PINS[row], col, COLUMN_PINS[col]);
}

void onKeyReleased(uint8_t row, uint8_t col, char key) {
    Serial.printf("[RELEASE] Key: '%c'  (Row: %u, Col: %u)\n", key, row, col);
}

void scanKeypad() {
    unsigned long now = millis();

    for (uint8_t c = 0; c < NUM_COLS; c++) {
        // Drive current column HIGH (source power)
        digitalWrite(COLUMN_PINS[c], HIGH);
        // Microsecond delay for line capacitance settling
        delayMicroseconds(5);

        // Read all rows for this column
        for (uint8_t r = 0; r < NUM_ROWS; r++) {
            bool isHigh = (digitalRead(ROW_PINS[r]) == HIGH);
            KeyState &k = keyMatrix[r][c];

            // If raw reading changed, record transition time
            if (isHigh != k.rawState) {
                k.rawState = isHigh;
                k.lastChangeTime = now;
            }

            // If raw reading has been stable longer than debounce threshold
            if ((now - k.lastChangeTime) >= DEBOUNCE_DELAY_MS) {
                if (k.debouncedState != k.rawState) {
                    k.debouncedState = k.rawState;
                    char keyChar = KEY_MAP[r][c];

                    if (k.debouncedState) {
                        onKeyPressed(r, c, keyChar);
                    } else {
                        onKeyReleased(r, c, keyChar);
                    }
                }
            }
        }

        // Return column to LOW
        digitalWrite(COLUMN_PINS[c], LOW);
    }
}

void setup() {
    Serial.begin(115200);
    delay(1000); // Wait for serial connection to stabilize

    Serial.println("\n==========================================");
    Serial.println("  ESP32-S3 3x4 Keypad Test (Active Column)");
    Serial.println("==========================================");
    Serial.println("Power Flow: Columns (HIGH) -> Diode -> Switch -> Rows (PULLDOWN)");
    Serial.print("Columns (OUTPUTS): ");
    for (uint8_t c = 0; c < NUM_COLS; c++) {
        Serial.printf("GPIO%u ", COLUMN_PINS[c]);
    }
    Serial.println();

    Serial.print("Rows (INPUT_PULLDOWN): ");
    for (uint8_t r = 0; r < NUM_ROWS; r++) {
        Serial.printf("GPIO%u ", ROW_PINS[r]);
    }
    Serial.println();
    Serial.println("Matrix Layout:");
    Serial.println("  Col0 Col1 Col2");
    for (uint8_t r = 0; r < NUM_ROWS; r++) {
        Serial.printf("R%u: [%c]  [%c]  [%c]\n", r, KEY_MAP[r][0], KEY_MAP[r][1], KEY_MAP[r][2]);
    }
    Serial.println("------------------------------------------");
    Serial.println("Ready! Press any key on the keypad...");
    Serial.println("==========================================\n");

    initKeypad();
}

void loop() {
    scanKeypad();

    // Periodic heartbeat so serial monitor immediately shows the board is active
    static unsigned long lastHeartbeat = 0;
    if (millis() - lastHeartbeat >= 2000) {
        lastHeartbeat = millis();
        Serial.printf("[Scanning...] Ready for keypad input (Cols: %u,%u,%u | Rows: %u,%u,%u,%u)\n",
                      COLUMN_PINS[0], COLUMN_PINS[1], COLUMN_PINS[2],
                      ROW_PINS[0], ROW_PINS[1], ROW_PINS[2], ROW_PINS[3]);
    }

    // Yield briefly to avoid hogging CPU / watchdog triggers
    delayMicroseconds(500);
}

