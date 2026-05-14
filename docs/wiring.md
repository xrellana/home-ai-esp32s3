# Wiring

## ESP32-S3-N16R8 to INMP441

| INMP441 | ESP32-S3 |
| --- | --- |
| SD | GPIO6 |
| SCK | GPIO5 |
| WS | GPIO4 |
| VDD | 3V3 |
| GND | GND |
| L/R | GND first |

`L/R` selects the I2S slot. The firmware currently reads the left slot. If the
recorded signal is silent, move `L/R` to 3V3 or change `slot_mask` in
`main/src/audio_mic.c`.

## ESP32-S3-N16R8 to MAX98357A

| MAX98357A | ESP32-S3 |
| --- | --- |
| DIN | GPIO7 |
| BCLK | GPIO15 |
| LRC | GPIO16 |
| VIN | 5V or 3V3, depending on your breakout |
| GND | GND |

Keep all grounds common. Use short I2S wires during bring-up.
