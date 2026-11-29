#include "html.h"					// HTTP_CODE_OK, HTTP_HEADER_CACHE_*
#include "stylesheet.h"				// HTML_STYLESHEET_URL
#include "../../board.h"				// server.*


void stylesheetAddHandlers(void) {
	server.on(FPSTR(HTML_STYLESHEET_URL)	, html_styleSheet);
}

void html_styleSheet(void) {
	server.sendHeader(FPSTR(HTTP_HEADER_CACHE_CONTROL), FPSTR(HTTP_HEADER_CACHE_STATIC));
	server.send_P(HTTP_CODE_OK, HTTP_CSS_RESPONSE, STYLESHEET);
}
