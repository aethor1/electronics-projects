#pragma once
#include <stdint.h>

// Build variants (set in platformio.ini):
//   PLAYER_EARBUDS=1     capped earbud gain (mono headphone conversion)
//   PLAYER_USB_DRIVE=1   SD card can be exposed as a USB drive (needs ARDUINO_USB_MODE=0)
#ifndef PLAYER_EARBUDS
#define PLAYER_EARBUDS 0
#endif
#ifndef PLAYER_USB_DRIVE
#define PLAYER_USB_DRIVE 0
#endif

namespace player {
constexpr char kFirmwareVersion[] = "1.0.0";
constexpr uint8_t kBrightness = 50;
constexpr uint8_t kDimBrightness = 12;
constexpr uint32_t kDimAfterMs = 15000;
constexpr uint32_t kScreenOffAfterMs = 30000;
constexpr uint32_t kTouchFallbackMs = 250;
constexpr uint32_t kTouchHoldMs = 45;
constexpr uint32_t kTouchPollMs = 5;
constexpr uint32_t kTouchSilentMs = 15;
constexpr uint32_t kTouchIdleMs = 25;
constexpr uint8_t kSwipePx = 40;
constexpr uint32_t kTouchUiMs = 15;
constexpr int kScrollStartPx = 7;
constexpr size_t kMaxAppFiles = 120;
constexpr uint32_t kGameDimAfterMs = 90000;
constexpr uint32_t kGameScreenOffAfterMs = 120000;
constexpr uint32_t kUiUpdateMs = 200;
constexpr uint32_t kStatePublishMs = 200;
constexpr uint32_t kAudioReadAhead = 16 * 1024;
constexpr uint32_t kPcmBatchFrames = 256;
constexpr uint32_t kPcmSliceFrames = 512;
constexpr uint32_t kDmaFrames = 256;
constexpr uint32_t kDmaBuffers = 8;
constexpr uint32_t kI2sWaitMs = 8;
constexpr unsigned kMaxTracks = 512;
constexpr unsigned kMaxPath = 256;
constexpr unsigned kMaxScanDepth = 4;
constexpr unsigned kMaxScanEntries = 4096;
constexpr uint32_t kMaxScanMs = 8000;

// ---- Audio output -------------------------------------------------------------
// On-screen volume 0..100 sets a digital gain (Q12, 4096 = unity) before the DAC on a
// cubic curve (player::volumeGainQ12). The analog knob after the DAC still sets the ceiling.
constexpr uint16_t kUnityGainQ12 = 4096;
// Speaker: max is -6 dB (6.4x the old fixed 5/64). Raise toward unity only after a
// distortion listen with the knob all the way up.
constexpr uint16_t kSpeakerMaxGainQ12 = 2048;
constexpr uint8_t kSpeakerDefaultVolume = 54;  // 322/4096 ≈ the old fixed 5/64 (+0.05 dB)
// Earbuds: the amp can reach ~117 dB SPL in 16-ohm earbuds uncapped (2026-11-03 audit).
// START LOW and raise only after a listening test with the knob at its lowest.
constexpr uint16_t kEarbudMaxGainQ12 = 226;
constexpr uint8_t kEarbudDefaultVolume = 58;
constexpr bool kMonoOutput = true;
constexpr uint16_t kMaxGainQ12 = PLAYER_EARBUDS ? kEarbudMaxGainQ12 : kSpeakerMaxGainQ12;
constexpr uint8_t kDefaultVolume = PLAYER_EARBUDS ? kEarbudDefaultVolume : kSpeakerDefaultVolume;
constexpr uint8_t kVolumeStep = 5;  // per VolumeUp/VolumeDown button press
static_assert(kMaxGainQ12 <= kUnityGainQ12, "no digital boost above unity");
static_assert(!PLAYER_EARBUDS || kMaxGainQ12 <= 226, "earbud gain above the safety cap");

constexpr int kButtonAPin = 43;
constexpr int kButtonBPin = 44;
constexpr int kButtonBootPin = 0;
enum class ButtonAction : uint8_t { None, PlayPause, Next, Previous, Restart, WakeScreen, VolumeUp, VolumeDown };
constexpr ButtonAction kButtonPowerSingle = ButtonAction::PlayPause;
constexpr ButtonAction kButtonASingle = ButtonAction::VolumeDown;
constexpr ButtonAction kButtonADouble = ButtonAction::Previous;
constexpr ButtonAction kButtonALong = ButtonAction::VolumeDown;
constexpr ButtonAction kButtonBSingle = ButtonAction::VolumeUp;
constexpr ButtonAction kButtonBDouble = ButtonAction::Next;
constexpr ButtonAction kButtonBLong = ButtonAction::VolumeUp;
constexpr ButtonAction kButtonBootSingle = ButtonAction::VolumeUp;
constexpr ButtonAction kButtonBootDouble = ButtonAction::Next;
constexpr ButtonAction kButtonBootHold = ButtonAction::VolumeDown;
constexpr uint32_t kButtonRepeatMs = 200;
constexpr uint32_t kButtonDebounceMs = 25;
constexpr uint32_t kButtonDoubleGapMs = 300;
constexpr uint32_t kButtonLongMs = 700;
constexpr uint32_t kPowerHoldMs = 1000;
constexpr uint32_t kPowerStuckMs = 20000;
constexpr uint64_t kSleepToOffUs = 8ULL * 3600 * 1000000;
constexpr uint32_t kIdleSleepMs = 10UL * 60UL * 1000UL;
constexpr uint32_t kBatterySampleMs = 2000;

// ---- Add music over Wi-Fi --------------------------------------------------------
// The Mac app (mac-app/Sources/SendToMP3/PlayerConfig.swift) must use the same values.
constexpr char kWifiName[] = "Addy's MP3-Player";
constexpr char kWifiPassword[] = "whyisadityasupercool";
constexpr uint32_t kUploadIdleTimeoutMs = 5UL * 60UL * 1000UL;
constexpr char kMusicFolder[] = "/Music";
constexpr char kPlaylistFolder[] = "/Playlists";
constexpr unsigned kMaxPlaylists = 50;
constexpr unsigned kMaxQueue = 200;
constexpr char kPlayerFolder[] = "/Player";
constexpr char kSettingsFile[] = "/Player/settings.txt";
constexpr char kInfoFile[] = "/Player/info.txt";
constexpr char kUpdateFile[] = "/Player/update.txt";
constexpr char kUpdateImage[] = "/Player/update.bin";
constexpr uint32_t kMaxFirmwareBytes = 0x300000;
constexpr unsigned kMaxSettingsBytes = 2000;
constexpr uint32_t kUpdateConfirmMs = 10000;
constexpr char kDriveMarkerFile[] = "/.addys-mp3-player";
constexpr uint32_t kUploadWriteBuffer = 32 * 1024;
constexpr uint64_t kUploadSpareBytes = 1024 * 1024;  // keep 1 MB free on the card
}
