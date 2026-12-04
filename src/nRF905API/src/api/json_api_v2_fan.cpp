#include "../../fan.h"						// Fan class, FAN_FREQUENCY_ZEHNDER, FAN_FREQUENCY_BUVA
#include "../../log.h"						// Log.*
#include "../../utils.h"					// isHex()
#include "../html/html.h"					// HTTP_CODE_*
#include "json_api.h"						// json_sendReply(), HTTP_JSON_RESPONSE
#include "../hardware/nrf905.h"				// nrf905->*
#include "../language/language.h"				// MSG_API_*
#include "../../nRF905API.h"

extern Board * board;						// board->*: Defined in nRF905API.ino
extern NVRAMBuffer			config;		// config.*: Defined in nRF905API.ino
extern Fan *				fan;			// fan->*: Defined in nRF905API.ino
extern uint8_t				rxbuffer[][NRF905_MAX_FRAMESIZE];
extern size_t				rxnum;			// rxnum: Defined in nRF905API.ino
extern bool				rx_buffer_overflow;	// Defined in nRF905API.ino

#define STATUS_LOG_INTERVAL		1800000			// Log an unchanged status poll once every 30 minutes

/* Compare two frames, ignoring TTL (byte 4), which changes on relayed copies */
static bool sameFrame(const uint8_t *a, const uint8_t *b) {
	return ((memcmp(a, b, 4) == 0) && (memcmp(&a[5], &b[5], FAN_FRAMESIZE - 5) == 0));
}


void apiv2_AddHandlers(void) {
#if NRF905API_FAN == 1
	server.on(FPSTR(API_V2_FAN_CONFIG_URL),		HTTP_GET, apiv2_config);
	server.on(FPSTR(API_V2_FAN_LINK_URL),			HTTP_GET, apiv2_discover);
	server.on(FPSTR(API_V2_FAN_SETVOLTAGE_URL),		HTTP_GET, apiv2_setVoltage);
	server.on(FPSTR(API_V2_FAN_SETSPEED_URL),		HTTP_GET, apiv2_setSpeed);
	server.on(FPSTR(API_V2_FAN_STATUS_URL),		HTTP_GET, apiv2_status);
	server.on(FPSTR(API_TEST_FAN_QUERYDEVICE_URL),		HTTP_GET, apiv2_status);
#endif
}

/*
   Handler for the API v2 fan config call
*/
void apiv2_config(void) {
	bool		nvram = true;

	if (!server.authenticate(config.http_username, config.http_password)) {
		return server.requestAuthentication(DIGEST_AUTH, HTTP_HTML_AUTH_REALM, String(FPSTR(HTTP_HTML_AUTH_FAILED)));
	}

	/* Check if model parameter was given */
	if (server.hasArg(MSG_API_MODEL)) {
		if (server.arg(MSG_API_MODEL) == MSG_API_ZEHNDER) {
			nrf905->setFrequency(868400000);
		} else if (server.arg(MSG_API_MODEL) == MSG_API_BUVA) {
			nrf905->setFrequency(868200000);
		} else {
			json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Parameter 'model' is not valid");
			return;
		}		
	}

	/* Check if network parameter was given */
	if (server.hasArg(MSG_API_NETWORK)) {
		/* Check if the network parameter is valid */
		if (!isHex(server.arg(MSG_API_NETWORK).c_str())) {
			json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Parameter 'network' is not valid hex");
			return;
		}
		config.fan_network_id = strtoul(server.arg(MSG_API_NETWORK).c_str(), 0, 16);
		nrf905->setTxAddress(config.fan_network_id);
		nrf905->writeTxAddress();
		nrf905->setRxAddress(config.fan_network_id);
	} else {
		json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Parameter 'network' is missing");
		return;
	}		

	/* Check if the main_unit_id parameter is present */
	if (server.hasArg(MSG_API_MAIN_UNIT_ID)) {
		/* Check if the device_id parameter is valid */
		if (!isHex(server.arg(MSG_API_MAIN_UNIT_ID).c_str())) {
			json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Parameter 'main_unit_id' is not valid hex");
			return;
		}
		config.fan_main_unit_type = FAN_TYPE_MAIN_UNIT;
		config.fan_main_unit_id = strtoul(server.arg("main_unit_id").c_str(), 0, 16);
	} else {
		json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Parameter 'main_unit_id' is missing");
		return;
	}

	/* Check if the device_id parameter is present */
	if (server.hasArg(MSG_API_DEVICE_ID)) {
		/* Check if the device_id parameter is valid */
		if (!isHex(server.arg(MSG_API_DEVICE_ID).c_str())) {
			json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Parameter 'device_id' is not valid hex");
			return;
		}
		config.fan_my_device_type = FAN_TYPE_REMOTE_CONTROL;
		config.fan_my_device_id = strtoul(server.arg(MSG_API_DEVICE_ID).c_str(), 0, 16);
	} else {
		json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Parameter 'device_id' is missing");
		return;
	}

	/* Check if nvram parameter was given */
	if (server.hasArg(MSG_API_NVRAM)) {
		if (server.arg(MSG_API_NVRAM) == MSG_API_TRUE) {
			nvram = true;
		} else if (server.arg(MSG_API_NVRAM) == MSG_API_FALSE) {
			nvram = false;
		} else {
			json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Parameter 'nvram' is not valid");
			return;
		}		
	}

	nrf905->setModeIdle();		// Set the nRF905 to idle mode
	nrf905->setCRC(true);
	nrf905->setCRCbits(16);
	nrf905->setRxReducedPower(false);
	nrf905->setAutoRetransmit(true);
	nrf905->setTxPower(10);
	nrf905->setRxAddressWidth(4);
	nrf905->setTxAddressWidth(4);
	nrf905->setRxPayloadWidth(16);
	nrf905->setTxPayloadWidth(16);
	nrf905->encodeConfigRegisters();
	nrf905->writeConfigRegisters();
	nrf905->setModeReceive();	// Enable Rx mode on the nRF905

	if (nvram == true) {
		writeNVRAM();
		board->CommitNVRAM();
	}

	json_sendHeader(HTTP_CODE_OK, MSG_API_OK, "");
	json_sendRxData();
	json_sendFooter();
}

/*
   Handler for the API v2 link call
*/
void apiv2_discover(void) {
	uint32_t	timeout;
	uint8_t	device_id,
			device_type = FAN_TYPE_REMOTE_CONTROL,
			tx_type = 0x00,
			tx_id = 0x00;

	if (!server.authenticate(config.http_username, config.http_password)) {
		return server.requestAuthentication(DIGEST_AUTH, HTTP_HTML_AUTH_REALM, String(FPSTR(HTTP_HTML_AUTH_FAILED)));
	}

	/* Check if the device_id parameter is present */
	if (server.hasArg(MSG_API_DEVICE_ID)) {
		/* Check if the device_id parameter is valid */
		if (!isHex(server.arg(MSG_API_DEVICE_ID).c_str())) {
			json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Parameter 'device_id' is not valid hex");
			return;
		}
		device_id = strtoul(server.arg(MSG_API_DEVICE_ID).c_str(), 0, 16);
	} else {
		device_id = fan->createDeviceID();		// Create a new device ID
	}

	/* Check if a timeout parameter was given */
	if (server.hasArg(MSG_API_TIMEOUT)) {
		/* Check if the timeout parameter is valid */
		if (!isInt(server.arg(MSG_API_TIMEOUT).c_str())) {
			json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Parameter 'timeout' is not valid integer");
			return;
		}
		timeout = server.arg(MSG_API_TIMEOUT).toInt();
	} else {
		timeout = FAN_JOIN_DEFAULT_TIMEOUT;	// 10 seconds default
	}

	/* Start fan discovery */
	switch (fan->discover(device_id, timeout)) {
		case FAN_RESULT_SUCCESS :
			json_sendHeader(HTTP_CODE_OK, MSG_API_OK, "");
			server.sendContent(",\"network\":\"" + String(config.fan_network_id, HEX) + "\",");
			server.sendContent(",\"remote_device_type\":\"" + String(tx_type, HEX) + "\",");
			server.sendContent(",\"remote_device_id\":\"" + String(tx_id, HEX) + "\",");
			writeNVRAM();
			board->CommitNVRAM();
			break;

		case FAN_ERROR_NOT_FOUND :
			json_sendHeader(HTTP_CODE_OK, MSG_API_FAILED, MSG_API_NO_NETWORKS_FOUND);
			break;

		case FAN_ERROR_NOT_COMPLETED :
			json_sendHeader(HTTP_CODE_OK, MSG_API_FAILED, "Unable to complete join transaction");
			server.sendContent(",\"network\":\"" + String(config.fan_network_id, HEX) + "\",");
			server.sendContent(",\"remote_device_type\":\"" + String(tx_type, HEX) + "\",");
			server.sendContent(",\"remote_device_id\":\"" + String(tx_id, HEX) + "\",");
			break;

		case FAN_ERROR_CONFIG_FAILED :
			json_sendHeader(HTTP_CODE_OK, MSG_API_ERROR, "Failed to write config to nRF905");
			break;

		default :
			json_sendHeader(HTTP_CODE_OK, MSG_API_ERROR, "Unknown error.");
			Log.println("Unknown result from fanDiscover. This should not happen. Please contact the developer.");
			break;
	}
	server.sendContent(",\"my_device_type\":\"" + String(device_type, HEX) + "\",");
	server.sendContent(",\"my_device_id\":\"" + String(device_id, HEX) + "\",");

	config.fan_my_device_type = device_type;
	config.fan_my_device_id = device_id;

	json_sendRxData();
	json_sendFooter();
}

/*
   Handler for the API v2 set voltage call
*/
void apiv2_setVoltage(void) {
	uint8_t	voltage;
	size_t		result;

	if (!server.authenticate(config.http_username, config.http_password)) {
		return server.requestAuthentication(DIGEST_AUTH, HTTP_HTML_AUTH_REALM, String(FPSTR(HTTP_HTML_AUTH_FAILED)));
	}

	/* Check if the voltage parameter is present */
	if (!server.hasArg("voltage")) {
		json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Parameter 'voltage' is missing");
		return;
	} else {
		if (isFloat(server.arg("voltage"))) {
			voltage = (server.arg("voltage").toFloat() * 10);
		} else {
			json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Invalid value for parameter 'voltage'");
			return;
		}
	}

	/* Send the command to the fan unit */
	result = fan->setVoltage(voltage);
	switch (result) {
		case FAN_RESULT_SUCCESS :
			json_sendHeader(HTTP_CODE_OK, MSG_API_OK, "");
			break;

		default :
			json_sendHeader(HTTP_CODE_OK, MSG_API_NO_REPLY, "Command sent but no acknowledge was received");
			break;
	}

	json_sendRxData();
	json_sendFooter();
}

/*
   Handler for the API v2 set speed call
*/
void apiv2_setSpeed(void) {
	uint8_t	speed, timer;
	size_t		result;

	if (!server.authenticate(config.http_username, config.http_password)) {
		return server.requestAuthentication(DIGEST_AUTH, HTTP_HTML_AUTH_REALM, String(FPSTR(HTTP_HTML_AUTH_FAILED)));
	}

	/* Check if the speed parameter is present */
	if (!server.hasArg("speed")) {
		json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Parameter 'speed' is missing");
		return;
	} else {
		if (server.arg("speed") == "low")
			speed = FAN_SPEED_LOW;
		else if (server.arg("speed") == "medium")
			speed = FAN_SPEED_MEDIUM;
		else if (server.arg("speed") == "high")
			speed = FAN_SPEED_HIGH;
		else if (server.arg("speed") == "max")
			speed = FAN_SPEED_MAX;
		else {
			json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Invalid value for parameter 'speed'");
			return;
		}
	}

	/* Check if the timer parameter is present */
	if (server.hasArg(MSG_API_TIMER)) {
		timer = server.arg(MSG_API_TIMER).toInt();
	} else {
		timer = 0;
	}

	/* Send the command to the fan unit */
	result = fan->setSpeed(speed, timer);
	switch (result) {
		case FAN_RESULT_SUCCESS :
			json_sendHeader(HTTP_CODE_OK, MSG_API_OK, "");
			break;

		default :
			json_sendHeader(HTTP_CODE_OK, MSG_API_NO_REPLY, "Command sent but no acknowledge was received");
			break;
	}

	json_sendRxData();
	json_sendFooter();
}

/*
   Handler for the API v2 fan status call: returns a fan device's current settings.
   The linked fan's settings come from the last settings frame it sent, to us or to a remote. The fan is only asked
   when that frame is too old, a timer has ended since, or the call has refresh=true.
   Polls that return what the previous poll returned are left out of the log, so it keeps hours instead of minutes.
*/
void apiv2_status(void) {
	static uint8_t		lastReply[FAN_FRAMESIZE];
	static bool		lastReplyValid = false;
	static unsigned long	lastLogged = 0;
	static unsigned	unloggedPolls = 0;
	char		tempstr[6];
	uint8_t	device_id,
			speed,
			flags,
			voltage,
			reply[FAN_FRAMESIZE];
	size_t		result,
			i,
			params;
	bool		unchanged,
			remembered;
	unsigned long	age = 0;

	if (!server.authenticate(config.http_username, config.http_password)) {
		return server.requestAuthentication(DIGEST_AUTH, HTTP_HTML_AUTH_REALM, String(FPSTR(HTTP_HTML_AUTH_FAILED)));
	}

	/* Check if the device_id parameter is present */
	if (server.hasArg(MSG_API_DEVICE_ID)) {
		/* Check if the device_id parameter is valid */
		if (!isHex(server.arg(MSG_API_DEVICE_ID).c_str())) {
			json_sendReply(HTTP_CODE_OK, MSG_API_ERROR, "Parameter 'device_id' is not valid hex");
			return;
		}
		device_id = strtoul(server.arg(MSG_API_DEVICE_ID).c_str(), 0, 16);
	} else {
		device_id = config.fan_main_unit_id;
	}

	flushRxLog(true);
	Log.hold();

	/* Answer from the fan's last settings frame when it's recent enough, otherwise ask the fan */
	remembered = ((device_id == config.fan_main_unit_id) && (server.arg("refresh") != MSG_API_TRUE) && fan->lastSettings(reply, &age));
	if (remembered) {
		result = FAN_RESULT_SUCCESS;
		speed = reply[0x07];
		voltage = reply[0x08];
		flags = reply[0x09];
		unchanged = true;
	} else {
		result = fan->queryDevice(device_id, &speed, &voltage, &flags, reply);

		/* Nothing new: one try, the same answer as last time, and nothing else heard besides copies of the query and the answer */
		unchanged = ((result == FAN_RESULT_SUCCESS) && (fan->attempts == 1) && lastReplyValid && sameFrame(reply, lastReply)
				&& (rx_buffer_overflow == false) && ((millis() - lastLogged) < STATUS_LOG_INTERVAL));
		for (i = 0; unchanged && (i < rxnum); i++) {
			if (!sameFrame(rxbuffer[i], reply)
					&& !((rxbuffer[i][0x02] == config.fan_my_device_type) && (rxbuffer[i][0x03] == config.fan_my_device_id) && (rxbuffer[i][0x05] == FAN_TYPE_QUERY_NETWORK)))
				unchanged = false;
		}
		lastReplyValid = (result == FAN_RESULT_SUCCESS);
		if (lastReplyValid)
			memcpy(lastReply, reply, FAN_FRAMESIZE);
	}

	switch (result) {
		case FAN_RESULT_SUCCESS : {
			json_sendHeader(HTTP_CODE_OK, MSG_API_OK, "");
			server.sendContent(",\"devices\":{");
			uint8ToString(device_id, tempstr);
			server.sendContent("\"" + String(tempstr) + "\":{");
			server.sendContent("\"type\": \"fan\",");
			server.sendContent("\"id\": \"" + String(tempstr) + "\",");
			sprintf(tempstr, "%.1f", ((float)voltage / 10));
			server.sendContent("\"voltage\": " + String(tempstr) + ",");
			server.sendContent("\"percentage\": " + String(voltage) + ",");
			switch (speed) {
				case FAN_SPEED_AUTO :
					server.sendContent("\"speed\": \"auto\",");
					break;

				case FAN_SPEED_LOW :
					server.sendContent("\"speed\": \"low\",");
					break;

				case FAN_SPEED_MEDIUM :
					server.sendContent("\"speed\": \"medium\",");
					break;

				case FAN_SPEED_HIGH :
					server.sendContent("\"speed\": \"high\",");
					break;

				case FAN_SPEED_MAX :
					server.sendContent("\"speed\": \"max\",");
					break;

				default :
					uint8ToString(speed, tempstr);
					server.sendContent("\"speed\": \"" + String(tempstr) + "\",");
					break;
			}
			server.sendContent("\"timer\": " + String(((flags & 0x01) == 0x01) ? "true" : "false") + ",");
			server.sendContent("\"age\": " + String(age / 1000) + ",");
			server.sendContent("\"raw\": \"");
			params = (reply[0x06] > 9) ? 9 : reply[0x06];
			for (i = 0; i < params; i++) {
				uint8ToString(reply[0x07 + i], tempstr);
				server.sendContent(tempstr);
			}
			server.sendContent("\"}}");
			break;
		}

		default :
			json_sendHeader(HTTP_CODE_OK, MSG_API_NO_REPLY, "Command sent but no acknowledge was received");
			break;
	}

	flushRxLog(true);
	Log.release(!unchanged);
	if (unchanged) {
		unloggedPolls++;
	} else {
		if (unloggedPolls != 0)
			Log.printf("   %u status polls before this one had nothing new\n", unloggedPolls);
		unloggedPolls = 0;
		lastLogged = millis();
	}

	json_sendRxData();
	json_sendFooter();
}
