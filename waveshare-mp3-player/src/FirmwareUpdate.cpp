#include "FirmwareUpdate.h"
#include <SD_MMC.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include "PlayerConfig.h"
#include "SettingsCore.h"

extern "C" bool verifyRollbackLater() { return true; }

namespace update {
namespace {

constexpr char kPendingKey[] = "upd_wait", kResultKey[] = "upd_res";
bool confirmed = false;

void cleanUp() {
    SD_MMC.remove(player::kUpdateFile);
    SD_MMC.remove(player::kUpdateImage);
}

bool hashMatches(File &image, const std::string &expected, uint8_t *buffer, size_t size) {
    mbedtls_sha256_context context;
    mbedtls_sha256_init(&context);
    mbedtls_sha256_starts_ret(&context, 0);
    size_t total = 0;
    for (int n; (n = image.read(buffer, size)) > 0; total += n) { mbedtls_sha256_update_ret(&context, buffer, n); delay(1); }
    uint8_t digest[32];
    mbedtls_sha256_finish_ret(&context, digest);
    mbedtls_sha256_free(&context);
    char text[65];
    for (int i = 0; i < 32; ++i) snprintf(text + 2 * i, 3, "%02x", digest[i]);
    return total == image.size() && expected == text;
}

}

void begin(Preferences &prefs) {
    const String waiting = prefs.getString(kPendingKey, "");
    if (!waiting.length()) return;
    if (waiting == player::kFirmwareVersion) return;
    prefs.putString(kResultKey, "failed:version " + waiting + " did not start");
    prefs.remove(kPendingKey);
}

bool waiting() { return SD_MMC.exists(player::kUpdateFile); }

void install(Preferences &prefs, void (*progress)(unsigned percent)) {
    const char *problem = nullptr;
    File text = SD_MMC.open(player::kUpdateFile);
    text.setTimeout(0);
    const player::UpdateInfo info = player::parseUpdate(text.size() < 1000 ? text.readString().c_str() : "");
    text.close();
    File image = SD_MMC.open(player::kUpdateImage);
    constexpr size_t kChunk = 4096;
    uint8_t *buffer = static_cast<uint8_t *>(malloc(kChunk));
    if (!buffer) problem = "not enough memory";
    else if (!image) problem = "update file missing";
    else if (!info.valid(player::kMaxFirmwareBytes) || image.size() != info.size) problem = "update file incomplete";
    else if (progress(0), !hashMatches(image, info.sha256, buffer, kChunk)) problem = "update file damaged";
    else if (!image.seek(0) || !Update.begin(info.size, U_FLASH)) problem = "no room for the update";
    else {
        size_t written = 0;
        for (int n; !problem && (n = image.read(buffer, kChunk)) > 0;) {
            if (Update.write(buffer, n) != size_t(n)) problem = "could not write the update";
            written += n;
            progress(unsigned(uint64_t(written) * 100 / info.size));
            delay(1);
        }
        if (!problem && written != info.size) problem = "could not read the update";
        if (!problem) {
            prefs.putString(kPendingKey, info.version.c_str());
            SD_MMC.remove(player::kUpdateFile);
            if (SD_MMC.exists(player::kUpdateFile)) problem = "could not clear the update file";
        }
        if (problem) Update.abort();
        else if (!Update.end()) problem = "update was rejected";
    }
    free(buffer);
    image.close();
    cleanUp();
    Serial.printf("UPDATE %s version=%s\n", problem ? problem : "OK", info.version.c_str());
    if (problem) {
        prefs.remove(kPendingKey);
        prefs.putString(kResultKey, String("failed:") + problem);
        return;
    }
    SD_MMC.end();
    delay(200);
    esp_restart();
}

void confirm(Preferences &prefs) {
    if (confirmed) return;
    confirmed = true;
    esp_ota_mark_app_valid_cancel_rollback();
    if (!prefs.isKey(kPendingKey)) return;
    prefs.remove(kPendingKey);
    prefs.putString(kResultKey, "ok");
}

String result(Preferences &prefs) {
    const String waiting = prefs.getString(kPendingKey, "");
    return waiting == player::kFirmwareVersion ? String("ok") : prefs.getString(kResultKey, "none");
}

}
