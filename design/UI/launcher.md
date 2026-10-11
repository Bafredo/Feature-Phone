# Minimal Feature Phone Launcher (Pure Black Edition)

This document visualizes the **240 × 320 SPI TFT** portrait launcher layout adapted to a pure matte black / monochrome theme.

---

## 1. Visual Comparison

````carousel
![Black Edition (240x320)](/home/fred/.gemini/antigravity-cli/brain/57efc3cb-bed0-4b02-a925-28f404e8dba5/launcher_mockup_black.png)
<!-- slide -->
![Original Blue Reference](/home/fred/.gemini/antigravity-cli/brain/57efc3cb-bed0-4b02-a925-28f404e8dba5/original_reference.png)
````

---

## 2. Monochrome Color Palette

| Element | Color Hex | RGB | Description |
|---|---|---|---|
| **Display Background** | `#0A0A0A` | `(10, 10, 10)` | Pure matte black, high contrast & energy efficient |
| **Normal Tile Background** | `#181818` | `(24, 24, 24)` | Subtle dark charcoal cards with rounded corners ($r = 7\text{px}$) |
| **Normal Tile Border** | `#2A2A2A` | `(42, 42, 42)` | Minimal edge definition |
| **Focused / Active Tile** | `#242424` | `(36, 36, 36)` | Bright `#FFFFFF` 2px border for immediate D-Pad cursor feedback |
| **Primary Text & Icons** | `#FFFFFF` | `(255, 255, 255)` | Crisp white for maximum legibility on 240x320 |
| **Secondary / Status Text**| `#B4B4B4` | `(180, 180, 180)` | Header and softkey labels |
| **Battery Gauge** | `#50DC78` | `(80, 220, 120)` | Subtle green indicator inside battery glyph |

---

## 3. Pixel-Precise 240 × 320 Dimensions

```text
0 px  ┌────────────────────────────────────────────────────────┐
      │ ZeroPhone OS                             ▂▄▆█ [■]      │ <- Status Bar (H = 24px)
24 px ├────────────────────────────────────────────────────────┤
      │                                                        │
      │                         12:00                          │ <- Clock (H = 46px)
      │                                                        │
70 px ├────────────────────────────────────────────────────────┤
      │  ┌──────────┐       ┌──────────┐       ┌──────────┐    │
      │  │    📞    │       │    💬    │       │    👤    │    │ <- Row 1 (H = 62px)
      │  │  Calls   │       │   SMS    │       │ Contacts │    │
      │  └──────────┘       └──────────┘       └──────────┘    │
      │                                                        │
      │  ┌──────────┐       ┌──────────┐       ┌──────────┐    │
      │  │    ✉     │       │    🌐    │       │    🖩    │    │ <- Row 2 (H = 62px)
      │  │  Email   │       │ Internet │       │Calculator│    │
      │  └──────────┘       └──────────┘       └──────────┘    │
      │                                                        │
      │  ┌──────────┐       ┌──────────┐       ┌──────────┐    │
      │  │    🕒    │       │    ⏰    │       │    ⚙     │    │ <- Row 3 (H = 62px)
      │  │  Clock   │       │  Alarms  │       │ Settings │    │
      │  └──────────┘       └──────────┘       └──────────┘    │
296 px├────────────────────────────────────────────────────────┤
      │ Select                                            Back │ <- Softkey Bar (H = 24px)
320 px└────────────────────────────────────────────────────────┘
```

* **Grid Columns**: 3 columns of $68\text{px}$ width.
* **Grid Margins & Gaps**: $10\text{px}$ side margins, $8\text{px}$ inter-tile spacing.

---

## 4. Keypad & D-Pad Navigation Mapping

| Physical Control | Launcher Action |
|---|---|
| **D-Pad Up / Down / Left / Right** | Moves the focus border across the 3×3 grid with wraparound |
| **Center / OK Key** | Opens the selected app (`Calls`, `SMS`, etc.) |
| **Left Softkey** | Activates contextual action (`Select` / `Options`) |
| **Right Softkey** | `Back` / Exits current sub-screen |
| **Keypad 0–9 (from Home screen)** | Immediately opens the **Dialer** with that digit entered |
| **Call Button (Green)** | Opens Call log / Dialer |
| **End Button (Red)** | Always returns to Home Screen |