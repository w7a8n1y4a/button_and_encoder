# button-and-encoder

Publishes button gestures and rotary encoder actions over Wi-Fi.

Parameter | Implementation
-- | --
Type | controller
Platforms | esp8266, esp32, esp32s2, esp32s3, esp32s31, esp32c2, esp32c3, esp32c5, esp32c6, esp32c61
Contract version | v1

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

```json
{
  "FF_ENCODER_ENABLE": {
    "type": "bool",
    "enum": [
      false,
      true
    ],
    "default": true,
    "description": "Enable CLK and DT inputs. The button also works with this setting disabled.",
    "optional": false,
    "nullable": false
  },
  "PIN_BUTTON": {
    "type": "int",
    "min": -1,
    "max": 63,
    "default": -1,
    "description": "Active-low button GPIO with a pull-up. Use -1 for the platform default.",
    "optional": false,
    "nullable": false
  },
  "PIN_ENCODER_CLK": {
    "type": "int",
    "min": -1,
    "max": 63,
    "default": -1,
    "description": "Encoder CLK GPIO. Use -1 for the platform default.",
    "optional": false,
    "nullable": false
  },
  "PIN_ENCODER_DT": {
    "type": "int",
    "min": -1,
    "max": 63,
    "default": -1,
    "description": "Encoder DT GPIO. Use -1 for the platform default.",
    "optional": false,
    "nullable": false
  },
  "BUTTON_DEBOUNCE_TIME": {
    "type": "int",
    "min": 1,
    "max": 1000,
    "default": 20,
    "unit": "ms",
    "description": "Time for a button level to stabilize.",
    "optional": false,
    "nullable": false
  },
  "BUTTON_DOUBLE_CLICK_TIME": {
    "type": "int",
    "min": 1,
    "max": 10000,
    "default": 250,
    "unit": "ms",
    "description": "Time after the first release to complete a second short click.",
    "optional": false,
    "nullable": false
  },
  "BUTTON_LONG_PRESS_TIME": {
    "type": "int",
    "min": 1,
    "max": 10000,
    "default": 400,
    "unit": "ms",
    "description": "Time to hold the button for a long press.",
    "optional": false,
    "nullable": false
  },
  "ONE_CLICK_MESSAGE": {
    "type": "string",
    "nullable": true,
    "default": null,
    "max_length": 64,
    "description": "Extra text to publish on a single click. Use null to disable it.",
    "optional": false
  },
  "DOUBLE_CLICK_MESSAGE": {
    "type": "string",
    "nullable": true,
    "default": null,
    "max_length": 64,
    "description": "Extra text to publish on a double click. Use null to disable it.",
    "optional": false
  },
  "LONG_PRESS_MESSAGE": {
    "type": "string",
    "nullable": true,
    "default": null,
    "max_length": 64,
    "description": "Extra text to publish on a long press. Use null to disable it.",
    "optional": false
  },
  "RIGHT_ROTATE_MESSAGE": {
    "type": "string",
    "nullable": true,
    "default": null,
    "max_length": 64,
    "description": "Extra text to publish on a right detent. Use null to disable it.",
    "optional": false
  },
  "LEFT_ROTATE_MESSAGE": {
    "type": "string",
    "nullable": true,
    "default": null,
    "max_length": 64,
    "description": "Extra text to publish on a left detent. Use null to disable it.",
    "optional": false
  },
  "PUC_WIFI_SSID": {
    "type": "string",
    "max_length": 32,
    "example": "<SSID>",
    "description": "Wi-Fi network name.",
    "optional": false,
    "nullable": false
  },
  "PUC_WIFI_PASS": {
    "type": "string",
    "max_length": 64,
    "optional": true,
    "secret": true,
    "example": "<PASSWORD>",
    "description": "Wi-Fi password. Leave empty for an open network.",
    "nullable": false
  }
}
```

## Input

```json
{
  "update": {
    "type": "object",
    "qos": 1,
    "description": "Update the Unit program to the specified version.",
    "fields": {
      "command": {
        "type": "string",
        "max_bytes": 16,
        "enum": [
          "Update"
        ],
        "optional": false,
        "nullable": false
      },
      "pu_tag_version": {
        "type": "string",
        "max_bytes": 4096,
        "optional": false,
        "nullable": false
      },
      "asset_url": {
        "type": "string",
        "max_bytes": 2048,
        "optional": false,
        "nullable": false
      },
      "asset_name": {
        "type": "string",
        "max_bytes": 4096,
        "optional": false,
        "nullable": false
      }
    },
    "optional": false,
    "nullable": false,
    "extra": false,
    "codec": "json"
  },
  "env_update": {
    "type": "object",
    "qos": 1,
    "description": "Download and apply the current .env.",
    "fields": {
      "command": {
        "type": "string",
        "max_bytes": 16,
        "enum": [
          "EnvUpdate"
        ],
        "optional": false,
        "nullable": false
      }
    },
    "optional": false,
    "nullable": false,
    "extra": false,
    "codec": "json"
  },
  "io_topics_update": {
    "type": "object",
    "qos": 1,
    "description": "Download the current io_topics.yml and update subscriptions.",
    "fields": {
      "command": {
        "type": "string",
        "max_bytes": 16,
        "enum": [
          "IOTopicsUpdate"
        ],
        "optional": false,
        "nullable": false
      }
    },
    "optional": false,
    "nullable": false,
    "extra": false,
    "codec": "json"
  },
  "log_sync": {
    "type": "object",
    "qos": 1,
    "description": "Send stored logs through the log Output.",
    "fields": {
      "command": {
        "type": "string",
        "max_bytes": 16,
        "enum": [
          "LogSync"
        ],
        "optional": false,
        "nullable": false
      }
    },
    "optional": false,
    "nullable": false,
    "extra": false,
    "codec": "json"
  },
  "reset": {
    "type": "object",
    "qos": 1,
    "description": "Restart the device or program.",
    "fields": {
      "command": {
        "type": "string",
        "max_bytes": 16,
        "enum": [
          "Reset"
        ],
        "optional": false,
        "nullable": false
      }
    },
    "optional": false,
    "nullable": false,
    "extra": false,
    "codec": "json"
  }
}
```

## Output

```json
{
  "encoder_action": {
    "type": "string",
    "codec": "utf8",
    "qos": 0,
    "enum": [
      "One",
      "Double",
      "Long",
      "Right",
      "Left"
    ],
    "max_bytes": 6,
    "description": "Button gesture or a detent of rotation.",
    "examples": {
      "Single click": "One",
      "Double-click": "Double",
      "Long press": "Long",
      "Turn right": "Right",
      "Turn left": "Left"
    },
    "optional": false,
    "nullable": false,
    "routing": "broadcast"
  },
  "button_one_click_message": {
    "type": "string",
    "codec": "utf8",
    "qos": 0,
    "max_bytes": 256,
    "description": "Configured ONE_CLICK_MESSAGE on a single click.",
    "optional": false,
    "nullable": false,
    "routing": "broadcast"
  },
  "button_double_click_message": {
    "type": "string",
    "codec": "utf8",
    "qos": 0,
    "max_bytes": 256,
    "description": "Configured DOUBLE_CLICK_MESSAGE on a double click.",
    "optional": false,
    "nullable": false,
    "routing": "broadcast"
  },
  "button_long_press_message": {
    "type": "string",
    "codec": "utf8",
    "qos": 0,
    "max_bytes": 256,
    "description": "Configured LONG_PRESS_MESSAGE on a long press.",
    "optional": false,
    "nullable": false,
    "routing": "broadcast"
  },
  "encoder_right_rotate_message": {
    "type": "string",
    "codec": "utf8",
    "qos": 0,
    "max_bytes": 256,
    "description": "Configured RIGHT_ROTATE_MESSAGE on a right detent.",
    "optional": false,
    "nullable": false,
    "routing": "broadcast"
  },
  "encoder_left_rotate_message": {
    "type": "string",
    "codec": "utf8",
    "qos": 0,
    "max_bytes": 256,
    "description": "Configured LEFT_ROTATE_MESSAGE on a left detent.",
    "optional": false,
    "nullable": false,
    "routing": "broadcast"
  },
  "state": {
    "type": "object",
    "description": "Report the program version and system state.",
    "fields": {
      "pu_tag_version": {
        "type": "string",
        "max_bytes": 4096,
        "optional": false,
        "nullable": false
      },
      "time": {
        "type": "object",
        "optional": true,
        "fields": {
          "uptime": {
            "type": "int",
            "min": 0,
            "unit": "ms",
            "optional": true,
            "description": "Time elapsed since the Unit client initialized.",
            "nullable": false,
            "max": 9223372036854775807
          },
          "current_datetime": {
            "type": "int",
            "min": 0,
            "unit": "ms",
            "optional": true,
            "description": "Current device time in milliseconds since the Unix epoch.",
            "nullable": false,
            "max": 9223372036854775807
          }
        },
        "nullable": false,
        "extra": false
      },
      "memory": {
        "type": "object",
        "optional": true,
        "fields": {
          "ram_free": {
            "type": "int",
            "min": 0,
            "unit": "By",
            "optional": true,
            "nullable": false,
            "max": 9223372036854775807
          },
          "ram_size": {
            "type": "int",
            "min": 0,
            "unit": "By",
            "optional": true,
            "nullable": false,
            "max": 9223372036854775807
          },
          "flash_free": {
            "type": "int",
            "min": 0,
            "unit": "By",
            "optional": true,
            "nullable": false,
            "max": 9223372036854775807
          },
          "flash_size": {
            "type": "int",
            "min": 0,
            "unit": "By",
            "optional": true,
            "nullable": false,
            "max": 9223372036854775807
          }
        },
        "nullable": false,
        "extra": false
      },
      "network": {
        "type": "object",
        "optional": true,
        "fields": {
          "ip": {
            "type": "string",
            "max_bytes": 45,
            "optional": true,
            "nullable": false
          },
          "netmask": {
            "type": "string",
            "max_bytes": 45,
            "optional": true,
            "nullable": false
          },
          "gateway": {
            "type": "string",
            "max_bytes": 45,
            "optional": true,
            "nullable": false
          }
        },
        "nullable": false,
        "extra": false
      },
      "cpu": {
        "type": "object",
        "optional": true,
        "fields": {
          "frequency": {
            "type": "int",
            "min": 0,
            "unit": "Hz",
            "optional": true,
            "nullable": false,
            "max": 9223372036854775807
          },
          "cores": {
            "type": "int",
            "min": 1,
            "optional": true,
            "description": "Number of logical CPU cores.",
            "nullable": false,
            "max": 9223372036854775807
          }
        },
        "nullable": false,
        "extra": false
      }
    },
    "optional": false,
    "nullable": false,
    "extra": false,
    "codec": "json",
    "qos": 0,
    "routing": "broadcast"
  },
  "log": {
    "type": "array",
    "description": "Send a batch of log entries.",
    "min_items": 1,
    "items": {
      "type": "object",
      "fields": {
        "level": {
          "type": "string",
          "max_bytes": 16,
          "enum": [
            "Debug",
            "Info",
            "Warning",
            "Error",
            "Critical"
          ],
          "optional": false,
          "nullable": false
        },
        "text": {
          "type": "string",
          "max_bytes": 4096,
          "optional": false,
          "nullable": false
        },
        "create_datetime": {
          "type": "string",
          "max_bytes": 64,
          "optional": true,
          "nullable": false
        }
      },
      "optional": false,
      "nullable": false,
      "extra": false
    },
    "optional": false,
    "nullable": false,
    "codec": "json",
    "qos": 0,
    "routing": "broadcast"
  }
}
```
