# LilyGO T-SIM7000G board diagnostics

Standalone ESP-IDF project for the T-SIM7000G PCB marked `20-4-15`, with ESP32-WROVER-E N16R8 and SIM7000G. SDK version: **v6.1.1**, target: **esp32**. This is diagnostic firmware, not a tracker application.

## Build and flash

Install ESP-IDF v6.1.1 and its ESP32 tools, then activate its environment. On the development laptop:

```sh
. ~/.esp-idf/export.sh
cd board-diagnostics
idf.py build
idf.py -p /dev/serial/by-id/usb-1a86_USB_Single_Serial_576E014380-if00 flash
```

Remove microSD before flashing. Its connection to boot-strapping GPIO2 can prevent entry into download mode. The observed error is `Wrong boot mode detected (0xb)`.

Use a USB-A to USB-C data cable and adequate 5 V power. Keep the cellular and GNSS antennas connected. The default build skips microSD. To test it, enable `Board diagnostics → Test an inserted microSD card` in `idf.py menuconfig`, rebuild and flash. After flashing, disconnect power, insert the microSD, reconnect power, then capture a new test run. Remove the card again before any subsequent flash operation.

```sh
python tools/capture_serial.py \
  --port /dev/serial/by-id/usb-1a86_USB_Single_Serial_576E014380-if00 \
  --reset --seconds 360 --output results/diagnostics.log
```

The capture script requires pyserial, included in the ESP-IDF Python environment. Run only one serial-port tool at a time.

## Tests

| Test | Scope |
|---|---|
| Flash | Read identification/size; expect 16 MiB. No destructive flash-pattern test. |
| PSRAM | Expect 8 MiB physical; IDF startup test plus two patterns over a 1 MiB allocation. Classic ESP32 directly maps only part of the 8 MiB. |
| Wi-Fi | Passive access-point scan, count only; no connection or credentials. |
| Bluetooth | BLE controller initialization and enable/disable; no over-the-air link test. |
| microSD | SPI initialization and reads of first, middle and last sectors. No format, filesystem mount or writes. SDXC filesystem type does not affect this test. |
| ADC | Raw readings from battery GPIO35 and solar GPIO36, not calibrated voltages. |
| LED | GPIO12 toggles briefly; requires visual confirmation. |
| Modem | Probe common UART rates, one power-key pulse if silent, identify model/firmware, query SIM and registration. |
| GNSS | Enable antenna and receiver, observe for five minutes by default, reporting fix, satellites in view/used, maximum C/N0 and HDOP/PDOP/VDOP, then disable receiver and antenna power. Empty fields remain `n/a`. Change the duration with `CONFIG_DIAG_GNSS_SECONDS`. Version 0.2.1 logs coordinates and UTC for valid fixes at the user’s request. Keep raw logs private. |
| Stability | Heap integrity check and ten-second heartbeats. |

`PASS` confirms only the named test. `FAIL` increments the failure count. `UNVERIFIED` identifies a missing prerequisite or an untested function and is never a pass. A missing SD card cannot be distinguished from wiring or card faults by this test alone. GNSS needs sky visibility; no indoor fix does not establish a hardware fault.

The firmware does not configure an APN, open a cellular data session, send SMS, or issue persistent modem profile saves. It does not erase an incompatible NVS partition automatically. It leaves the modem powered after testing, so this is not a low-power benchmark.

## Board signals

ESP32 RX26 receives modem TX; ESP32 TX27 drives modem RX. DTR uses GPIO25, PWRKEY GPIO4. GPIO5 is not used for modem reset: the board labels RESET as NC and schematic R40 is unpopulated. SD uses CS13, CLK14, MOSI15 and MISO2. GNSS antenna power uses modem AT command `AT+CGPIO=0,48,1,1`, not ESP32 GPIO48.

## Backup and local artifacts

`results/original-flash.bin` is the full pre-test Flash backup, if captured on this laptop. It may contain private data and is ignored by Git, along with raw serial logs. Do not publish it. The source project does not depend on these files.

Build output and generated `sdkconfig` are ignored; `sdkconfig.defaults`, `partitions.csv` and `.idf-version` define the build. This project is part of the Spurtrak monorepository.

## References

- [ESP-IDF v6.1.1 release](https://github.com/espressif/esp-idf/releases/tag/v6.1.1)
- [LilyGO 20200415 schematic](https://github.com/Xinyuan-LilyGO/LilyGO-T-SIM7000G/blob/master/schematic/SIM7000G_20200415.pdf)
- [LilyGO T-SIM7000G ESP32 guide](https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series/blob/main/docs/en/esp32/sim7000-esp32/README.MD)

## GNSS parser test

The parser preserves empty CSV fields so that satellite counts and signal fields do not shift when no position is available. Run its host test with:

```sh
cc -Wall -Wextra -Werror -I main tests/gnss_fields_test.c -o /tmp/gnss_fields_test
/tmp/gnss_fields_test
```

Field mapping follows [SIM7000 AT Command Manual v1.04, section 15.2.2](https://simcom.ee/documents/SIM7000x/SIM7000%20Series_AT%20Command%20Manual_V1.04.pdf#page=224). Field 17 has inconsistent labels in that manual and is not reported. Satellite counters are modem-reported values; a position fix is checked separately.
