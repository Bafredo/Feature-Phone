# ESP32-S3 3x4 Keypad Test Project

This PlatformIO project tests a **3 Columns x 4 Rows** keypad matrix on an **ESP32-S3**, wired with anti-ghosting diodes where **power flows from Columns to Rows**.

---

## 1. Keypad Layout

```text
         Col 0     Col 1     Col 2
       (GPIO 4)  (GPIO 5)  (GPIO 6)
          |         |         |
Row 0 ----[ 1 ]-----[ 2 ]-----[ 3 ]    (GPIO 7)
          |         |         |
Row 1 ----[ 4 ]-----[ 5 ]-----[ 6 ]    (GPIO 8)
          |         |         |
Row 2 ----[ 7 ]-----[ 8 ]-----[ 9 ]    (GPIO 9)
          |         |         |
Row 3 ----[ * ]-----[ 0 ]-----[ # ]    (GPIO 10)
```

---

## 2. Diode Orientation & Anti-Ghosting Circuit

In this setup, **power flows from Columns to Rows**:
- **Columns** are configured as **OUTPUTS** (driven `HIGH` during scanning, default `LOW`).
- **Rows** are configured as **INPUTS with internal PULLDOWN resistors** (`INPUT_PULLDOWN`, default `LOW`).
- **Diodes** prevent current from back-feeding into inactive columns when multiple keys are pressed simultaneously.

### Schematic per switch:
```text
Column Pin (OUTPUT, HIGH)
        │
       ┌┴┐ Anode
       │▲│ Diode (e.g., 1N4148 or Schottky BAT54)
       └┬┘ Cathode (banded end)
        │
      ┌─o─┐ Key Switch
      │   │
      └─o─┘
        │
Row Pin (INPUT_PULLDOWN, reads HIGH when pressed)
```
> **Note:** The diode can be placed either before or after the switch, as long as the **anode points toward the Column** and the **cathode (band) points toward the Row**.

---

## 3. Pin Configuration

Configured in `include/keypad_config.h`:

| Signal | ESP32-S3 Pin | Direction | Resistor Mode |
|---|---|---|---|
| Column 0 | GPIO 4 | OUTPUT | None |
| Column 1 | GPIO 5 | OUTPUT | None |
| Column 2 | GPIO 6 | OUTPUT | None |
| Row 0 | GPIO 7 | INPUT | Internal Pull-Down |
| Row 1 | GPIO 8 | INPUT | Internal Pull-Down |
| Row 2 | GPIO 9 | INPUT | Internal Pull-Down |
| Row 3 | GPIO 10 | INPUT | Internal Pull-Down |

> Modify `include/keypad_config.h` to change pin assignments if you use different GPIOs.

---

## 4. How to Build & Run

### Build project:
```bash
pio run
```

### Upload to ESP32-S3:
```bash
pio run -t upload
```

### Open Serial Monitor:
```bash
pio device monitor -b 115200
```
