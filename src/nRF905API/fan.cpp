#include <cstdint>						// uint8_t, uint16_t, uint32_t
#include "log.h"						// Log.*
#include "board.h"						// board->*
#include "fan.h"
#include "nvram.h"						// NVRAMBuffer
#include "utils.h"			
#include "nRF905API.h"						// rxbuffer, rxnum, config.*
#include "src/language/language.h"				// MSG_JSON_*
#include "src/hardware/nrf905.h"				// nrf905->

extern Board * board;						// board->*: Defined in nRF905API.ino
extern NVRAMBuffer			config;		// config: Defined in nRF905API.ino
extern size_t				rxnum;			// rxnum: Defined in nRF905API.ino
extern unsigned long			startTime;		// startTimeL Defined in nRF905API.ino
extern uint8_t				rxbuffer[][NRF905_MAX_FRAMESIZE];

/* Constructor for Fan class */
Fan::Fan(void) {
	size_t		i;

	/* Reset all known devices to 0x00 (not set/broadcast) */
	for (i = 0; i < sizeof(this->known_devices); i++) {
		known_devices[i] = FAN_TYPE_BROADCAST;
	}
}

/* Deconstructor for Fan class */
Fan::~Fan(void) {
}

size_t Fan::discover(const uint8_t device_id, const uint32_t timeout) {
	uint8_t	frametype,
			device_type = FAN_TYPE_REMOTE_CONTROL,
			rx_type,
			tx_type = 0x00,
			rx_id,
			tx_id = 0x00;
	uint32_t	network_id = 0x00000000;
	size_t		i,
			result;

	uint8_t payload[FAN_FRAMESIZE] = {0x04, 0x00, device_type, device_id, FAN_TTL, FAN_NETWORK_JOIN_ACK, 0x04, 0xa5, 0x5a, 0x5a, 0xa5, 0x00, 0x00, 0x00, 0x00, 0x00};

	Log.println("Debug: My ID is 0x"+(String(device_id, HEX))+". Searching...");

	/* Set transmit and receive network address to Link address */
	nrf905->setModeIdle();		// Set the nRF905 to idle mode
	nrf905->setRxAddress(network_link_id);
	nrf905->setTxAddress(network_link_id);
	nrf905->writeTxAddress();
	nrf905->encodeConfigRegisters();
	nrf905->writeConfigRegisters();

	clearRx();						// Discard frames received before this command
	result = FAN_ERROR_NOT_FOUND;
	this->loadFrame(payload);
	if (this->transmitData(FAN_TX_RETRIES) == FAN_RESULT_SUCCESS) {
		for (i = 0; i < rxnum; i++) {			// Process all received replies
			rx_type = rxbuffer[i][0x00];
			rx_id = rxbuffer[i][0x01];
			tx_type = rxbuffer[i][0x02];
			tx_id = rxbuffer[i][0x03];
			frametype = rxbuffer[i][0x05];	// TODO: use a struct for rxbuffer, and do something like rxbuffer.frametype ?
			switch (frametype) {
				case FAN_NETWORK_JOIN_OPEN :	// Received linking request from main unit
					if (result != FAN_RESULT_SUCCESS) {
						for (int t=0; t < 16; t++) {
							Log.printf("%02X:", rxbuffer[i][t]);
						}

						network_id = (rxbuffer[i][0x07] | (rxbuffer[i][0x08] << 8) | (rxbuffer[i][0x09] << 16) | (rxbuffer[i][0x0A] << 24));
						result = FAN_RESULT_SUCCESS;
					}
					break;

				default :
					Log.println("Debug: Received unknown frame type 0x"+(String(frametype, HEX))+" from ID 0x"+(String(tx_id, HEX))+" on network 0x"+(String(network_id, HEX)));
					break;
			}
		}
	} else {
		result = FAN_ERROR_CONFIG_FAILED;
	}

	/* Found a main unit, so send a join request */
	if (result == FAN_RESULT_SUCCESS) {
		Log.printf("discover: Found unit type 0x%02X with ID 0x%02X on network 0x%08X\n", tx_type, tx_id, network_id);
		payload[0x00] = FAN_TYPE_MAIN_UNIT;			// Set type to main unit
		payload[0x01] = tx_id;					// Set ID to the ID of the main unit
		payload[0x05] = FAN_NETWORK_JOIN_REQUEST;		// Request to connect to network
		payload[0x07] = (network_id & 0x000000FF);		// Request to connect to the received network ID
		payload[0x08] = (network_id & 0x0000FF00) >> 8;
		payload[0x09] = (network_id & 0x00FF0000) >> 16;
		payload[0x0A] = (network_id & 0xFF000000) >> 24;
		nrf905->setRxAddress(network_id);
		nrf905->setTxAddress(network_id);
		nrf905->writeTxAddress();
		nrf905->encodeConfigRegisters();
		nrf905->writeConfigRegisters();
		this->loadFrame(payload);
		for (int t=0; t < 16; t++) {
			Log.printf("%02X:", payload[t]);
		}
		clearRx();						// Discard frames received before this command
		result = FAN_REPLY_TIMEOUT;
		if (this->transmitData(FAN_TX_RETRIES) == FAN_RESULT_SUCCESS) {
			config.fan_main_unit_type = tx_type;
			config.fan_main_unit_id = tx_id;
			config.nrf905_tx_address = network_id;
			for (i = 0; i < rxnum; i++) {			// Process all received replies
				rx_type = rxbuffer[i][0x00];
				rx_id = rxbuffer[i][0x01];
				tx_type = rxbuffer[i][0x02];
				tx_id = rxbuffer[i][0x03];
				frametype = rxbuffer[i][0x05];	// TODO: use a struct for rxbuffer, and do something like rxbuffer.frametype ?
				switch (frametype) {
					case FAN_FRAME_0B :	// Main unit link was succesful (acknowledge)
					case FAN_FRAME_04 :	// Main unit link was succesful (acknowledge) BETA TESTING for ComfoAir E300 RF
						if ((rx_type == device_type) && (rx_id == device_id) && (tx_type == config.fan_main_unit_type) && (tx_id == config.fan_main_unit_id)) {
							if (result != FAN_RESULT_SUCCESS) {
								Log.println("Debug: Link successful to unit with ID 0x"+(String(tx_id, HEX))+" on network 0x"+(String(network_id, HEX)));
								result = FAN_RESULT_SUCCESS;
							}
						} else {
							Log.println("Debug: Received unknown link succes from ID 0x"+(String(tx_id, HEX))+" on network 0x"+(String(network_id, HEX)));
						}
						break;

					default :
						Log.println("Debug: Received unknown frame type 0x"+(String(frametype, HEX))+" from ID 0x"+(String(tx_id, HEX))+" on network 0x"+(String(network_id, HEX)));
						break;
				}
			}
		} else {
			result = FAN_ERROR_CONFIG_FAILED;
		}
	}

	if (result == FAN_RESULT_SUCCESS) {
		/* Send request to join network */
		Log.printf("Debug: sending join request acknowledge 0x0b\n");
		payload[0x05] = FAN_FRAME_0B;	// 0x0B acknowledgee link successful
		payload[0x06] = 0x00;	// No parameters
		payload[0x07] = 0x00;	// Clear rest of payload buffer
		payload[0x08] = 0x00;
		payload[0x09] = 0x00;
		payload[0x0A] = 0x00;
		this->loadFrame(payload);
		if (this->transmitData(FAN_TX_RETRIES) == FAN_RESULT_SUCCESS) {
			for (i = 0; i < rxnum; i++) {			// Process all received replies
				if (rxbuffer[i][0x05] == FAN_TYPE_QUERY_NETWORK) {
					if (result != FAN_RESULT_SUCCESS)
						Log.print("Debug: received network join success 0x0D\n");
					if ((rxbuffer[i][0x00] == tx_type) && (rxbuffer[i][0x01] == tx_id) && (rxbuffer[i][0x02] == tx_type) && (rxbuffer[i][0x03] == tx_id)) {
						if (result != FAN_RESULT_SUCCESS) {
							Log.printf("Debug: 0x0D sanity check: ok\n");
							result = FAN_RESULT_SUCCESS;
						}
					}
				}
			}
		} else {
			result = FAN_ERROR_CONFIG_FAILED;
		}

		/* */
		if (result == FAN_RESULT_SUCCESS) {
			config.fan_network_id = network_id;
			config.fan_main_unit_type = tx_type;
			config.fan_main_unit_id = tx_id;
			nrf905->setRxAddress(network_id);
			nrf905->setTxAddress(network_id);
			nrf905->writeTxAddress();
			nrf905->encodeConfigRegisters();
			nrf905->writeConfigRegisters();
			Log.printf("Debug: join successful\n");
		} else {
			Log.printf("Debug: unable to complete join transaction\n");
		}
	} else {
		Log.printf("Debug: no networks found\n");
	}

	return result;
}

size_t Fan::setSpeed(const uint8_t speed, const uint8_t timer) {
	uint8_t	frametype,
			rx_type,
			rx_id;
	uint8_t	payload[FAN_FRAMESIZE] = {FAN_TYPE_MAIN_UNIT, 0x00, config.fan_my_device_type, config.fan_my_device_id, FAN_TTL, FAN_FRAME_SETSPEED, 0x01, speed, timer, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
	size_t		i,
			result;

	if (timer != 0) {
		payload[0x05] = FAN_FRAME_SETTIMER;
		payload[0x06] = 0x02;
	}

	/* Transmit the payload */
	clearRx();								// Discard frames received before this command
	result = FAN_ERROR_NO_ACKNOWLEDGE;
	this->heard(payload);							// Our own command counts for the timer bookkeeping
	this->loadFrame(payload);
	if (this->transmitData(FAN_TX_RETRIES) == FAN_RESULT_SUCCESS) {
		for (i = 0; i < rxnum; i++) {						// Process all received replies
			rx_type = rxbuffer[i][0x00];
			rx_id = rxbuffer[i][0x01];
			frametype = rxbuffer[i][0x05];					// TODO: use a struct for rxbuffer, and do something like rxbuffer.frametype ?
			switch (frametype) {
				case FAN_FRAME_SETSPEED :				// Retransmit of command by main unit (mesh networking)
//					Log.println((String)"Debug: received 0x02");
					break;

				case FAN_FRAME_SETSPEED_REPLY :			// Retransmision from main unit of reply to command 0x05 from RFZ (mesh networking)
//					Log.println((String)"Debug: received 0x05");
					break;

				case FAN_TYPE_FAN_SETTINGS :			// Reply / info request???
					if ((result != FAN_RESULT_SUCCESS) && (rx_type == config.fan_my_device_type) && (rx_id == config.fan_my_device_id)) {
						payload[0x05] = FAN_FRAME_SETSPEED_REPLY;	// Reply to 0x07
						payload[0x06] = 0x03;				// 3 parameters
						payload[0x07] = 0x54;				// ???
						payload[0x08] = 0x03;				// ???
						payload[0x09] = 0x20;				// ???
						this->loadFrame(payload);
						if (this->transmitData(FAN_TX_RETRIES) == FAN_RESULT_SUCCESS) {
							result = FAN_RESULT_SUCCESS;
						}
					}
					break;

				default :
					break;
			}
		}
	}

	return result;
}

size_t Fan::setVoltage(const uint8_t voltage) {
	uint8_t	frametype,
			rx_type,
			rx_id;
	uint8_t	payload[FAN_FRAMESIZE] = {FAN_TYPE_MAIN_UNIT, 0x00, config.fan_my_device_type, config.fan_my_device_id, FAN_TTL, FAN_FRAME_SETVOLTAGE, 0x01, voltage, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
	size_t		i,
			result;

	/* Transmit the payload */
	clearRx();								// Discard frames received before this command
	result = FAN_ERROR_NO_ACKNOWLEDGE;
	this->loadFrame(payload);
	if (this->transmitData(FAN_TX_RETRIES) == FAN_RESULT_SUCCESS) {
		for (i = 0; i < rxnum; i++) {			// Process all received replies
			rx_type = rxbuffer[i][0x00];
			rx_id = rxbuffer[i][0x01];
			frametype = rxbuffer[i][0x05];		// TODO: use a struct for rxbuffer, and do something like rxbuffer.frametype ?
			switch (frametype) {
				case FAN_FRAME_SETVOLTAGE :		// 0x01: Retransmit of command by main unit (mesh networking)
//					Log.println((String)"Debug: received 0x01");
					break;

				case FAN_TYPE_FAN_SETTINGS :			// 0x07: Reply / info request??? TODO replace 0xFF with correct value
					if ((result != FAN_RESULT_SUCCESS) && (rx_type == config.fan_my_device_type) && (rx_id == config.fan_my_device_id)) {
						payload[0x05] = FAN_FRAME_SETVOLTAGE_REPLY;	// Reply to 0x07
						payload[0x06] = 0x03;				// 3 parameters
						payload[0x07] = 0x76;				// ???
						payload[0x08] = voltage;			// ???
						payload[0x09] = 0x28;				// ???
						this->loadFrame(payload);
						if (this->transmitData(FAN_TX_RETRIES) == FAN_RESULT_SUCCESS) {
							result = FAN_RESULT_SUCCESS;
						}
					}
					break;

				case FAN_FRAME_SETVOLTAGE_REPLY :				// 0x1D: Retransmision from main unit of reply to command 0x1D from RFZ (mesh networking)
//					Log.println((String)"Debug: received 0x1D");
					break;

				default :
					break;
			}
		}
	}

	return result;
}

/* Ask a fan for its settings. reply gets the whole settings frame (FAN_FRAMESIZE bytes) */
size_t Fan::queryDevice(const uint8_t id, uint8_t *speed, uint8_t *voltage, uint8_t *timer, uint8_t *reply) {
	uint8_t	frametype,
			rx_type,
			rx_id,
			tx_id;
	uint8_t	payload[FAN_FRAMESIZE] = {FAN_TYPE_MAIN_UNIT, id, config.fan_my_device_type, config.fan_my_device_id, FAN_TTL, FAN_TYPE_QUERY_NETWORK, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
	size_t		i,
			result;

	/* Transmit the payload */
	clearRx();								// Discard frames received before this command
	result = FAN_ERROR_NO_ACKNOWLEDGE;
	this->loadFrame(payload);
	if (this->transmitData(FAN_STATUS_RETRIES) == FAN_RESULT_SUCCESS) {
		for (i = 0; i < rxnum; i++) {			// Process all received replies
			rx_type = rxbuffer[i][0x00];
			rx_id = rxbuffer[i][0x01];
			tx_id = rxbuffer[i][0x03];
			frametype = rxbuffer[i][0x05];		// TODO: use a struct for rxbuffer, and do something like rxbuffer.frametype ?
			switch (frametype) {
				case FAN_TYPE_FAN_SETTINGS :			// 0x07: Reply / info request??? TODO replace 0xFF with correct value
					if ((result != FAN_RESULT_SUCCESS) && (rx_type == config.fan_my_device_type) && (rx_id == config.fan_my_device_id) && (tx_id == id)) {
						*speed = rxbuffer[i][0x07];
						*voltage = rxbuffer[i][0x08];
						*timer = rxbuffer[i][0x09];
						memcpy(reply, rxbuffer[i], FAN_FRAMESIZE);
						result = FAN_RESULT_SUCCESS;
					}
					break;

				case FAN_TYPE_QUERY_NETWORK :		// 0x0D: Retransmit of our query by main unit (mesh networking)
				case FAN_TYPE_QUERY_DEVICE :		// 0x10: Retransmit of command by main unit (mesh networking)
					break;

				default :
					break;
			}
		}
	}

	return result;
}

/*
   Called for every frame on the fan's network. The fan answers each speed command and status query with its
   settings, whoever asked, so listening in keeps the last known settings current without asking the fan.
*/
void Fan::heard(const uint8_t *frame) {
	if ((frame[0x02] == config.fan_main_unit_type) && (frame[0x03] == config.fan_main_unit_id) && (frame[0x05] == FAN_TYPE_FAN_SETTINGS)) {
		memcpy(this->_settings, frame, FAN_FRAMESIZE);
		this->_settings_valid = true;
		this->_settings_time = millis();
		if (this->_timer_running && ((millis() - this->_timer_start) >= this->_timer_length))
			this->_timer_running = false;
	} else if (frame[0x00] == FAN_TYPE_MAIN_UNIT) {
		if (frame[0x05] == FAN_FRAME_SETTIMER) {		// The fan changes speed by itself when the timer ends
			this->_timer_running = true;
			this->_timer_start = millis();
			this->_timer_length = (unsigned long) frame[0x08] * 60000UL;
		} else if (frame[0x05] == FAN_FRAME_SETSPEED) {
			this->_timer_running = false;
		}
	}
}

/*
   The fan's last settings frame and its age in milliseconds.
   Returns false when there is none, it's too old, or a timer has ended since: time to ask the fan.
*/
bool Fan::lastSettings(uint8_t *reply, unsigned long *age) {
	if (!this->_settings_valid)
		return false;

	if (this->_timer_running && ((millis() - this->_timer_start) >= this->_timer_length)) {
		this->_timer_running = false;
		this->_settings_valid = false;
		return false;
	}

	*age = millis() - this->_settings_time;
	if (*age >= (((this->_settings[0x09] & 0x01) == 0x01) ? FAN_SETTINGS_MAX_AGE_TIMER : FAN_SETTINGS_MAX_AGE))
		return false;

	memcpy(reply, this->_settings, FAN_FRAMESIZE);
	return true;
}

uint8_t Fan::createDeviceID(void) {
	return random(1, 254);		// Generate random device_id; don't use 0x00 and 0xFF
	// TODO: there's a 1 in 255 chance that the generated ID matches the ID of the main unit. Decide how to deal with this (some sort of ping discovery?)
}

void Fan::loadFrame(const uint8_t *payload) {
	memcpy(this->_tx_frame, payload, FAN_FRAMESIZE);
	nrf905->writeTxPayload(payload);
}

size_t Fan::transmitData(size_t retries) {
	size_t		attempts = 0,
			result,
			rxnum_before,
			rxnum_inbetween;

	fanLogFrame("TX", this->_tx_frame, 0);

	do {
		attempts++;
		/* Transmit the payload */
		if (nrf905->startTx(FAN_TX_FRAMES, Receive) == true) {
			/* Wait for replies until it has been quiet for FAN_REPLY_TIMEOUT */
			rxnum_before = rxnum;
			result = FAN_ERROR_NO_REPLY;
			do {
				rxnum_inbetween = rxnum;
				waitForRx(FAN_REPLY_TIMEOUT);
			} while (rxnum_inbetween != rxnum);

			if (rxnum != rxnum_before) {
				result = FAN_RESULT_SUCCESS;
			}
		} else {
			result = FAN_ERROR_TX_FAILED;
		}
	} while ((result != FAN_RESULT_SUCCESS) && (attempts < retries));
	this->attempts = attempts;

	if (result != FAN_RESULT_SUCCESS)
		Log.printf("   no reply after %u tries\n", (unsigned) attempts);
	else if (attempts > 1)
		Log.printf("   reply after %u tries\n", (unsigned) attempts);

	return result;
}

static const char * fanCommandName(const uint8_t command) {
	switch (command) {
		case FAN_FRAME_SETVOLTAGE :		return "set voltage";
		case FAN_FRAME_SETSPEED :		return "set speed";
		case FAN_FRAME_SETTIMER :		return "set speed with timer";
		case FAN_NETWORK_JOIN_REQUEST :	return "join request";
		case FAN_FRAME_SETSPEED_REPLY :	return "speed ack";
		case FAN_NETWORK_JOIN_OPEN :		return "join open";
		case FAN_TYPE_FAN_SETTINGS :		return "fan settings";
		case FAN_FRAME_0B :			return "join ack";
		case FAN_NETWORK_JOIN_ACK :		return "join ack";
		case FAN_TYPE_QUERY_NETWORK :		return "status query";
		case FAN_TYPE_QUERY_DEVICE :		return "device query";
		case FAN_FRAME_SETVOLTAGE_REPLY :	return "voltage ack";
		default :				return "unknown";
	}
}

static const char * fanSpeedName(const uint8_t speed) {
	switch (speed) {
		case FAN_SPEED_AUTO :	return "auto";
		case FAN_SPEED_LOW :	return "low";
		case FAN_SPEED_MEDIUM :	return "medium";
		case FAN_SPEED_HIGH :	return "high";
		case FAN_SPEED_MAX :	return "max";
		default :		return "?";
	}
}

/*
   Log a radio frame on one line: direction, sender > receiver (type:id), command, decoded values, raw parameters
   e.g. "RX 01:7B > 03:CA 07 fan settings: low, 30% [01 1E 02 06] (x9)"
*/
void fanLogFrame(const char *direction, const uint8_t *frame, size_t repeats) {
	char	line[112];
	size_t	n,
		i,
		params = (frame[6] > 9) ? 9 : frame[6];

	n = snprintf(line, sizeof(line), "%s %02X:%02X > %02X:%02X %02X %s", direction, frame[2], frame[3], frame[0], frame[1], frame[5], fanCommandName(frame[5]));
	switch (frame[5]) {
		case FAN_FRAME_SETSPEED :
			n += snprintf(&line[n], sizeof(line) - n, ": %s", fanSpeedName(frame[7]));
			break;
		case FAN_FRAME_SETTIMER :
			n += snprintf(&line[n], sizeof(line) - n, ": %s for %u min", fanSpeedName(frame[7]), frame[8]);
			break;
		case FAN_TYPE_FAN_SETTINGS :
			n += snprintf(&line[n], sizeof(line) - n, ": %s, %u%%", fanSpeedName(frame[7]), frame[8]);
			break;
		case FAN_FRAME_SETVOLTAGE :
			n += snprintf(&line[n], sizeof(line) - n, ": %u%%", frame[7]);
			break;
	}
	if (params != 0) {
		n += snprintf(&line[n], sizeof(line) - n, " [");
		for (i = 0; i < params; i++)
			n += snprintf(&line[n], sizeof(line) - n, (i == 0) ? "%02X" : " %02X", frame[7 + i]);
		n += snprintf(&line[n], sizeof(line) - n, "]");
	}
	if (repeats > 1)
		snprintf(&line[n], sizeof(line) - n, " (x%u)", (unsigned) repeats);
	Log.printf("%s\n", line);
}

