#pragma once
#include <Arduino.h>
#include "BatteryCore.h"

namespace power {

enum class Event : uint8_t { None, Click, Hold, Empty };

void latch();
void begin(float dischargeMa, float chargeMa);
Event poll();
bool pending();
bool usbHost();
const player::BatteryModel &battery();
bool takeLearned();
[[noreturn]] void off();
[[noreturn]] void sleep();
bool sleptTooLong();

}
