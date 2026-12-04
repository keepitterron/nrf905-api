v1.1.0
* Fixed crashes after a few hours of running: received frames are read from the main loop instead of an interrupt routine
* The device restarts and retries WiFi instead of sleeping forever when the WiFi network isn't reachable at boot
* The device restarts when WiFi stays disconnected for 5 minutes
* Fixed settings saved by the setup pages being cut to 4 characters
* Fixed fan replies being matched to the wrong command
* Added endpoint /api/v2/fan/status.json (was /api/test/fan/querydevice.json, which still works)
* Added fan control page at /fan/, which is also the start page once WiFi is configured, with the ComfoFan S's three speeds
* New look for the setup pages
* mDNS is enabled: the device is reachable as <hostname>.local
* Static files are cached by the browser
* Added device log page at /logs/ and endpoint /api/v1/log.json, including the log from before the last restart
* Memory use is logged every 30 minutes
* Every radio frame sent or received is logged on one line, decoded, with repeats counted
* Quieter log with room for ~7 KB; status queries give up after 3 tries instead of 10
* status.json answers from the last settings the fan sent, to this device or a remote, and only asks the fan when they are old, a timer has ended or refresh=true is given
* status.json returns the age of the settings as `age` and the fan's raw reply bytes as `raw`
* Status polls with nothing new are left out of the log
* ESP32 only: removed ESP8266 and Raspberry Pi support
* Removed HTTPS, SSDP and NTP support
* Firmware updates over WiFi from the Arduino IDE (OTA), using the web login password
* Log lines carry the local date and time once the clock has synced from the internet
* Removed the radio scan test endpoints and the deprecated /api/v1/zehnder/* endpoints
* Removed the /config page and the advanced setup step
* Removed the PCB designs, Home Assistant integration and their documentation

v1.0.0
* The device will create a WiFi access point when no WiFi is configured, or when it can't connect to the configured WiFi network
* Configuration can now be now stored in NVRAM/EEPROM
* Improved reliability: Transmitting and receiving data is now handled by ISR's (Interrupt Service Routines)
* Improved reliability: All transmissions are now retransmitted 4 times
* On-board LED is now used to reflect status of Carrier Detect (ESP32 boards) or Data Ready (ESP8266 boards)
* Added HTML configuration wizard pages
* Added HTML fan configuration page
* Added HTML fan control page
* Added preliminary multi-language support
* Added preliminary support for Raspberry Pi boards
* Added endpoint /api/v2/fan/config.json
* Added endpoint /api/v2/fan/link.json
* Added endpoint /api/v2/fan/setvoltage.json
* Added endpoint /api/v2/fan/setspeed.json
* Added endpoint /api/v2/fan/settimer.json
* Deprecated endpoint /api/v1/zehnder/config.json
* Deprecated endpoint /api/v1/zehnder/link.json
* Deprecated endpoint /api/v1/zehnder/setpower.json
* Deprecated endpoint /api/v1/zehnder/settimer.json
* Added nvram=clear parameter to endpoint /api/v1/systemconfig.json
* Changed message when no IPv6 address is configured from 'failed' to 'n/a'
* Fixed NTP client
* Fixed power reset reason on ESP32 CPU's
* Removed ArduinoJson depencency
* Show user friendly error when compiling on non-supported platform/board

v0.3.2
* Fixed autoconfiguration for endpoint /api/v1/zehnder/config.json
* Fixed autoconfiguration for endpoint /api/v1/zehnder/link.json

v0.3.1
* Added endpoint /api/v1/zehnder/config.json
* Added endpoint /api/v1/zehnder/link.json
* Added endpoint /api/v1/zehnder/setpower.json
* Added endpoint /api/v1/zehnder/settimer.json
* Fixed stability issues

v0.3.0
* Renamed endpoints to .json
* Added /api/v1/systemconfig.json endpoint
* Set nRF905 to idle mode when writing config file
* Updated switching nRF905 modes when transmitting data
* Added storing the nRF905 config settings in NVRAM/EEPROM
* Fixed voltage measurement for ESP8266 boards
* Fixed stability issues

v0.2.1
* First public beta release

v0.2.0
* Unreleased test version

v0.1.1
* Unreleased test version

v0.1.0
* First test version

