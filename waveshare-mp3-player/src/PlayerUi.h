#pragma once
#include <lvgl.h>
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>
#include "Theme.h"

namespace ui {

enum Tab : uint8_t { kPlayer, kLibrary, kApps, kAdd, kInfo, kTabCount };
enum Segment : uint8_t { kSongs, kPlaylists, kQueue };
enum class MenuAction : uint8_t { PlayNext, AddToQueue, RemoveFromQueue, Delete };
enum class PowerAction : uint8_t { Sleep, Off, Restart };

struct Actions {
    void (*previous)();
    void (*playPause)();
    void (*next)();
    void (*shuffle)();
    void (*seek)(uint16_t permille);
    void (*volume)(uint8_t level);
    void (*segment)(Segment segment);
    void (*back)();
    void (*search)(const char *query);
    void (*describeItem)(size_t index, std::string &title, std::string &detail);
    void (*openItem)(size_t index);
    void (*itemMenu)(size_t index);
    void (*menu)(MenuAction action);
    void (*addWifi)();
    void (*addUsb)();
    void (*overlayDone)();
    void (*musicAdded)();
    void (*openApp)(size_t index);
    void (*closeApp)();
    void (*power)(PowerAction action);
};

struct NowPlaying {
    const char *title = "", *artist = "";
    const char *state = "";
    bool playing = false, shuffle = false;
    uint32_t elapsedMs = 0, durationMs = 0;
    int track = 0, tracks = 0;
};

struct LibraryView {
    Segment segment = kSongs;
    const char *nested = nullptr;
    size_t count = 0;
    int current = -1;
    bool menus = true, playlists = false, queue = false;
    bool searching = false, searchable = false;
    const char *empty = "", *footer = "";
};

struct AppItem { const char *name, *players; bool school = false; };

struct StorageInfo {
    bool sdReady = false;
    uint64_t totalBytes = 0, usedBytes = 0;
    unsigned songs = 0, playlists = 0;
    std::string note;
};

struct BatteryInfo {
    int percent = 0;
    bool powered = false, full = false, low = false;
    unsigned minutes = 0;
};

void create(const Actions &actions, bool usbSupported, uint8_t volume);
void showTab(Tab tab);
Tab activeTab();
void setNowPlaying(const NowPlaying &now);
void setMessage(const char *text);
void setVolume(uint8_t level);
void setLibrary(const LibraryView &view, bool toTop);
void setSearchText(const char *text);
void setStorage(const StorageInfo &info);
void setBattery(const BatteryInfo &info);
void setAddHint(const char *text);
void setApps(const std::vector<AppItem> &apps);
void showAppGroup(bool school);
lv_obj_t *openAppPage(const char *name);
void closeAppPage();
bool appOpen();
void setAppTitle(const char *name);

void openItemMenu(const char *title, const char *detail, bool inQueue, bool queue, bool remove);
void openPowerMenu();
void closeItemMenu();

void openWifi(const char *ssid, const char *password, const char *url);
void showWifiPage(bool pageCode);
void stationJoined();
void setWifiStatus(const char *line, const char *corner);
void openUsb();
void setUsbStatus(const char *text);
void openNotice(const char *title, const char *body, const char *detail = nullptr, const char *sub = nullptr);
void closeOverlay();

}
