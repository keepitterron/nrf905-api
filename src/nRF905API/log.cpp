#include "log.h"

#include <esp_system.h>					// esp_reset_reason()
#include <esp_attr.h>					// RTC_NOINIT_ATTR
#include <time.h>					// time(), localtime_r(), strftime()

#define LOG_MAGIC	0x4C4F4732				// "LOG2": marks the persistent buffer as valid (change when LogBuffer changes)

typedef struct {
	uint32_t	magic;
	uint32_t	head;					// Where the next character goes
	uint32_t	length;					// Number of valid characters
	char		data[LOG_BUFFER_SIZE];
} LogBuffer;

RTC_NOINIT_ATTR static LogBuffer	current;		// RTC memory: kept through crashes and restarts
static char			previous[LOG_BUFFER_SIZE];
static size_t			previous_length = 0;

Logger Log;

void Logger::begin(void) {
	size_t	start, first;

	/* Keep the log from before this restart, if the buffer survived it */
	if (esp_reset_reason() == ESP_RST_POWERON)
		current.magic = 0;				// RTC memory holds random data after power on
	if ((current.magic == LOG_MAGIC) && (current.head < LOG_BUFFER_SIZE) && (current.length <= LOG_BUFFER_SIZE)) {
		start = (current.head + LOG_BUFFER_SIZE - current.length) % LOG_BUFFER_SIZE;
		first = min((size_t) current.length, (size_t) (LOG_BUFFER_SIZE - start));
		memcpy(previous, &current.data[start], first);
		memcpy(&previous[first], current.data, current.length - first);
		previous_length = current.length;
	}

	current.magic = LOG_MAGIC;
	current.head = 0;
	current.length = 0;
	this->_at_line_start = true;
}

void Logger::store(char c) {
	char		stamp[32];
	size_t		i, n;
	time_t		now;
	struct tm	local;

	if (this->_at_line_start) {
		this->_at_line_start = false;
		now = time(nullptr);
		if (now > LOG_VALID_TIME) {				// Clock is set: local date and time
			localtime_r(&now, &local);
			n = strftime(stamp, sizeof(stamp), "[%Y-%m-%d %H:%M:%S] ", &local);
		} else {						// Not yet: seconds since boot
			n = snprintf(stamp, sizeof(stamp), "[%lu.%03lu] ", millis() / 1000, millis() % 1000);
		}
		for (i = 0; i < n; i++)
			this->store(stamp[i]);
	}

	current.data[current.head] = c;
	current.head = (current.head + 1) % LOG_BUFFER_SIZE;
	if (current.length < LOG_BUFFER_SIZE)
		current.length++;

	if (c == '\n')
		this->_at_line_start = true;
}

size_t Logger::write(uint8_t c) {
	if (c != '\r')
		this->store(c);
	return Serial.write(c);
}

size_t Logger::write(const uint8_t *buffer, size_t size) {
	size_t	i;

	for (i = 0; i < size; i++) {
		if (buffer[i] != '\r')
			this->store(buffer[i]);
	}
	return Serial.write(buffer, size);
}

void Logger::sendCurrent(void (*send)(const char *text, size_t length)) {
	size_t	start = (current.head + LOG_BUFFER_SIZE - current.length) % LOG_BUFFER_SIZE,
		first = min((size_t) current.length, (size_t) (LOG_BUFFER_SIZE - start));

	send(&current.data[start], first);
	send(current.data, current.length - first);
}

void Logger::sendPrevious(void (*send)(const char *text, size_t length)) {
	send(previous, previous_length);
}

const char * Logger::resetCause(void) {
	switch (esp_reset_reason()) {
		case ESP_RST_POWERON :	return "power on";
		case ESP_RST_EXT :	return "external reset pin";
		case ESP_RST_SW :	return "software restart";
		case ESP_RST_PANIC :	return "crash (exception or panic)";
		case ESP_RST_INT_WDT :	return "interrupt watchdog";
		case ESP_RST_TASK_WDT :	return "task watchdog";
		case ESP_RST_WDT :	return "other watchdog";
		case ESP_RST_DEEPSLEEP :	return "wake from deep sleep";
		case ESP_RST_BROWNOUT :	return "brownout (supply voltage dropped)";
		case ESP_RST_SDIO :	return "SDIO reset";
		default :		return "unknown";
	}
}
