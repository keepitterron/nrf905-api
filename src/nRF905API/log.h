/*
  Device log: everything printed through Log goes to the serial port and into a ring buffer that the web UI can read.
  The buffer lives in RTC memory, which survives crashes, watchdog resets and restarts (not power loss), so the
  lines written just before a crash can still be read after the reboot.
*/

#ifndef __LOG_H__
#define __LOG_H__

#include <Arduino.h>

#define LOG_BUFFER_SIZE		7168				// Bytes of log kept in memory (fills most of the 8 KB RTC slow memory)
#define LOG_HEAP_INTERVAL	1800000				// Log memory usage every 30 minutes
#define LOG_VALID_TIME		1700000000			// Clock is set once it's past November 2023

class Logger : public Print {
	public:
		void		begin(void);
		size_t		write(uint8_t c) override;
		size_t		write(const uint8_t *buffer, size_t size) override;
		using Print::write;

		void		sendCurrent(void (*send)(const char *text, size_t length));	// Send the current log, oldest line first
		void		sendPrevious(void (*send)(const char *text, size_t length));	// Send the log from before the last reset
		const char *	resetCause(void);						// Why the device last restarted

	private:
		bool		_at_line_start = true;
		void		store(char c);
};

extern Logger Log;

#endif
