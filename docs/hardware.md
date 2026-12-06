# Hardware

The prototype uses a LILYGO T-SIM7000G PCB 20200415 with ESP32-WROVER-E, 16 MiB flash and SIM7000G. Check the actual board revision and flash size before flashing another device.

| Signal | ESP32 pin |
| --- | --- |
| Modem UART TX / RX | 27 / 26 |
| Modem DTR | 25 |
| Modem PWRKEY | 4 |
| SD CS / CLK / MOSI / MISO | 13 / 14 / 15 / 2 |

The main firmware and diagnostic firmware are separate ESP-IDF projects. Diagnostic logs can contain coordinates and modem identifiers; keep them private.

The tracker prefers SD at boot and falls back to its flash ring if SD cannot mount. It never formats the card automatically. App-only updates preserve commissioned-device NVS and journal partitions when the existing partition table matches the firmware README.

References:

- [LILYGO board repository](https://github.com/Xinyuan-LilyGO/LilyGO-T-SIM7000G)
- [PCB 20200415 schematic](https://github.com/Xinyuan-LilyGO/LilyGO-T-SIM7000G/blob/master/schematic/SIM7000G_20200415.pdf)
- [ESP32-WROVER-E datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-wrover-e_esp32-wrover-ie_datasheet_en.pdf)

## Battery sensing on PCB20200415

The GPIO35 ADC divider is 100k/100k on VVBAT, after the VBUS-controlled Q7
power switch. It does not directly sense the battery holder while USB is
connected. Hardware testing with USB and an installed battery produced 284 mV,
which firmware treats as an unavailable charge measurement. Firmware 0.6.0 infers
USB power from two successful readings below 1000 mV; ADC errors do not imply USB.
Battery-only operation
must be checked separately. Measuring charge during USB power requires a
separate sense connection; do not connect cell or USB voltage directly to a GPIO.
