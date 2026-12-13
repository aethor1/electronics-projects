#include "Power.h"
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <soc/usb_serial_jtag_struct.h>
#include "ButtonCore.h"
#include "PlayerConfig.h"

namespace power {
namespace {

constexpr gpio_num_t kLatch = GPIO_NUM_7, kKey = GPIO_NUM_6, kBacklight = GPIO_NUM_5;
constexpr uint8_t kBatteryAdc = 8;
constexpr float kAdcScale = 3.0f / 0.990476f;

player::BatteryModel model;
player::ButtonGesture key({player::kButtonDebounceMs, player::kButtonDoubleGapMs, player::kPowerHoldMs}, true);
bool keyArmed = false;
uint32_t sampledAt = 0, hostSeenAt = 0, lastSof = 0;
bool hostSeen = false;

float readMillivolts() {
    uint32_t sum = 0;
    for (int i = 0; i < 16; ++i) sum += analogReadMilliVolts(kBatteryAdc);
    return float(sum) / 16 * kAdcScale;
}

void watchHost(uint32_t now) {
    const uint32_t sof = USB_SERIAL_JTAG.fram_num.sof_frame_index;
    if (sof != lastSof) { lastSof = sof; hostSeenAt = now; hostSeen = true; }
    else if (hostSeen && now - hostSeenAt > 1500) hostSeen = false;
}

bool listening = false;

[[noreturn]] void deepSleep(bool keyWakes) {
    if (listening) detachInterrupt(kKey);
    gpio_reset_pin(kBacklight);
    gpio_set_direction(kBacklight, GPIO_MODE_OUTPUT);
    gpio_set_level(kBacklight, 0);
    rtc_gpio_hold_en(kBacklight);
    rtc_gpio_pullup_en(kKey);
    rtc_gpio_pulldown_dis(kKey);
    if (keyWakes) esp_sleep_enable_ext0_wakeup(kKey, 0);
    esp_deep_sleep_start();
    for (;;) delay(1000);
}

bool waitForRelease() {
    const uint32_t since = millis();
    while (digitalRead(kKey) == LOW) {
        if (millis() - since > player::kPowerStuckMs) return false;
        delay(10);
    }
    delay(50);
    return true;
}

void IRAM_ATTR keyInterrupt(void *task) {
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(static_cast<TaskHandle_t>(task), &woken);
    if (woken) portYIELD_FROM_ISR();
}

}

void latch() {
    gpio_set_level(kLatch, 1);
    gpio_set_direction(kLatch, GPIO_MODE_OUTPUT);
    gpio_set_level(kLatch, 1);
    rtc_gpio_hold_dis(kLatch);
    rtc_gpio_hold_en(kLatch);
    rtc_gpio_hold_dis(kBacklight);
}

void begin(float dischargeMa, float chargeMa) {
    rtc_gpio_deinit(kKey);
    pinMode(kKey, INPUT_PULLUP);
    attachInterruptArg(kKey, keyInterrupt, xTaskGetCurrentTaskHandle(), CHANGE);
    listening = true;
    analogReadResolution(12);
    model.setLearned(dischargeMa, chargeMa);
    lastSof = USB_SERIAL_JTAG.fram_num.sof_frame_index;
    delay(3);
    const uint32_t now = millis();
    watchHost(now);
    model.update(now, readMillivolts(), hostSeen);
    sampledAt = now;
}

Event poll() {
    const uint32_t now = millis();
    watchHost(now);
    const bool pressed = digitalRead(kKey) == LOW;
    if (!keyArmed) keyArmed = !pressed;
    else {
        const player::ButtonEvent event = key.update(pressed, now);
        if (event == player::ButtonEvent::Long) return Event::Hold;
        if (event == player::ButtonEvent::Single) return Event::Click;
    }
    if (now - sampledAt >= player::kBatterySampleMs) {
        sampledAt = now;
        model.update(now, readMillivolts(), hostSeen);
        if (model.empty()) return Event::Empty;
    }
    return Event::None;
}

bool pending() { return keyArmed && key.pending(); }
bool usbHost() { return hostSeen; }
const player::BatteryModel &battery() { return model; }
bool takeLearned() { return model.takeLearned(); }

void off() {
    if (!listening) { rtc_gpio_deinit(kKey); pinMode(kKey, INPUT_PULLUP); delay(5); }
    const bool released = waitForRelease();
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    gpio_set_level(kLatch, 0);
    rtc_gpio_hold_dis(kLatch);
    gpio_set_level(kLatch, 0);
    rtc_gpio_hold_en(kLatch);
    delay(500);
    deepSleep(released);
}

void sleep() {
    if (!waitForRelease()) off();
    esp_sleep_enable_timer_wakeup(player::kSleepToOffUs);
    deepSleep(true);
}

bool sleptTooLong() { return esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER; }

}
