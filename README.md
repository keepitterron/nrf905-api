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

### Updating over WiFi

Once the device is on the home WiFi, new firmware can be uploaded without a cable:

1. In the Arduino IDE, open *Tools → Port*. Under *Network ports* the device shows up by its hostname
   (`nrf905-api` at its current IP).
2. Select it and upload as usual.
3. When the IDE asks for a password, use the web login password.

The *Logs* page shows `OTA: update started` and `OTA: update done, restarting`. If the network port doesn't appear,
make sure the Mac is on the same WiFi, or flash over USB.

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

- **Status:** speed, output percentage, voltage and timer, as last reported by the fan. *Refresh* asks the fan.
- **Speed:** low, medium and high, the same three steps as the remotes, with an optional timer in minutes.
- **API log:** every request with its response time and raw JSON, handy to check what Home Assistant would get.

*Setup* in the top bar reopens the wizard.

## Logs

*Logs* in the top bar (`/logs/`) shows what the device has been printing, without a USB cable:

- **Device:** uptime, free memory, largest free memory block, and why it last restarted (power on, software
  restart, crash, task or interrupt watchdog, brownout).
- **Current log:** the last ~7 KB of log lines. It refreshes every 5 seconds. Lines carry the local date and time
  (Europe/Amsterdam) once the clock has synced from the internet, a few seconds after joining WiFi. Lines from before
  that carry seconds since boot.
- **Before last restart:** the log lines from just before the last restart. They survive crashes, watchdog resets and
  restarts, but not a power cut.
- **Download** saves both logs and the device info as a text file.

### Radio lines

Every frame the device sends or hears on the fan's network gets one line: direction, sender > receiver as
`type:id`, the command, the decoded values and the raw parameter bytes. The fan repeats its frames, so identical frames
in a row are counted instead of logged again:

```
[2026-11-30 01:12:00] TX 03:CA > 01:7B 0D status query
[2026-11-30 01:12:00] RX 01:7B > 03:CA 07 fan settings: low, 30% [01 1E 02 06] (x9)
```

- `01:7B` is the fan, `03:CA` is this device, other `03:..` IDs are the remotes.
- The device hears the remotes too, so pressing a remote button shows up as an `RX 03:.. > 01:7B` line.
- A command the fan didn't answer gets a `no reply after N tries` line underneath.
- Status queries give up after 3 tries, the next poll asks again. Speed commands try up to 10 times.
- Status polls answered from memory, or with the same answer from the fan as the time before, are left out, so the
  log covers hours. A poll is logged when the fan's answer changes, when it needed retries or got no reply, when
  another frame was heard during it, and otherwise once every 30 minutes, with the number of polls left out in between.

Memory use is logged every 30 minutes, so a slow memory leak shows up as `free=` going down over hours. The crash dump
itself (registers and backtrace) is printed by the ESP32's panic handler and only appears on the USB serial port
(Serial Monitor at 115200 baud).

## Home Assistant

Home Assistant calls the JSON endpoints directly. In `secrets.yaml`:

```yaml
ventilation_status: 'http://nrf905-api.local/api/v2/fan/status.json'
ventilation_low: 'http://nrf905-api.local/api/v2/fan/setspeed.json?speed=low'
ventilation_medium: 'http://nrf905-api.local/api/v2/fan/setspeed.json?speed=medium'
ventilation_high: 'http://nrf905-api.local/api/v2/fan/setspeed.json?speed=high'
ventilation_high_30_mins: 'http://nrf905-api.local/api/v2/fan/setspeed.json?speed=high&timer=30'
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
    scan_interval: 60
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

Status reads are answered from memory (see [Fan](#fan)), so Home Assistant can poll as often as it likes without
radio traffic. If Home Assistant can't resolve `nrf905-api.local`, use the IP from the Deco app instead.

## API

All endpoints use HTTP GET, need the login, and return JSON with a `result` of `ok`, `no_reply` (sent, but the fan
didn't answer) or `error`. Fan endpoints also return the raw radio frames they received in `rxdata`.

### Fan

| Endpoint | Parameters | Does |
|----------|------------|------|
| `/api/v2/fan/status.json` | `device_id` (optional, hex; default the linked fan); `refresh=true` (optional) asks the fan now | Returns the fan's current settings |
| `/api/v2/fan/setspeed.json` | `speed`: `low`, `medium`, `high`, `max`; `timer`: minutes (optional) | Sets a speed preset |
| `/api/v2/fan/setvoltage.json` | `voltage`: `0.0` to `10.0` | Sets the fan voltage directly |
| `/api/v2/fan/link.json` | | Links to a fan (the wizard does this) |
| `/api/v2/fan/config.json` | `model`, `network`, `main_unit_id`, `device_id` | Sets the link details by hand |

`status.json` example:

```json
{"result":"ok","devices":{"7B":{"type":"fan","id":"7B","voltage":5.0,"percentage":50,"speed":"medium","timer":false,"age":42,"raw":"02320206"}},"rxdata":["..."]}
```

The fan answers every speed command and status query with its settings, and this device hears those answers whoever
asked, the remotes included. `status.json` returns the last one, and `age` says how many seconds ago the fan sent it.
The fan is only asked over the radio when:

- the last answer is 15 minutes old (2 minutes while the fan reports a running timer),
- a timer set through this device or a remote has ended, since the fan then changes speed by itself,
- this device has just restarted, or
- the call has `refresh=true`, like the control page's *Refresh* button.

If the fan loses power, `status.json` keeps returning the last answer until the next time the fan is asked, then
`no_reply`.

`raw` is the fan's reply as hex, one byte per value: speed, percentage and two bytes whose meaning isn't known yet.

`/api/test/fan/querydevice.json` still answers with the same data, so older Home Assistant config keeps working.

The ComfoFan S has three fixed steps, like its remotes: low 30% (3 V), medium 50% (5 V) and high 90% (9 V). It
can't be switched off over RF. `max` and `setvoltage.json` exist for other Zehnder and BUVA units: on the ComfoFan S,
`max` runs the same as high and other voltages don't give speeds in between.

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
- **Fan stuck on high and ignoring the remotes:** download the log as soon as it happens. The radio lines show what was
  sent on the fan's network before it got stuck, and whether the fan still answers anything.
- **Crashes or restarts:** open the *Logs* page. *Last restart* says what kind of reset it was, and *Before last
  restart* shows what the device was doing just before. For the full crash dump, connect USB and open the Serial
  Monitor at 115200 baud.

## Credits

Original firmware, protocol work and hardware designs by [eelcohn](https://github.com/eelcohn/nRF905-API), MIT
licensed (see `LICENSE`). Wiring for other boards, PCB designs and the original Home Assistant integration are in
that repository.
