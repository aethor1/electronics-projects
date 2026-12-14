#pragma once
#include <Arduino.h>
#include <Preferences.h>

namespace update {

void begin(Preferences &prefs);
bool waiting();
void install(Preferences &prefs, void (*progress)(unsigned percent));
void confirm(Preferences &prefs);
String result(Preferences &prefs);

}
