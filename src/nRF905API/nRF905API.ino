 /*
  nRF905 API - API to control a nRF905 transceiver module
  written by Eelco Huininga 2020
*/

#include "nRF905API.h"
#include "log.h"						// Log.*
#include "board.h"
#include "fan.h"						// Fan class
#include "nvram.h"						// NVRAMBuffer
#include "ssdp.h"
#include "utils.h"
#include "src/api/json_api.h"
#include "src/hardware/nrf905.h"
#include "src/html/html.h"
#include "src/html/configwizard.h"
#include "src/html/javascript.h"				// javascriptAddHandlers()
#include "src/html/stylesheet.h"				// stylesheetAddHandlers()
#include "src/html/icons.h"					// iconsAddHandlers()

#include <DNSServer.h>
#include <EEPROM.h>
#if NRF905API_NTP == 1
#include <NTPClient.h>
#include <WiFiUdp.h>
#endif
#if NRF905API_OTA == 1
#include <ArduinoOTA.h>
#endif

#if NRF905API_NTP == 1
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP);
#endif
DNSServer dnsServer;

Board *	board = new Board();
nRF905 *	nrf905 = new nRF905(PIN_AM, PIN_CD, PIN_CE, PIN_DR, PIN_PWR, PIN_TXEN, PIN_SPICS, NRF905_SPI_FREQUENCY);
Fan *		fan = new Fan();
NVRAMBuffer	config;
bool		rx_buffer_overflow;
size_t		rxnum;
uint8_t	txbuffer[NRF905_MAX_FRAMESIZE] = {0},
		rxbuffer_overflow[NRF905_MAX_FRAMESIZE] = {0},
		rxbuffer[rxbuffersize][NRF905_MAX_FRAMESIZE] = {0};
unsigned long	startTime;
unsigned long	wifiDisconnectedSince = 0;
unsigned long	lastHeapLog = 0;



/*
    Setup
*/

void setup() {
	uint8_t	wifi_connect_retries;
	bool		configured;

	Log.begin();			// Before anything is logged: keeps the log from before the last restart
	delay(2000);			// Delay so the serial monitor can start up TODO remove in final release

	// Set up hardware board
	board->setOnBoardLED(false);	// Turn off on-board LED
	board->setADCtoVccMode();	// Set ADC to on-board Vcc measurement

	// Setup the serial connection
	Serial.begin(SERIAL_SPEED);
	Log.printf("\n%s version %s\n", firmware_title, firmware_version);
	Log.printf("Reset cause: %s\n", Log.resetCause());

	// Setup nRF905
	if (nrf905->init(NRF905_XTAL_FREQUENCY, NRF905_CLKOUT_FREQUENCY, false) == false)
		Log.printf("nRF905: config failed\n");
	else
		Log.printf("nRF905: config ok\n");
	nrf905->setModeIdle();

	// Setup EEPROM
	EEPROM.begin(NVRAM_SIZE);

	// Try to connect to WiFi network
	WiFi.mode(WIFI_OFF);
	WiFi.softAPdisconnect(true);

	configured = readNVRAM();
	if (configured == true) {
		// Connect to WiFi network
		WiFi.mode(WIFI_STA);
		WiFi.begin(config.wifi_ssid, config.wifi_password);
		board->set_hostname(config.wifi_hostname);

		Log.printf("WiFi: Connecting to %s", config.wifi_ssid);
		wifi_connect_retries = 0;
		while ((WiFi.status() != WL_CONNECTED) && (wifi_connect_retries < MAX_WIFI_CONNECT_RETRIES)) {
			board->setOnBoardLED(!board->getOnBoardLED());	// Toggle onboard LED
			delay(500);
			Log.printf(".");
			wifi_connect_retries++;
		}
		if (wifi_connect_retries >= MAX_WIFI_CONNECT_RETRIES) {
			Log.printf(" failed\n");
		} else {
			Log.printf(" connected\n");
		}
	}

	if (WiFi.status() != WL_CONNECTED) {
		board->setOnBoardLED(true);	// Turn on on-board LED to signal WiFi AP-mode
		Log.printf("Switching to AP mode\n");
		WiFi.mode(WIFI_OFF);
		WiFi.softAPdisconnect(true);
		delay(1000);
		WiFi.mode(WIFI_AP);
//		if(!WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0))) {
//			Log.printf("SoftAP config failed\n");
//		}
		Log.printf(WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASSWORD) ? "WiFi SoftAP: setup done\n" : "WiFi SoftAP: setup failed\n");
		delay(200);
		dnsServer.start(53, "*", IPAddress(192, 168, 4, 1));
		Log.printf("WiFi SoftAP: IP address: ");
		Log.println(WiFi.softAPIP());

		/* Set default values for NVRAM */
		if (checkNVRAMIsValidData() == false) {
			loadNVRAMDefaults();
		}
		strlcpy(config.http_username, "", sizeof(config.http_username));
		strlcpy(config.http_password, "", sizeof(config.http_password));

		server.begin();
		htmlAddHandlers();
		htmlConfigWizardAddHandlers();
		javascriptAddHandlers();
		stylesheetAddHandlers();
		iconsAddHandlers();
		startTime = millis();

		// TODO why can I receive data while the isrRxHandler isn't initialized?!?!

		while ((millis() - startTime) < MAX_WIFI_AP_ONLINE_TIME) {	// Shut down WiFi AP after 10 minutes
			dnsServer.processNextRequest();
			server.handleClient();
			delay(10);
		}
		WiFi.mode(WIFI_OFF);
		nrf905->setModePowerDown();
		Log.printf("WiFi SoftAP: switched off due to inactivity.\n");
		if (configured == true) {
			/* The WiFi network was temporarily unavailable (e.g. router still booting after a power cut): try again */
			Log.printf("WiFi: restarting to reconnect to %s\n", config.wifi_ssid);
			board->reset();
		}
//		esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_OFF);
//		while(1)
//			esp_deep_sleep(5000000);
		while(1)
			board->deepSleep(0);
	}

	board->setOnBoardLED(false);	// Turn off on-board LED to signal WiFi client-mode
	WiFi.setAutoReconnect(true);
	Log.println("WiFi: IP address: " + WiFi.localIP().toString());
#if NRF905API_IPV6 == 1
	Log.printf("WiFi: IP6 address: ");
	if (board->enable_IPv6() == true)
		Log.println(board->get_localIPv6());
	else
		Log.printf("n/a\n");
#endif

#if NRF905API_MDNS == 1
	Log.printf("mDNS: ");
	if (MDNS.begin(config.wifi_hostname)) {
#if NRF905API_HTTPS == 1
		MDNS.addService("https", "tcp", DEFAULT_HTTPS_PORT);
#else
		MDNS.addService("http", "tcp", DEFAULT_HTTP_PORT);
#endif
		Log.printf("started\n");
	} else {
		Log.printf("failed\n");
	}
#endif

#if NRF905API_NTP == 1
	Log.printf("NTP client: ");
	timeClient.begin();
	timeClient.setPoolServerName(config.ntp_server);
	timeClient.setTimeOffset(config.ntp_offset);
	timeClient.setUpdateInterval(config.ntp_interval);
	timeClient.forceUpdate();
	Log.printf("started\n");
#endif

#if NRF905API_OTA == 1
	Log.printf("ota: ");
	ArduinoOTA.setPort(config.ota_port);
	ArduinoOTA.setHostname(config.wifi_hostname);
	ArduinoOTA.setPasswordHash(config.ota_password);
	ArduinoOTA.begin();
	Log.printf("started\n");
#endif

#if NRF905API_HTTPS == 1
	// Set the certificates from PMEM (if using DRAM remove the _P from the call)
	server.getServer().setRSACert(new BearSSL::X509List(serverCert), new BearSSL::PrivateKey(serverKey));
//	server.getServer().setServerKeyAndCert_P(rsakey, sizeof(rsakey), x509, sizeof(x509));
#endif

	// Start the HTTP server
	Log.printf("http: ");
	server.onNotFound(json_sendNotFound);
	htmlAddHandlers();
	htmlConfigWizardAddHandlers();
	javascriptAddHandlers();
	stylesheetAddHandlers();
	apiv1_AddHandlers();
	apiv2_AddHandlers();
	apitest_AddHandlers();
	iconsAddHandlers();
	server.begin();
	Log.printf("started\n");

#if NRF905API_SSDP == 1
	Log.printf("SSDP: ");

	server.on(SSDP_DESCRIPTION_URL,			HTTP_GET, []() {SSDP.schema(server.client());	});

	SSDP.setSchemaURL(SSDP_SCHEMA_URL);
#if NRF905API_HTTPS == 1
	SSDP.setHTTPPort(DEFAULT_HTTPS_PORT);
#else
	SSDP.setHTTPPort(DEFAULT_HTTP_PORT);
#endif
	SSDP.setName(firmware_title);
	SSDP.setModelName(firmware_title);
	SSDP.setModelNumber(firmware_version);
	SSDP.setModelURL(HTML_CONFIG_URL);
	SSDP.setManufacturer(SSDP_MANUFACTURER);
	SSDP.setManufacturerURL(SSDP_MANUFACTURER_URL);
	SSDP.setSerialNumber(String(board->get_cpu_id(), HEX));
	SSDP.setURL(HTML_CONFIG_URL);
	SSDP.begin();
	Log.printf("started\n");
#endif

	rxnum = 0;
	rx_buffer_overflow = false;
	Log.printf("nRF905: switching to receive mode\n");
	Log.printf("mode=%i", nrf905->getMode());
	nrf905->setModeReceive();
	Log.printf("mode=%i", nrf905->getMode());
	Log.printf("Setup done\n");
}



/*
    Main loop
*/

void loop() {
	/* Read any frame received by the nRF905 */
	serviceRx();

	/* Handle incoming HTTP(S) requests */
	server.handleClient();

	/* Restart if the WiFi connection doesn't come back by itself */
	if (WiFi.status() == WL_CONNECTED) {
		wifiDisconnectedSince = 0;
	} else if (wifiDisconnectedSince == 0) {
		wifiDisconnectedSince = millis();
		Log.printf("WiFi: connection lost\n");
	} else if ((millis() - wifiDisconnectedSince) > MAX_WIFI_DISCONNECTED_TIME) {
		Log.printf("WiFi: connection lost for too long, restarting\n");
		board->reset();
	}

	/* Log memory use now and then, to spot leaks */
	if ((millis() - lastHeapLog) > LOG_HEAP_INTERVAL) {
		lastHeapLog = millis();
		Log.printf("Memory: free=%u largest block=%u\n", board->getFreeHeap(), board->getHeapMaxFreeBlockSize());
	}

	/* Handle mDNS */
#if NRF905API_MDNS == 1 && defined(ARDUINO_ARCH_ESP8266)
	MDNS.update();  // Handle mDNS updates (the ESP32 handles mDNS in the background)
#endif

	/* Handle NTP */
#if NRF905API_NTP == 1
	timeClient.update();
#endif

	/* Handle OTA updates */
#if NRF905API_OTA == 1
	ArduinoOTA.handle();  // Handle OTA requests
#endif

	/* Handle onboard LED Carrier Detect timer */
	nrf905->update();
}

/*
    Read a received frame from the nRF905, if one is waiting.
    The nRF905 keeps DR high until its payload has been read, so polling DR doesn't lose frames.
    This runs from the main loop instead of an interrupt: SPI and Serial calls inside an interrupt
    routine crash the ESP after a few hours (watchdog / exception).
*/
void serviceRx(void) {
	if ((nrf905->getMode() != Receive) || (board->readPin(PIN_DR) != HIGH))
		return;

#if PIN_CD == -1
	board->setOnBoardLED(true);			// Turn on on-board LED to signal received data
	nrf905->startCDLED = millis();			// Set timer
#endif

	if (rxnum < rxbuffersize) {
		nrf905->readRxPayload(rxbuffer[rxnum++]);
		Log.printf("Data received\n");
	} else {
		nrf905->readRxPayload(rxbuffer_overflow);	// Read anyway so the nRF905 can receive the next frame
		if (rx_buffer_overflow == false)
			Log.printf("Data received - not stored due to buffer overflow!\n");
		rx_buffer_overflow = true;
	}
}

/* Wait for the given number of milliseconds while reading received frames */
void waitForRx(const unsigned long ms) {
	unsigned long	start = millis();

	do {
		serviceRx();
		delay(1);
	} while ((millis() - start) < ms);
}

/* Discard all buffered frames */
void clearRx(void) {
	rxnum = 0;
	rx_buffer_overflow = false;
}
