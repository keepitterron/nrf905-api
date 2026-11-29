#include "html.h"
#include "../../log.h"						// Log.*
#include "logs.h"						// HTML_LOGS_PAGE
#include "control.h"					// HTML_CONTROL_PAGE
#include "configwizard.h"					// HTML_CONFIG_LANGUAGE_URL
#include "icons.h"
#include "../../config.h"
#include "../../fan.h"						// Fan class, profile_buva, profile_zehnder, profile_default, network_link_id
#include "../../nvram.h"					// NVRAMBuffer
#include "../../utils.h"					// uint8ToString(), uint32ToString(), wifiEncryptionType()
#include "../language/language.h"				// MSG_EN_*
#include "../hardware/nrf905.h"				// nrf905->*

extern Board * board;						// board->*: Defined in nRF905API.ino
extern NVRAMBuffer			config;		// config.*: Defined in nRF905API.ino
extern Fan *				fan;			// fan->*: Defined in nRF905API.ino

void htmlAddHandlers(void) {
	server.on(FPSTR(HTML_ROOT_URL)		, htmlRoot);
	server.on(FPSTR(HTML_FAN_URL)		, htmlFan);
	server.on(FPSTR(HTML_LOGS_URL)		, htmlLogs);
}

/*
   Handler for root: the fan control page when connected to WiFi, the configuration wizard in access point mode
*/
void htmlRoot(void) {
	if (WiFi.getMode() == WIFI_STA)
		server.sendHeader(FPSTR(HTTP_HEADER_LOCATION), FPSTR(HTML_FAN_URL));
	else
		server.sendHeader(FPSTR(HTTP_HEADER_LOCATION), FPSTR(HTML_CONFIG_LANGUAGE_URL));
	server.sendHeader(FPSTR(HTTP_HEADER_CACHE_CONTROL), FPSTR(HTTP_HEADER_NO_CACHE));
	server.send(HTTP_CODE_SEE_OTHER);
}

/* Handler for the fan control page */
void htmlFan(void) {
	if ((strlen(config.http_username) != 0) && (strlen(config.http_password) != 0)) {
		if (!server.authenticate(config.http_username, config.http_password)) {
			return server.requestAuthentication(DIGEST_AUTH, HTTP_HTML_AUTH_REALM, HTTP_HTML_AUTH_FAILED);
		}
	}

	server.sendHeader(FPSTR(HTTP_HEADER_CACHE_CONTROL), FPSTR(HTTP_HEADER_NO_CACHE));
	server.send_P(HTTP_CODE_OK, HTTP_HTML_RESPONSE, HTML_CONTROL_PAGE);
}

/* Handler for the device log page */
void htmlLogs(void) {
	if ((strlen(config.http_username) != 0) && (strlen(config.http_password) != 0)) {
		if (!server.authenticate(config.http_username, config.http_password)) {
			return server.requestAuthentication(DIGEST_AUTH, HTTP_HTML_AUTH_REALM, HTTP_HTML_AUTH_FAILED);
		}
	}

	server.sendHeader(FPSTR(HTTP_HEADER_CACHE_CONTROL), FPSTR(HTTP_HEADER_NO_CACHE));
	server.send_P(HTTP_CODE_OK, HTTP_HTML_RESPONSE, HTML_LOGS_PAGE);
}

void htmlHeader(void) {
	Log.println("http: " + server.uri());

	server.setContentLength(CONTENT_LENGTH_UNKNOWN);	// Start chunked HTTP transfer
	server.send(HTTP_CODE_OK, HTTP_HTML_RESPONSE, "");
	server.sendContent(FPSTR(HTML_HEADER1));
	server.sendContent(SELECTED_LANGUAGE);
	server.sendContent(FPSTR(HTML_HEADER2));
	server.sendContent(MSG_EN_TITLE);
	server.sendContent(FPSTR(HTML_HEADER3));
}

void htmlFooter(void) {
	server.sendContent_P(HTML_FOOTER);
	server.sendContent("");				// Finish chunked HTTP transfer
}

