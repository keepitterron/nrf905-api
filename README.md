# nRF905 API: my ventilation controller

Controls my Zehnder ComfoFan S over its 868 MHz RF link from my home network. An ESP32 with an nRF905 radio pretends
to be one more RF remote, and exposes a small JSON API that Home Assistant calls, plus a web page to test it by hand.

Based on [eelcohn/nRF905-API](https://github.com/eelcohn/nRF905-API), with the crash fix, a reworked web UI and a
proper status endpoint.

## My setup

| Part   | What I use |
|--------|------------|
| Board  | ESP32-WROOM-32 DevKit (30-pin) on a 30P expansion board |
| Radio  | nRF905 module, **868 MHz** (433 MHz modules can't talk to the fan), SMA antenna |
| Fan    | Zehnder ComfoFan S, single flow, with its two original RF remotes still working |
| Link   | Fan main unit ID `7B` (type 1), this device ID `CA` (type 3) |

### Wiring

| nRF905 | ESP32  |
|:------:|:------:|
| CE     | GPIO 27 |
| PWR    | GPIO 26 |
| TXEN   | GPIO 25 |
| CD     | GPIO 33 |
| AM     | GPIO 32 |
| DR     | GPIO 35 |
| SCK    | GPIO 14 |
| MISO   | GPIO 12 |
| MOSI   | GPIO 13 |
| CSN    | GPIO 15 |
| VCC    | 3V3    |
| GND    | GND    |

These are the defaults in `src/nRF905API/src/hardware/esp32.h`, so nothing needs changing in the code.

## Build and flash

1. Arduino IDE 2.x. On the Apple Silicon Mac, install Rosetta first or the build fails with `ctags: bad CPU type`:
   `softwareupdate --install-rosetta --agree-to-license`
2. *Settings → Additional boards manager URLs:*
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. *Boards Manager:* install **esp32 by Espressif, version 2.0.17**.
4. *Tools → Board:* **ESP32 Dev Module**.
5. Open `src/nRF905API/nRF905API.ino`, connect the board with a **data** USB cable (charge-only cables don't show a port)
   and upload.

Settings live in the ESP32's flash, so re-flashing keeps the WiFi and fan link.

## First-time setup

Only needed on a blank board, or after clearing the settings.

1. The ESP32 starts a WiFi network **`nRF905`**, password **`nrf905api`**.
2. Join it and open `http://192.168.4.1/`. The setup wizard walks through language, login, WiFi and linking to the fan.
3. For the fan link choose automatic linking and follow the prompts (power-cycle the fan when asked).
4. It reboots and joins the home WiFi.

If the home WiFi isn't reachable at boot (for example the router is still starting after a power cut), the setup
network stays up for 10 minutes, then the device restarts and tries the home WiFi again. It also restarts by itself if
WiFi stays down for 5 minutes while running.

## Finding it on the network

The Deco app can't reserve an IP address, so the device announces itself over mDNS:

**`http://nrf905-api.local/`**

That's the default hostname; if I changed it in the wizard, it's `<hostname>.local`. If a device can't resolve
`.local` names, look up its current IP in the Deco app's client list.

Login: the username and password set in the wizard (defaults `admin` / `nrf905`).

## Control page

`http://nrf905-api.local/` opens the control page (`/fan/`):

- **Status:** speed, output percentage, voltage and timer, read from the fan.
- **Speed:** low, medium, high, max, with an optional timer in minutes.
- **Voltage:** a slider from 0 to 10 V.
- **API log:** every request with its response time and raw JSON, handy to check what Home Assistant would get.

*Setup* in the top bar reopens the wizard.

## Logs

*Logs* in the top bar (`/logs/`) shows what the device has been printing, without a USB cable:

- **Device:** uptime, free memory, largest free memory block, and why it last restarted (power on, software
  restart, crash, task or interrupt watchdog, brownout).
- **Current log:** the last ~4 KB of log lines, each stamped with seconds since boot. It refreshes every 5 seconds.
- **Before last restart:** the log lines from just before the last restart. They survive crashes, watchdog resets and
  restarts, but not a power cut.
- **Download** saves both logs and the device info as a text file.

Memory use is logged every 10 minutes, so a slow memory leak shows up as `free=` going down over hours. The crash dump
itself (registers and backtrace) is printed by the ESP32's panic handler and only appears on the USB serial port
(Serial Monitor at 115200 baud).

## Home Assistant

Home Assistant calls the JSON endpoints directly. In `secrets.yaml`:

```yaml
ventilation_status: 'http://nrf905-api.local/api/v2/fan/status.json'
ventilation_low: 'http://nrf905-api.local/api/v2/fan/setspeed.json?speed=low'
ventilation_medium: 'http://nrf905-api.local/api/v2/fan/setspeed.json?speed=medium'
ventilation_high: 'http://nrf905-api.local/api/v2/fan/setspeed.json?speed=high'
ventilation_max: 'http://nrf905-api.local/api/v2/fan/setspeed.json?speed=max'
ventilation_max_30_mins: 'http://nrf905-api.local/api/v2/fan/setspeed.json?speed=max&timer=30'
ventilation_user: admin
ventilation_pass: nrf905
```

In `configuration.yaml`:

```yaml
rest_command:
  ventilation_low:
    url: !secret ventilation_low
    username: !secret ventilation_user
    password: !secret ventilation_pass
  # ...one entry per speed

rest:
  - resource: !secret ventilation_status
    username: !secret ventilation_user
    password: !secret ventilation_pass
    scan_interval: 300
    sensor:
      - name: Ventilation speed
        value_template: "{{ value_json.devices['7B'].speed }}"
      - name: Ventilation output
        value_template: "{{ value_json.devices['7B'].percentage }}"
        unit_of_measurement: '%'
      - name: Ventilation voltage
        value_template: "{{ value_json.devices['7B'].voltage }}"
        unit_of_measurement: 'V'
```

Every status read is a radio round trip to the fan, so a 5-minute `scan_interval` is plenty. If Home Assistant can't
resolve `nrf905-api.local`, use the IP from the Deco app instead.

## API

All endpoints use HTTP GET, need the login, and return JSON with a `result` of `ok`, `no_reply` (sent, but the fan
didn't answer) or `error`. Fan endpoints also return the raw radio frames they received in `rxdata`.

### Fan

| Endpoint | Parameters | Does |
|----------|------------|------|
| `/api/v2/fan/status.json` | `device_id` (optional, hex; default the linked fan) | Reads the fan's current settings |
| `/api/v2/fan/setspeed.json` | `speed`: `low`, `medium`, `high`, `max`; `timer`: minutes (optional) | Sets a speed preset |
| `/api/v2/fan/setvoltage.json` | `voltage`: `0.0` to `10.0` | Sets the fan voltage directly |
| `/api/v2/fan/link.json` | | Links to a fan (the wizard does this) |
| `/api/v2/fan/config.json` | `model`, `network`, `main_unit_id`, `device_id` | Sets the link details by hand |

`status.json` example:

```json
{"result":"ok","devices":{"7B":{"type":"fan","id":"7B","voltage":5.0,"percentage":50,"speed":"medium","timer":false}},"rxdata":["..."]}
```

`/api/test/fan/querydevice.json` still answers with the same data, so older Home Assistant config keeps working.

Speeds map to fixed outputs: low 30% (3 V), medium 50% (5 V), high 90% (9 V), max 100% (10 V). There is no "off"
preset; whether `setvoltage.json?voltage=0` stops the ComfoFan S is untested.

### Device

| Endpoint | Does |
|----------|------|
| `/api/v1/status.json` | Board, WiFi and radio status, including the stored fan link |
| `/api/v1/log.json` | Uptime, memory, last restart cause, current log and the log from before the last restart |
| `/api/v1/systemconfig.json?reset=true` | Restarts the ESP32 |
| `/api/v1/systemconfig.json?nvram=clear` | Clears all settings (back to first-time setup) |
| `/api/v1/receive.json` | Radio frames received since the last call |
| `/api/v1/send.json?txaddr=…&payload=…` | Sends a raw radio frame |
| `/api/v1/config.json` | Low-level nRF905 radio settings |

## Troubleshooting

- **`nrf905.status` is `failed` in `/api/v1/status.json`** (status register `00`, all addresses zero): the radio isn't
  answering over SPI. Check the CSN wire is on GPIO 15 and the others match the wiring table.
- **Commands return `no_reply`:** the fan didn't confirm. Check the antenna and distance, then try again.
- **Crashes or restarts:** open the *Logs* page. *Last restart* says what kind of reset it was, and *Before last
  restart* shows what the device was doing just before. For the full crash dump, connect USB and open the Serial
  Monitor at 115200 baud.

## Credits

Original firmware, protocol work and hardware designs by [eelcohn](https://github.com/eelcohn/nRF905-API), MIT
licensed (see `LICENSE`). Wiring for other boards, PCB designs and the original Home Assistant integration are in
that repository.

## Disclaimer

This project is an independent, unofficial project. It is not affiliated with, endorsed by or supported by
Zehnder Group, BUVA, ESPHome, Nabu Casa or any other manufacturer or organisation mentioned. All product names,
trademarks and other intellectual property of third parties mentioned in this project remain the property of
their respective owners and are used for identification and interoperability only.

The information and software in this project are provided "as is", for personal and educational use, without
warranty of any kind, express or implied, including fitness for a particular purpose. The protocol description
was obtained by observing radio traffic and may be incomplete or wrong. Using this project to control
ventilation equipment is at your own risk: it may, for example, affect the equipment's warranty, or its
ventilation of your home.

You must not use this project, or any information in it, in a harmful or illegal way, including in ways that
violate radio regulations or the rights of others. The author(s) of this project and the owners of any
third-party intellectual property cannot be held liable for any damage or loss resulting from the use or
misuse of this project or its information.
