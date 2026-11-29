#ifndef __BOARD_H__
#define __BOARD_H__

#include "config.h"

#if defined(ARDUINO) && defined(ARDUINO_ARCH_ESP32)
#include "src/hardware/esp32.h"
#else
#error This firmware only supports ESP32 boards. Select "ESP32 Dev Module" as the board.
#endif

#endif
