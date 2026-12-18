# button-and-encoder

Publishes button gestures and rotary encoder actions over Wi-Fi.

Parameter | Implementation
-- | --
Type | controller
Platforms | esp8266, esp32, esp32s2, esp32s3, esp32s31, esp32c2, esp32c3, esp32c5, esp32c6, esp32c61
Contract version | v1

## Schema

<div align="center"><img align="center" src="https://minio.pepemoss.com/public-data/schema/button_encoder.png"></div>

## Work algorithm

A single click publishes `One` after the double-click window. Two short clicks completed within that window publish `Double`. Holding the button for the configured time publishes `Long` once. Each four-transition encoder detent publishes `Right` or `Left`.

All actions go to `encoder_action` as plain UTF-8 text. If an action has a configured message, the Unit also publishes that message verbatim on the corresponding `*_message` output. A `null` setting disables the extra publication. Set `FF_ENCODER_ENABLE=false` to use the button on its own.

Save GPIO, timing or message changes in Pepeunit and send `EnvUpdate` to apply them while the Unit is running. `IOTopicsUpdate` reloads the output addresses. The Unit also supports standard V1 state, logs, reset and OTA commands.

## Installation

1. Create a Button and Encoder Unit in Pepeunit. Under **Version**, select a tag and choose `button-and-encoder-CHIP.bin` for the board's chip. The same file supports USB installation and OTA updates. Use a board with at least 2 MB of flash for ESP8266 or 4 MB for ESP32.
2. In **Environment variables**, set `PUC_WIFI_SSID` and `PUC_WIFI_PASS`. Leave the password empty for an open network. Set `PIN_BUTTON`, `PIN_ENCODER_CLK` and `PIN_ENCODER_DT` to match the wiring or use `-1` for the defaults below. For a standalone button, set `FF_ENCODER_ENABLE=false`.
3. Download the firmware and `.env` from **Installation**. Connect the board over USB. Erase its flash, then write both files using [esptool](https://docs.espressif.com/projects/esptool/en/latest/esp32/installation.html).

   The erase step deletes all existing data on the board's flash. For ESP32-S31, use esptool 5.3.0 or later. [esptool 5.3.0 release notes](https://github.com/espressif/esptool/releases/tag/v5.3.0).

   ```sh
   esptool --port PORT --after no-reset erase-flash &&
   esptool --port PORT --after no-reset write-flash 0x0 button-and-encoder-CHIP.bin &&
   esptool --port PORT write-flash 0x1C000 .env
   ```

   Replace `PORT` with the serial port and `CHIP` with the chip in the filename. For ESP8266, write `.env` at `0x11000`.
4. Check that the Unit appears online. Link `encoder_action` to a receiver and verify that it receives actions when you press the button or turn the encoder.

Connect a normally open button between its GPIO and GND. When using a KY-040, connect `SW` to the button GPIO, `CLK` and `DT` to their configured GPIOs, `+` to 3.3 V and `GND` to ground. The firmware enables pull-ups on the inputs. Swap `CLK` and `DT` if the reported directions are reversed. Check your board's pinout and use GPIO numbers in the environment.

| Platform | Button | CLK | DT |
| --- | ---: | ---: | ---: |
| `esp8266` | 14 | 12 | 13 |
| `esp32` | 25 | 27 | 26 |
| `esp32s2`, `esp32s3` | 4 | 6 | 5 |
| `esp32s31` | 4 | 3 | 2 |
| `esp32c2`, `esp32c3`, `esp32c5`, `esp32c61` | 4 | 5 | 6 |
| `esp32c6` | 18 | 19 | 20 |

## Environment

| Name | Type | Default | Description |
| --- | --- | --- | --- |
| `FF_ENCODER_ENABLE` | `bool` | `true` | Enable CLK and DT inputs. The button also works with this setting disabled. |
| `PIN_BUTTON` | `int` | `-1` | Active-low button GPIO with a pull-up. Use -1 for the platform default. |
| `PIN_ENCODER_CLK` | `int` | `-1` | Encoder CLK GPIO. Use -1 for the platform default. |
| `PIN_ENCODER_DT` | `int` | `-1` | Encoder DT GPIO. Use -1 for the platform default. |
| `BUTTON_DEBOUNCE_TIME` | `int` | `20` | Time for a button level to stabilize. |
| `BUTTON_DOUBLE_CLICK_TIME` | `int` | `250` | Time after the first release to complete a second short click. |
| `BUTTON_LONG_PRESS_TIME` | `int` | `400` | Time to hold the button for a long press. |
| `ONE_CLICK_MESSAGE` | `string` | `null` | Extra text to publish on a single click. Use null to disable it. |
| `DOUBLE_CLICK_MESSAGE` | `string` | `null` | Extra text to publish on a double click. Use null to disable it. |
| `LONG_PRESS_MESSAGE` | `string` | `null` | Extra text to publish on a long press. Use null to disable it. |
| `RIGHT_ROTATE_MESSAGE` | `string` | `null` | Extra text to publish on a right detent. Use null to disable it. |
| `LEFT_ROTATE_MESSAGE` | `string` | `null` | Extra text to publish on a left detent. Use null to disable it. |
| `PUC_WIFI_SSID` | `string` | — | Wi-Fi network name. |
| `PUC_WIFI_PASS` | `string` | — | Wi-Fi password. Leave empty for an open network. |

## Input

| Topic | Type | QoS | Description |
| --- | --- | --- | --- |
| `update` | `object` | `1` | Update the Unit program to the specified version. |
| `env_update` | `object` | `1` | Download and apply the current .env. |
| `io_topics_update` | `object` | `1` | Download the current io_topics.yml and update subscriptions. |
| `log_sync` | `object` | `1` | Send stored logs through the log Output. |
| `reset` | `object` | `1` | Restart the device or program. |

## Output

| Topic | Type | QoS | Description |
| --- | --- | --- | --- |
| `encoder_action` | `string` | `0` | Button gesture or a detent of rotation. |
| `button_one_click_message` | `string` | `0` | Configured ONE_CLICK_MESSAGE on a single click. |
| `button_double_click_message` | `string` | `0` | Configured DOUBLE_CLICK_MESSAGE on a double click. |
| `button_long_press_message` | `string` | `0` | Configured LONG_PRESS_MESSAGE on a long press. |
| `encoder_right_rotate_message` | `string` | `0` | Configured RIGHT_ROTATE_MESSAGE on a right detent. |
| `encoder_left_rotate_message` | `string` | `0` | Configured LEFT_ROTATE_MESSAGE on a left detent. |
| `state` | `object` | `0` | Report the program version and system state. |
| `log` | `array` | `0` | Send a batch of log entries. |
