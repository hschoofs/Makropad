#pragma once

// Pinbelegung Elecrow CrowPanel 1.28" Rotary Display
// Quelle: Elecrow-Beispielcode example/Arduino/RotaryScreen_1_28/RotaryScreen_1_28.ino

// Stromversorgung: muss HIGH sein, solange das Display laeuft
#define PIN_POWER_1       1
#define PIN_POWER_2       2

// Drehgeber + Taster
#define PIN_ENCODER_A    45
#define PIN_ENCODER_B    42
#define PIN_ENCODER_SW   41

// Zwei externe Taster am I2C-Stecker (MX1.25, 4-polig), je zwischen Signal und GND.
// Interne Pull-ups sind an; am Stecker sitzen zusaetzlich Pull-ups und ein Pegelwandler (siehe PLAN.md).
#define PIN_KEY_1        38  // SDA
#define PIN_KEY_2        39  // SCL

// Display GC9A01, SPI (3-Draht, kein MISO)
#define PIN_LCD_SCLK     10
#define PIN_LCD_MOSI     11
#define PIN_LCD_DC        3
#define PIN_LCD_CS        9
#define PIN_LCD_RST      14
#define PIN_LCD_BL       46  // PWM, hoeherer Wert = heller

// Touch CST816D, I2C-Adresse 0x15 (Elecrow nutzt Wire1)
#define PIN_TP_SDA        6
#define PIN_TP_SCL        7
#define PIN_TP_INT        5
#define PIN_TP_RST       13

// LED-Ring: 5x WS2812, Farbreihenfolge GRB
#define PIN_LED_RING     48
#define LED_RING_COUNT    5

// Power-LED (Elecrow setzt LOW)
#define PIN_POWER_LED    40
