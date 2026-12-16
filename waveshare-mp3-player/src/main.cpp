// Scoped touchscreen/SD/audio test. Original factory image and speaker test are
// preserved in backups/. No battery/charging/headphone circuit is changed.
#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <SD_MMC.h>
#include <lvgl.h>
#include <mbedtls/sha256.h>
#include <vector>
#include <algorithm>
#include <string>
#include "AudioEngine.h"
#include "ButtonCore.h"
#include "FirmwareUpdate.h"
#include "PlaybackCore.h"
#include "PlayerCore.h"
#include "PlayerUi.h"
#include "Power.h"
#include "SearchCore.h"
#include "SettingsCore.h"
#include "TouchCore.h"
#include "TransferCore.h"
#include "UsbDrive.h"
#include "WifiUpload.h"
#include "games/GameApi.h"
#include "vendor/Display_ST7789.h"

static bool sdReady, flashReady, copiedSong;
static uint64_t sdTotal, sdUsed;
static String importPath, importResult;
static constexpr char expectedHash[] = "700c4d7edc15c1d1a1fd8d69c93a7ae282ffd17c1aa626594aa25329b99adf18";
// Imports and hashing are boot-only, so they can share one scratch block.
static uint8_t fileScratch[4096];
static lv_indev_t *touchDevice;
static uint16_t *screenPixels;
static uint32_t flushCount, touchCount, lastActivity, idleSince, readyMs;
static bool physicalTouch, uiReady, booting=true, audioReady, scanLimited;
static player::ScreenMode screenMode=player::ScreenMode::Awake;
static player::WakeGesture wakeGesture;
static lv_disp_draw_buf_t drawBuffer;
static lv_color_t drawPixels[240 * 24];
struct Track { String path; bool sd; };
static std::vector<Track> tracks;
static int selectedTrack = 0;
// Add music: Wi-Fi upload or USB drive. While either is active, playback controls,
// the file browser and the buttons are ignored, and the screen stays awake.
enum class Transfer : uint8_t { None, Wifi, Usb };
static Transfer transfer=Transfer::None, transferRequest=Transfer::None;
static bool transferExitRequested, usbCancelArmed, musicAddedRequested, resumeAfterUsb;
static int powerRequest=-1;
static uint32_t usbSignature, usbTestAt;
static bool usbTestAdded;
static uint32_t transferStartedAt, transferUiAt, usbEjectedAt, usbNoteUntil;
static TaskHandle_t uiTaskHandle;
static bool resumeAfterWifi;
constexpr uint32_t kUsbResumeMagic=0x52534D32;
struct UsbResume { uint32_t magic; uint32_t positionMs; char path[player::kMaxPath]; };
RTC_NOINIT_ATTR static UsbResume usbResume;
// On-screen volume, saved in NVS 1.5 s after the last change (not on every slider step).
// Earbuds use their own key, so a speaker-build level never carries over.
static Preferences prefs;
static const char *const kVolumeKey = PLAYER_EARBUDS ? "vol_ear" : "vol";
static uint8_t volumeLevel = player::kDefaultVolume;
static bool volumeDirty;
static const char *const kLastPlayedKey = "last";
static String lastPlayed;
static uint32_t volumeChangedAt;
static String basenameOf(const String &path) { return path.substring(path.lastIndexOf('/') + 1); }
static bool isMp3(const String &path) {
    const unsigned n=path.length();
    return n>=4 && path[n-4]=='.' && (path[n-3]=='m'||path[n-3]=='M') &&
           (path[n-2]=='p'||path[n-2]=='P') && path[n-1]=='3';
}
static AudioState snapshot() { return audioSnapshot(); }
static void bootService() { if(uiReady) lv_timer_handler(); delay(1); }
static String hashFile(fs::FS &fs, const char *path) {
    File file = fs.open(path, FILE_READ);
    if (!file || file.isDirectory()) return "";
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    mbedtls_sha256_starts_ret(&ctx, 0);
    uint8_t digest[32];
    size_t count = 0;
    while (file.available()) {
        int n = file.read(fileScratch, sizeof(fileScratch));
        if (n <= 0) break;
        count += n;
        mbedtls_sha256_update_ret(&ctx, fileScratch, n);
        bootService();
    }
    bool complete = count == file.size();
    file.close();
    mbedtls_sha256_finish_ret(&ctx, digest);
    mbedtls_sha256_free(&ctx);
    if (!complete) return "";
    char result[65];
    for (int i = 0; i < 32; ++i) snprintf(result + 2*i, 3, "%02x", digest[i]);
    return String(result);
}
static void importSong() {
    // Never format the card, replace a pre-existing file, or modify the source.
    if (!sdReady || !flashReady || !LittleFS.exists("/test.mp3")) {
        importResult = "Test song not copied: storage unavailable."; return;
    }
    if (hashFile(LittleFS, "/test.mp3") != expectedHash) {
        importResult = "Internal song checksum mismatch; no copy made."; return;
    }
    if (!SD_MMC.exists("/Music") && !SD_MMC.mkdir("/Music")) {
        importResult = "Could not create Music folder."; return;
    }
    File dir = SD_MMC.open("/Music");
    bool isDirectory = dir && dir.isDirectory(); dir.close();
    if (!isDirectory) { importResult = "/Music is not a directory."; return; }
    String target = "/Music/TLC - No Scrubs.mp3";
    for (int i = 2; SD_MMC.exists(target); ++i) {
        if (hashFile(SD_MMC, target.c_str()) == expectedHash) {
            importPath = target; copiedSong = true;
            importResult = "Existing SD copy: SHA-256 verified.";
            Serial.printf("SD_COPY_ALREADY_VERIFIED path=%s sha256=%s\n", target.c_str(), expectedHash);
            return;
        }
        target = "/Music/TLC - No Scrubs (test " + String(i) + ").mp3";
        if (i > 100) { importResult = "Too many existing test names."; return; }
    }
    File source = LittleFS.open("/test.mp3", FILE_READ);
    if (sdTotal - sdUsed < source.size() + 65536ULL) {
        source.close(); importResult = "Card has insufficient free space."; return;
    }
    String temp = "/Music/.song-import.tmp";
    for (int i=1; SD_MMC.exists(temp); ++i) temp = "/Music/.song-import-" + String(i) + ".tmp";
    File dest = SD_MMC.open(temp, FILE_WRITE);
    if (!dest) { source.close(); importResult = "Card is not writable."; return; }
    size_t expected = source.size(), written = 0;
    while (source.available()) {
        int n = source.read(fileScratch, sizeof(fileScratch));
        if (n <= 0 || dest.write(fileScratch, n) != size_t(n)) break;
        written += n; bootService();
    }
    dest.flush(); dest.close(); source.close();
    if (written != expected || hashFile(SD_MMC, temp.c_str()) != expectedHash) {
        SD_MMC.remove(temp); importResult = "SD copy failed verification; original retained."; return;
    }
    if (SD_MMC.exists(target) || !SD_MMC.rename(temp, target)) {
        SD_MMC.remove(temp); importResult = "Could not finish SD copy."; return;
    }
    importPath = target; copiedSong = true;
    importResult = "Song copied to SD; SHA-256 verified.";
    Serial.printf("SD_COPY_VERIFIED path=%s bytes=%u sha256=%s\n", target.c_str(), unsigned(written), expectedHash);
}
static uint32_t scanStartedAt, scannedEntries;
static bool musicScanned;
static void scanMusic(const String &path, int depth=0) {
    if (depth > int(player::kMaxScanDepth) || tracks.size() >= player::kMaxTracks) return;
    if(path.equalsIgnoreCase("/Music")) {
        if(musicScanned) return;
        musicScanned=true;
    }
    File directory = SD_MMC.open(path);
    if (!directory || !directory.isDirectory()) return;
    while (tracks.size() < player::kMaxTracks) {
        bool subdir = false;
        const String name = basenameOf(directory.getNextFileName(&subdir));
        if (!name.length()) break;
        if (++scannedEntries > player::kMaxScanEntries || millis()-scanStartedAt >= player::kMaxScanMs) {
            scanLimited=true; break;
        }
        String full = path == "/" ? "/" + name : path + "/" + name;
        // Skip dot entries: macOS copies leave "._Song.mp3" metadata files that are not MP3s.
        const bool hidden = basenameOf(full).startsWith(".");
        if (subdir && !hidden) scanMusic(full, depth+1);
        else if (!subdir && !hidden && isMp3(full)) tracks.push_back({full, true});
        if (scannedEntries%16==0) bootService();
    }
    directory.close();
}
static void sendAction(Action action) {
    if (!audioReady || booting || transfer!=Transfer::None) return;
    lastActivity=idleSince=millis();
    AudioCommand c = {}; c.action = action;
    if (!audioSend(c)) ui::setMessage("Busy; try again.");
}
static bool playPath(const String &path,bool sd,uint32_t positionMs=0,bool paused=false) {
    if (!audioReady || booting || transfer!=Transfer::None || path.length()>=player::kMaxPath) return false;
    AudioCommand c = {}; c.action=START; c.sd=sd; c.positionMs=positionMs; c.paused=paused;
    strlcpy(c.path,path.c_str(),sizeof(c.path));
    lastActivity=idleSince=millis();
    if(!audioSend(c)) return false;
    if(path!=lastPlayed) { lastPlayed=path; prefs.putString(kLastPlayedKey,path); }
    return true;
}
// The audio task is the only writer of the gain; this just queues the level.
static void setVolumeLevel(uint8_t level) {
    volumeLevel=level>100?100:level;
    AudioCommand c={}; c.action=SET_VOLUME; c.volume=volumeLevel;
    audioSend(c); // if the queue is full, the next change (or the slider release) resends
    volumeDirty=true; volumeChangedAt=millis();
}
static void saveVolumeIfIdle() {
    if(volumeDirty && millis()-volumeChangedAt>=1500) { volumeDirty=false; prefs.putUChar(kVolumeKey,volumeLevel); }
}
static void loadVolume() {
    prefs.begin("player",false);
    uint8_t level=prefs.getUChar(kVolumeKey,player::kDefaultVolume);
    setVolumeLevel(level); volumeDirty=false;
}
static player::PlayOrder order;
static bool shuffleOn, playingQueued;
struct Playlist { String name; std::vector<uint16_t> songs; };
static std::vector<Playlist> playlists;
static int playingPlaylist=-1, openPlaylist=-1;
static std::vector<uint16_t> queued;
static ui::Segment segment=ui::kSongs;
static bool searching;
static std::string searchQuery;
static std::vector<uint16_t> searchHits;
static size_t menuTrack=SIZE_MAX, menuRow;
static uint32_t seenEnds, seenFails, failStreak;
static bool startedPaused;
static player::Settings settings;
static std::vector<size_t> installedApps;
static const games::App *openGame;
static String bestKey;
static uint32_t bestValue;
static QueueHandle_t touchQueue;
static player::TouchSample touched;
struct TouchTrace { uint32_t at; uint8_t woke, count; int16_t x, y; };
static constexpr size_t kTraceSize=2000;
static TouchTrace *touchTrace;
static volatile uint32_t traced;
static void populateBrowser(bool toTop=false);
static size_t sourceSize() { return playingPlaylist<0 ? tracks.size() : playlists[playingPlaylist].songs.size(); }
static int sourceTrack(size_t position) {
    if(position>=sourceSize()) return -1;
    return playingPlaylist<0 ? int(position) : playlists[playingPlaylist].songs[position];
}
static void setSource(int playlist,size_t position) {
    playingPlaylist=playlist; playingQueued=false;
    order.reset(sourceSize(),position,shuffleOn,esp_random());
}
static void orderAround(int track) {
    size_t position=0;
    for(size_t i=0;i<sourceSize();++i) if(sourceTrack(i)==track) { position=i; break; }
    order.reset(sourceSize(),position,shuffleOn,esp_random());
}
static void startTrack(int track,uint32_t positionMs=0,bool paused=false) {
    if(booting || track<0 || track>=int(tracks.size())) return;
    selectedTrack=track; startedPaused=paused;
    if(!playPath(tracks[track].path,tracks[track].sd,positionMs,paused) && uiReady) ui::setMessage("Cannot queue this song.");
    if(uiReady) populateBrowser();
}
static void stepTrack(int direction,bool paused=false) {
    if(booting || tracks.empty()) return;
    if(direction>0 && !queued.empty()) {
        const int track=queued.front(); queued.erase(queued.begin());
        playingQueued=true; startTrack(track,0,paused); return;
    }
    if(!sourceSize()) setSource(-1,0);
    const bool returning=direction<0 && playingQueued;
    playingQueued=false;
    startTrack(sourceTrack(returning ? order.position() : order.step(direction)),0,paused);
}
static void userStep(int direction) { failStreak=0; stepTrack(direction); }
static void toggleShuffle() {
    shuffleOn=!shuffleOn; lastActivity=idleSince=millis();
    prefs.putBool("shuffle",shuffleOn);
    if(playingQueued) order.reset(sourceSize(),order.position(),shuffleOn,esp_random());
    else orderAround(selectedTrack);
}
static void seekTo(uint32_t ms) {
    lastActivity=idleSince=millis();
    if(!audioReady || booting || transfer!=Transfer::None) return;
    AudioCommand c={}; c.action=SEEK; c.positionMs=ms;
    if(!audioSend(c)) ui::setMessage("Busy; try again.");
}
static void advanceWhenDone() {
    if(booting || transfer!=Transfer::None) return;
    const AudioState state=snapshot();
    if(state.ends!=seenEnds) { seenEnds=state.ends; failStreak=0; stepTrack(1); }
    else if(state.fails!=seenFails) {
        seenFails=state.fails;
        if(++failStreak<=3) stepTrack(1,startedPaused);
    }
}
static void flushDisplay(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels) {
    if (screenPixels) {
        int width = area->x2 - area->x1 + 1;
        for (int y=area->y1; y<=area->y2; ++y)
            memcpy(screenPixels + y*240 + area->x1, pixels + (y-area->y1)*width, width*2);
    }
    LCD_addWindow(area->x1, area->y1, area->x2, area->y2, reinterpret_cast<uint16_t*>(pixels));
    ++flushCount; lv_disp_flush_ready(driver);
}
static void watchTouch(void *) {
    player::TouchFilter filter(player::kTouchHoldMs);
    player::TouchSample sample;
    uint32_t readAt=0;
    for(;;) {
        ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(filter.down()?player::kTouchPollMs:screenMode==player::ScreenMode::Off?player::kTouchFallbackMs:player::kTouchIdleMs));
        const bool interrupted=Touch_ConsumeInterrupt();
        const uint32_t now=millis();
        uint16_t x[5]={}, y[5]={}, strength[5]={}; uint8_t count=0;
        if(interrupted || !filter.down() || now-readAt>=player::kTouchSilentMs) {
            readAt=now;
            if(!Touch_Read_Data() || !Touch_Get_XY(x,y,strength,&count,5)) count=0;
            if(touchTrace && (interrupted || count)) {
                touchTrace[traced%kTraceSize]={now,uint8_t(interrupted),count,int16_t(x[0]),int16_t(y[0])}; traced=traced+1;
            }
        }
        if(!filter.update(x,y,count,now,sample)) continue;
        if(!uxQueueSpacesAvailable(touchQueue)) { player::TouchSample oldest; xQueueReceive(touchQueue,&oldest,0); }
        xQueueSend(touchQueue,&sample,0);
        xTaskNotifyGive(uiTaskHandle);
    }
}
static void readTouch(lv_indev_drv_t *, lv_indev_data_t *data) {
    const uint32_t now=millis();
    const bool wasOff=screenMode==player::ScreenMode::Off;
    static lv_point_t lastPoint;
    xQueueReceive(touchQueue,&touched,0);
    const bool pressed=touched.count>0;
    if(pressed) { lastPoint.x=touched.points[0].x; lastPoint.y=touched.points[0].y; }
    data->continue_reading=uxQueueMessagesWaiting(touchQueue)>0;
    physicalTouch=pressed;
    static bool wasPressed = false;
    if (pressed) {
        lastActivity=idleSince=now;
        if (screenMode!=player::ScreenMode::Awake) {
            if(wasOff) LCD_SetSleep(false);
            screenMode=player::ScreenMode::Awake;
            if(wasOff && uiReady) lv_obj_invalidate(lv_scr_act());
            Set_Backlight(player::kBrightness);
        }
    }
    const bool deliver=wakeGesture.filter(pressed,wasOff);
    if (deliver) {
        data->point=lastPoint; data->state=LV_INDEV_STATE_PR;
        if (!wasPressed) ++touchCount;
    } else data->state=LV_INDEV_STATE_REL;
    wasPressed = pressed;
}
static void updateStorage();
static int rowTrack(size_t index) {
    if(segment==ui::kQueue) return index<queued.size() ? queued[index] : -1;
    if(segment==ui::kPlaylists) {
        if(openPlaylist<0) return -1;
        const auto &songs=playlists[openPlaylist].songs;
        return index<songs.size() ? songs[index] : -1;
    }
    if(searching) return index<searchHits.size() ? searchHits[index] : -1;
    return index<tracks.size() ? int(index) : -1;
}
static void describeItem(size_t index,std::string &title,std::string &detail) {
    if(segment==ui::kPlaylists && openPlaylist<0) {
        if(index>=playlists.size()) return;
        title=player::displayText(playlists[index].name.c_str());
        const unsigned count=playlists[index].songs.size();
        char text[24]; snprintf(text,sizeof(text),"%u song%s",count,count==1?"":"s"); detail=text;
        return;
    }
    const int track=rowTrack(index);
    if(track<0 || track>=int(tracks.size())) return;
    player::TrackNames names=player::trackNames(tracks[track].path.c_str());
    title=names.title; detail=names.artist;
}
static void openItem(size_t index) {
    if(transfer!=Transfer::None || booting) return;
    failStreak=0;
    if(segment==ui::kPlaylists && openPlaylist<0) {
        if(index<playlists.size()) { openPlaylist=int(index); populateBrowser(true); }
        return;
    }
    const int track=rowTrack(index);
    if(track<0) return;
    if(segment==ui::kQueue) { queued.erase(queued.begin()+index); playingQueued=true; }
    else setSource(segment==ui::kPlaylists ? openPlaylist : -1,segment==ui::kPlaylists ? index : size_t(track));
    searching=false; searchQuery.clear();
    startTrack(track);
    ui::showTab(ui::kPlayer);
}
static void itemMenu(size_t index) {
    const int track=rowTrack(index);
    if(track<0 || transfer!=Transfer::None) return;
    menuTrack=track; menuRow=index;
    const player::TrackNames names=player::trackNames(tracks[track].path.c_str());
    ui::openItemMenu(names.title.c_str(),names.artist.c_str(),segment==ui::kQueue,settings.queue,settings.remove);
}
static bool releaseAudio() {
    if(!audioReady) return true;
    const uint32_t before=snapshot().releases;
    AudioCommand c={}; c.action=RELEASE;
    if(!audioSend(c)) return false;
    for(int i=0; i<200 && snapshot().releases==before; ++i) delay(10);
    return snapshot().releases!=before;
}
static void deleteTrack(size_t track) {
    if(track>=tracks.size() || !tracks[track].sd) return;
    const bool current=int(track)==selectedTrack;
    const AudioState state=snapshot();
    const bool paused=!state.running || state.paused;
    if(current && !releaseAudio()) { ui::setMessage("Player busy; try again."); return; }
    const String path=tracks[track].path;
    const bool removed=SD_MMC.remove(path);
    Serial.printf("DELETE %s path=%s\n",removed?"OK":"FAILED",path.c_str());
    if(!removed) {
        if(current) startTrack(selectedTrack,state.elapsedMs,paused);
        ui::setMessage("Could not delete this song."); return;
    }
    const size_t at=order.position();
    size_t before=0;
    for(size_t i=0;i<sourceSize() && i<at;++i) if(sourceTrack(i)==int(track)) ++before;
    tracks.erase(tracks.begin()+track);
    player::removeIndex(queued,track);
    for(Playlist &list : playlists) player::removeIndex(list.songs,track);
    if(selectedTrack>int(track)) --selectedTrack;
    if(selectedTrack>=int(tracks.size())) selectedTrack=0;
    const size_t position=at-before<sourceSize() ? at-before : 0;
    order.reset(sourceSize(),position,shuffleOn,esp_random());
    sdUsed=SD_MMC.usedBytes(); updateStorage();
    if(!current) { populateBrowser(); return; }
    if(!sourceSize()) setSource(-1,0);
    const int next=sourceTrack(order.position());
    if(next>=0) startTrack(next,0,paused);
    else populateBrowser();
}
static void menuAction(ui::MenuAction action) {
    lastActivity=idleSince=millis();
    const size_t track=menuTrack; menuTrack=SIZE_MAX;
    if(track>=tracks.size()) return;
    using M=ui::MenuAction;
    if(action==M::Delete) { if(settings.remove) deleteTrack(track); return; }
    if(action==M::RemoveFromQueue) { if(menuRow<queued.size()) queued.erase(queued.begin()+menuRow); }
    else if(queued.size()<player::kMaxQueue) {
        if(action==M::PlayNext) queued.insert(queued.begin(),uint16_t(track));
        else queued.push_back(uint16_t(track));
    }
    populateBrowser();
}
static void populateBrowser(bool toTop) {
    if(searching && tracks.empty()) { searching=false; searchQuery.clear(); }
    ui::LibraryView view;
    view.segment=segment; view.queue=settings.queue; view.menus=settings.queue || settings.remove; view.playlists=!playlists.empty();
    if(booting) { view.empty="Reading microSD..."; ui::setLibrary(view,true); return; }
    view.searching=searching; view.searchable=!tracks.empty();
    char footer[40]="";
    if(searching) {
        searchHits=player::searchSongs(tracks.size(),searchQuery,[](size_t i){ return player::trackNames(tracks[i].path.c_str()); });
        view.count=searchHits.size();
        for(size_t i=0;i<searchHits.size();++i) if(int(searchHits[i])==selectedTrack) { view.current=int(i); break; }
        view.empty="No songs found.";
        snprintf(footer,sizeof(footer),"%u FOUND",unsigned(searchHits.size()));
    } else if(segment==ui::kSongs) {
        view.count=tracks.size(); view.current=tracks.empty() ? -1 : selectedTrack;
        view.empty=sdReady ? "No songs yet.\nUse ADD to load some." : "microSD could not be mounted.";
        const bool limited=scanLimited || tracks.size()>=player::kMaxTracks;
        snprintf(footer,sizeof(footer),"%s%u SONG%s",limited?"FIRST ":"",unsigned(tracks.size()),tracks.size()==1?"":"S");
    } else if(segment==ui::kQueue) {
        view.count=queued.size();
        view.empty="Nothing queued.\nTap the dots next to a song to add it.";
        snprintf(footer,sizeof(footer),"%u UP NEXT",unsigned(queued.size()));
    } else if(openPlaylist<0) {
        view.count=playlists.size(); view.current=playingPlaylist; view.menus=false;
        view.empty="No playlists yet.";
        snprintf(footer,sizeof(footer),"%u PLAYLIST%s",unsigned(playlists.size()),playlists.size()==1?"":"S");
    } else {
        const Playlist &list=playlists[openPlaylist];
        static std::string name; name=player::displayText(list.name.c_str());
        view.nested=name.c_str(); view.count=list.songs.size(); view.empty="This playlist is empty.";
        if(playingPlaylist==openPlaylist && !playingQueued) view.current=int(order.position());
        snprintf(footer,sizeof(footer),"%u SONG%s",unsigned(view.count),view.count==1?"":"S");
    }
    view.footer=footer;
    ui::setLibrary(view,toTop);
}
static void loadPlaylists() {
    playlists.clear(); playingPlaylist=openPlaylist=-1;
    if(!sdReady || !SD_MMC.exists(player::kPlaylistFolder)) return;
    File directory=SD_MMC.open(player::kPlaylistFolder);
    if(!directory || !directory.isDirectory()) return;
    std::vector<String> files;
    for(;;) {
        bool subdir=false;
        const String name=basenameOf(directory.getNextFileName(&subdir));
        if(!name.length()) break;
        String lower=name; lower.toLowerCase();
        if(!subdir && name[0]!='.' && (lower.endsWith(".m3u8") || lower.endsWith(".m3u")) && files.size()<player::kMaxPlaylists) files.push_back(name);
    }
    directory.close();
    std::sort(files.begin(),files.end(),[](const String &a,const String &b){return strcasecmp(a.c_str(),b.c_str())<0;});
    for(const String &name : files) {
        File file=SD_MMC.open(String(player::kPlaylistFolder)+"/"+name);
        if(!file) continue;
        file.setTimeout(0);
        Playlist list; list.name=name.substring(0,name.lastIndexOf('.'));
        while(file.available() && list.songs.size()<player::kMaxTracks) {
            const String line=file.readStringUntil('\n');
            const std::string path=player::m3uTrackPath(line.c_str(),player::kPlaylistFolder);
            if(path.empty()) continue;
            const auto found=std::find_if(tracks.begin(),tracks.end(),[&](const Track &track){return !strcasecmp(track.path.c_str(),path.c_str());});
            if(found!=tracks.end()) list.songs.push_back(uint16_t(found-tracks.begin()));
        }
        file.close();
        playlists.push_back(list);
        bootService();
    }
}
static void sortTracks() {
    std::sort(tracks.begin(),tracks.end(),[](const Track &a,const Track &b){
        const int order=strcasecmp(a.path.c_str(),b.path.c_str());
        return order ? order<0 : strcmp(a.path.c_str(),b.path.c_str())<0;
    });
}
static void refreshBattery();
static void closeApp() {
    if(!openGame) return;
    openGame->close(); openGame=nullptr;
    if(bestKey.length()) { prefs.putUInt(bestKey.c_str(),bestValue); bestKey=""; }
    ui::closeAppPage(); lastActivity=idleSince=millis();
}
static void openApp(size_t index) {
    if(openGame || transfer!=Transfer::None || index>=installedApps.size()) return;
    const games::App &app=games::kApps[installedApps[index]];
    lv_obj_t *parent=ui::openAppPage(app.name);
    if(!parent) return;
    openGame=&app; app.open(parent);
}
static void listApps() {
    installedApps.clear();
    if(settings.hasApps) {
        for(const std::string &id : settings.apps)
            for(size_t i=0;i<games::kAppCount;++i) if(id==games::kApps[i].id) installedApps.push_back(i);
    } else for(size_t i=0;i<games::kAppCount;++i) installedApps.push_back(i);
    std::vector<ui::AppItem> items;
    for(size_t i : installedApps) items.push_back({games::kApps[i].name,games::kApps[i].players,games::kApps[i].school});
    ui::setApps(items);
}
static String readSmallFile(const char *path) {
    File file=SD_MMC.open(path);
    if(!file || file.isDirectory() || file.size()>player::kMaxSettingsBytes) return "";
    file.setTimeout(0);
    return file.readString();
}
static void writePlayerInfo() {
    if(!SD_MMC.exists(player::kPlayerFolder)) SD_MMC.mkdir(player::kPlayerFolder);
    String text=String("version=")+player::kFirmwareVersion+"\napps=", school;
    for(size_t i=0;i<games::kAppCount;++i) {
        text+=String(i?",":"")+games::kApps[i].id+":"+games::kApps[i].name;
        if(games::kApps[i].school) school+=String(school.length()?",":"")+games::kApps[i].id;
    }
    text+=String("\nschool=")+school+"\nmax_songs="+player::kMaxTracks+"\nmax_playlists="+player::kMaxPlaylists+"\nupdate="+update::result(prefs)+"\n";
    if(readSmallFile(player::kInfoFile)==text) return;
    File file=SD_MMC.open(player::kInfoFile,FILE_WRITE);
    if(file) { file.print(text); file.close(); }
}
static void showUpdateProgress(unsigned percent) {
    static int shown=-1;
    if(int(percent)==shown) return;
    const bool first=shown<0; shown=percent;
    char text[64]; snprintf(text,sizeof(text),"%u%%\nKeep it plugged in.",percent);
    if(first || percent%5==0) { ui::openNotice("Updating",text); lv_refr_now(nullptr); }
}
static void applyCardChanges() {
    const String text=readSmallFile(player::kSettingsFile);
    bool changed=text!=prefs.getString("settings","");
    if(changed) {
        prefs.putString("settings",text);
        changed=text==prefs.getString("settings","");
    }
    if(update::waiting()) { update::install(prefs,showUpdateProgress); ui::closeOverlay(); }
    if(changed) { update::confirm(prefs); SD_MMC.end(); esp_restart(); }
    writePlayerInfo();
}
static void openApp(size_t index);
static void createUI() {
    lv_init(); lv_disp_draw_buf_init(&drawBuffer,drawPixels,nullptr,240*24);
    static lv_disp_drv_t display; lv_disp_drv_init(&display);
    display.hor_res=240; display.ver_res=320; display.draw_buf=&drawBuffer; display.flush_cb=flushDisplay;
    lv_disp_t *disp=lv_disp_drv_register(&display);
    // Same theme call as tools/ui_preview; PlayerUi.cpp styles everything on top of it.
    lv_disp_set_theme(disp,lv_theme_default_init(disp,lv_color_hex(ui::theme.accent),lv_color_hex(ui::theme.hi),true,&lv_font_montserrat_14));
    static lv_indev_drv_t input; lv_indev_drv_init(&input);
    input.type=LV_INDEV_TYPE_POINTER; input.read_cb=readTouch; input.scroll_limit=player::kScrollStartPx;
    input.gesture_limit=player::kSwipePx; input.gesture_min_velocity=0; touchDevice=lv_indev_drv_register(&input);
    lv_timer_set_period(input.read_timer,player::kTouchFallbackMs);
    ui::Actions actions{};
    actions.previous=[]{ userStep(-1); };
    actions.playPause=[]{ sendAction(TOGGLE); };
    actions.next=[]{ userStep(1); };
    actions.shuffle=toggleShuffle;
    actions.seek=[](uint16_t permille){ seekTo(uint32_t(uint64_t(snapshot().durationMs)*permille/1000)); };
    actions.segment=[](ui::Segment chosen){ searching=false; searchQuery.clear(); segment=chosen; openPlaylist=-1; populateBrowser(true); };
    actions.back=[]{ searching=false; searchQuery.clear(); openPlaylist=-1; populateBrowser(true); };
    actions.search=[](const char *query){
        if(booting || tracks.empty()) return;
        lastActivity=idleSince=millis();
        searching=true; segment=ui::kSongs; openPlaylist=-1;
        searchQuery=query ? query : "";
        populateBrowser(true);
    };
    actions.describeItem=describeItem;
    actions.itemMenu=itemMenu;
    actions.menu=menuAction;
    actions.volume=[](uint8_t level){ lastActivity=idleSince=millis(); setVolumeLevel(level); };
    actions.openItem=openItem;
    actions.addWifi=[]{ transferRequest=Transfer::Wifi; };
    actions.addUsb=[]{ transferRequest=Transfer::Usb; };
    actions.overlayDone=[]{ transferExitRequested=true; };
    actions.musicAdded=[]{ musicAddedRequested=true; };
    actions.openApp=openApp;
    actions.closeApp=[]{ if(!openGame || !openGame->back || !openGame->back()) closeApp(); };
    actions.power=[](ui::PowerAction action){ powerRequest=int(action); };
    ui::create(actions,usbdrive::supported(),volumeLevel);
    populateBrowser();
    refreshBattery();
    listApps();
    uiReady=true;
    lv_refr_now(nullptr);
}
static void updateStorage() {
    ui::StorageInfo info;
    info.sdReady=sdReady; info.totalBytes=sdTotal; info.usedBytes=sdUsed; info.songs=tracks.size(); info.playlists=playlists.size();
    if(scanLimited) info.note="Too many files on the card";
    ui::setStorage(info);
}
static void refreshPlayer() {
    if(booting || screenMode==player::ScreenMode::Off || openGame || ui::activeTab()!=ui::kPlayer) return;
    const AudioState state=snapshot();
    static char oldPath[player::kMaxPath]={};
    static player::TrackNames names;
    static bool cached=false;
    if(!cached || strcmp(oldPath,state.path)) {
        cached=true;
        strlcpy(oldPath,state.path,sizeof(oldPath));
        names=player::trackNames(state.path);
        if(names.title.empty()) names.title="No songs yet";
    }
    ui::NowPlaying now;
    now.title=names.title.c_str(); now.artist=state.failed?state.error:names.artist.c_str();
    now.state=state.failed?"ERROR":state.paused?"PAUSED":state.running?"PLAYING":"STOPPED";
    now.playing=state.running&&!state.paused; now.shuffle=shuffleOn;
    now.elapsedMs=state.elapsedMs; now.durationMs=state.durationMs;
    if(selectedTrack<int(tracks.size()) && tracks[selectedTrack].path==state.path && !playingQueued) {
        now.track=int(order.position())+1; now.tracks=sourceSize();
    }
    ui::setNowPlaying(now);
}
static void refreshBattery() {
    const player::BatteryModel &battery=power::battery();
    ui::BatteryInfo info;
    info.percent=battery.shownPercent(); info.powered=battery.powered(); info.full=battery.full(); info.low=battery.low();
    info.minutes=battery.powered() ? battery.minutesToFull() : battery.minutesLeft();
    ui::setBattery(info);
}
static void wakeScreen() {
    lastActivity=idleSince=millis();
    if(screenMode==player::ScreenMode::Off) {
        LCD_SetSleep(false); lv_obj_invalidate(lv_scr_act());
    }
    screenMode=player::ScreenMode::Awake;
    Set_Backlight(player::kBrightness);
}
static void applyScreenPolicy() {
    if(booting) return;
    const auto mode=player::screenMode(millis(),lastActivity,openGame?player::kGameDimAfterMs:player::kDimAfterMs,
                                       openGame?player::kGameScreenOffAfterMs:player::kScreenOffAfterMs);
    if(mode==screenMode) return;
    if(mode==player::ScreenMode::Off) {
        LCD_SetSleep(true); screenMode=mode;
    } else {
        if(screenMode==player::ScreenMode::Off) { LCD_SetSleep(false); lv_obj_invalidate(lv_scr_act()); }
        screenMode=mode;
        Set_Backlight(mode==player::ScreenMode::Dim?player::kDimBrightness:player::kBrightness);
    }
}
static void rescanLibrary() {
    ui::closeItemMenu(); menuTrack=SIZE_MAX;
    const String current=selectedTrack>=0 && selectedTrack<int(tracks.size()) ? tracks[selectedTrack].path : "";
    tracks.clear(); musicScanned=false; scannedEntries=0; scanLimited=false; scanStartedAt=millis();
    if(sdReady) {
        scanMusic(player::kMusicFolder); scanMusic("/");
        sdTotal=SD_MMC.totalBytes(); sdUsed=SD_MMC.usedBytes();
    }
    if(tracks.empty() && flashReady && LittleFS.exists("/test.mp3")) tracks.push_back({"/test.mp3",false});
    sortTracks();
    queued.clear();
    selectedTrack=0;
    for(size_t i=0;i<tracks.size();++i) if(tracks[i].path==current) selectedTrack=int(i);
    loadPlaylists();
    setSource(-1,selectedTrack);
    populateBrowser(true); updateStorage();
    Serial.printf("LIBRARY_RESCANNED songs=%u\n",unsigned(tracks.size()));
}

// ---- Add music overlay (Wi-Fi QR codes / USB drive) -----------------------------
static void stopWifi();
static void updateWifiOverlay(const upload::Status &s) {
    char line[112]="", corner[16];
    const uint32_t left=player::sessionSecondsLeft(millis(),s.lastActivityMs,player::kUploadIdleTimeoutMs);
    snprintf(corner,sizeof(corner),"%u:%02u",unsigned(left/60),unsigned(left%60));
    if(s.receiving && s.bytesExpected)
        snprintf(line,sizeof(line),"%u%%  %s",unsigned(uint64_t(s.bytesReceived)*100/s.bytesExpected),s.currentFile);
    else if(s.lastMessage[0]) snprintf(line,sizeof(line),"%s",s.lastMessage);
    else if(s.filesSaved) snprintf(line,sizeof(line),"%u added",unsigned(s.filesSaved));
    ui::setWifiStatus(line,corner);
    // Once a phone has joined, move on to the page code (unless someone flipped it by hand).
    if(s.stations) ui::stationJoined();
}
static void startWifi() {
    if(!sdReady) { ui::setAddHint("No microSD card, so there is nowhere to save songs."); return; }
    const AudioState before=snapshot();
    resumeAfterWifi=before.running && !before.paused;
    sendAction(PAUSE); // Wi-Fi runs on the audio core; pause instead of risking dropouts.
    transfer=Transfer::Wifi; transferExitRequested=false;
    transferStartedAt=transferUiAt=millis();
    ui::openWifi(player::kWifiName,player::kWifiPassword,upload::kUrl); lv_refr_now(nullptr);
    const bool ok=upload::begin();
    Serial.printf("WIFI_UPLOAD %s heap=%u\n",ok?"ON":"FAILED",ESP.getFreeHeap());
    if(!ok) { stopWifi(); ui::setAddHint("Wi-Fi could not start. Try again."); }
}
static void stopWifi() {
    const upload::Status s=upload::status();
    upload::end();
    ui::closeOverlay(); transfer=Transfer::None; transferExitRequested=false;
    if(s.filesSaved) rescanLibrary();
    else { sdUsed=SD_MMC.usedBytes(); updateStorage(); }
    lastActivity=idleSince=millis();
    if(resumeAfterWifi) { resumeAfterWifi=false; sendAction(RESUME); }
    Serial.printf("WIFI_UPLOAD OFF added=%u\n",unsigned(s.filesSaved));
}
static uint32_t mix(uint32_t hash,const String &text) {
    for(unsigned i=0;i<=text.length();++i) hash=(hash^uint8_t(text.c_str()[i]))*16777619u;
    return hash;
}
static uint32_t cardSignature() {
    uint32_t hash=2166136261u;
    for(const Track &track : tracks) hash=mix(hash,track.path);
    for(const Playlist &list : playlists) {
        hash=mix(hash,list.name);
        for(uint16_t song : list.songs) hash=mix(hash,String(song));
    }
    hash=mix(hash,readSmallFile(player::kSettingsFile));
    return mix(hash,update::waiting()?"update":"");
}
static bool mountCard() {
    SD_MMC.setPins(14,17,16);
    return SD_MMC.begin("/sdcard",true,false,20000,8) && SD_MMC.cardType()!=CARD_NONE;
}
static void takeCardBack() {
    usbdrive::end();
    SD_MMC.end();
    sdReady=mountCard();
    rescanLibrary();
}
static void closeUsb() {
    takeCardBack();
    if(cardSignature()!=usbSignature) usbdrive::restartPlayer();
    usbResume.magic=0; prefs.remove("position");
    Serial.setTxTimeoutMs(250);
    ui::closeOverlay(); transfer=Transfer::None; lastActivity=idleSince=millis();
    if(!tracks.empty()) startTrack(selectedTrack,usbResume.positionMs,!resumeAfterUsb);
}
static void finishUsb() {
    takeCardBack();
    if(cardSignature()!=usbSignature) {
        ui::setUsbStatus("Loading the new music..."); lv_refr_now(nullptr);
        usbdrive::restartPlayer();
    }
    const char *error=nullptr;
    usbCancelArmed=false;
    usbNoteUntil=millis()+6000;
    const bool again=sdReady && usbdrive::begin(&error);
    ui::setUsbStatus(again ? "No music was added. Copy songs into the Music folder first." : "No music was added. Tap Cancel to go back.");
}
static void startUsb() {
    if(!usbdrive::supported()) return;
    if(!sdReady) { ui::setAddHint("No microSD card to share over USB."); return; }
    closeApp();
    // The computer will write raw sectors: the audio task must close its song file first.
    if(audioReady) {
        const AudioState playing=snapshot();
        usbResume.magic=0;
        usbResume.positionMs=playing.elapsedMs;
        if(playing.running && !playing.paused) {
            strlcpy(usbResume.path,playing.path,sizeof(usbResume.path)); usbResume.magic=kUsbResumeMagic;
        }
        if(!releaseAudio()) { usbResume.magic=0; ui::setAddHint("Player busy; try USB again."); return; }
    }
    update::confirm(prefs);
    prefs.putUInt("position",usbResume.positionMs);
    resumeAfterUsb=usbResume.magic==kUsbResumeMagic;
    usbSignature=cardSignature();
    Serial.setTxTimeoutMs(0);
    transfer=Transfer::Usb; usbCancelArmed=musicAddedRequested=transferExitRequested=false; usbEjectedAt=0;
    transferStartedAt=transferUiAt=millis();
    ui::openUsb(); lv_refr_now(nullptr);
    Serial.println("USB_DRIVE ON (this serial port disappears until the player restarts)");
    Serial.flush(); delay(50);
    const char *error=nullptr;
    if(!usbdrive::begin(&error)) ui::setUsbStatus(error?error:"USB drive could not start.");
}
static void serviceUsb() {
    const uint32_t now=millis();
    if(usbdrive::ejected()) {
        if(!usbEjectedAt) { usbEjectedAt=now; ui::setUsbStatus("Ejected. Restarting with the new songs..."); }
        else if(now-usbEjectedAt>=1500) usbdrive::restartPlayer();
        return;
    }
    if(usbTestAt && int32_t(now-usbTestAt)>=0) {
        usbTestAt=0; usbCancelArmed=true;
        (usbTestAdded ? musicAddedRequested : transferExitRequested)=true;
    }
    if(transferExitRequested || musicAddedRequested) {
        const bool added=musicAddedRequested;
        transferExitRequested=musicAddedRequested=false;
        if(usbdrive::hostAccessed() && !usbCancelArmed) {
            usbCancelArmed=true;
            ui::setUsbStatus("Eject it on the computer first! Tap again to continue anyway.");
        } else if(added) finishUsb();
        else closeUsb();
        return;
    }
    if(usbdrive::connected()) transferStartedAt=now;
    if(player::sessionExpired(now,transferStartedAt,player::kUploadIdleTimeoutMs)) { closeUsb(); return; }
    if(!usbCancelArmed && int32_t(now-usbNoteUntil)>=0)
        ui::setUsbStatus(usbdrive::hostAccessed() ? "Computer connected. Eject it there when done." :
                                                                   "Waiting for a computer...");
}
static void serviceTransfer() {
    if(transferRequest!=Transfer::None) {
        const Transfer request=transferRequest; transferRequest=Transfer::None;
        if(transfer==Transfer::None && !booting) {
            if(request==Transfer::Wifi) startWifi(); else startUsb();
        }
    }
    if(transfer==Transfer::None) return;
    lastActivity=idleSince=millis();
    if(transfer==Transfer::Usb) { serviceUsb(); return; }
    const uint32_t now=millis();
    if(transferExitRequested) { stopWifi(); return; }
    if(now-transferUiAt<500) return;
    transferUiAt=now;
    const upload::Status s=upload::status();
    if(s.doneRequested || (!s.receiving && player::sessionExpired(now,s.lastActivityMs,player::kUploadIdleTimeoutMs))) {
        stopWifi(); return;
    }
    updateWifiOverlay(s);
}

static void shutDown(const char *title,const char *body,ui::PowerAction action,const char *detail=nullptr,const char *sub=nullptr) {
    const bool usb=transfer==Transfer::Usb;
    if(usb && action!=ui::PowerAction::Off) return;
    if(usb) usbdrive::end();
    update::confirm(prefs);
    closeApp();
    if(transfer==Transfer::Wifi) stopWifi();
    const uint32_t elapsed=usb ? usbResume.positionMs : snapshot().elapsedMs;
    const bool released=releaseAudio();
    if(volumeDirty) { volumeDirty=false; prefs.putUChar(kVolumeKey,volumeLevel); }
    prefs.putUInt("position",elapsed);
    if(title) {
        wakeScreen();
        ui::openNotice(title,body,detail,sub); lv_refr_now(nullptr);
        delay(action==ui::PowerAction::Sleep ? 1500 : 900);
    }
    LCD_SetSleep(true);
    if(sdReady && released) SD_MMC.end();
    Serial.println("POWER_DOWN"); Serial.flush();
    usbdrive::restorePort();
    if(action==ui::PowerAction::Restart) esp_restart();
    if(action==ui::PowerAction::Sleep && !power::battery().low()) power::sleep();
    power::off();
}
static void powerOff() { shutDown("Powered off","Hold power to turn on",ui::PowerAction::Off); }
static void goToSleep() {
    if(power::battery().low()) { powerOff(); return; }
    const AudioState state=snapshot();
    const player::TrackNames names=player::trackNames(state.path);
    const player::BatteryModel &bat=power::battery();
    char pct[16]="";
    if(bat.millivolts()>=1000) snprintf(pct,sizeof(pct),"%d%%",bat.shownPercent());
    shutDown("Sleeping","Press power to wake",ui::PowerAction::Sleep,
             pct[0] ? pct : nullptr,names.title.empty() ? nullptr : names.title.c_str());
}
static void idleSleep() { shutDown(nullptr,nullptr,ui::PowerAction::Sleep); }
static void restart() { shutDown("Restarting","",ui::PowerAction::Restart); }
static void runButtonAction(player::ButtonAction action);
static void servicePower() {
    const power::Event event=power::poll();
    static uint32_t shownAt=0;
    if(millis()-shownAt>=player::kBatterySampleMs && screenMode!=player::ScreenMode::Off) { shownAt=millis(); refreshBattery(); }
    if(power::takeLearned()) {
        prefs.putFloat("use_ma",power::battery().dischargeMa());
        prefs.putFloat("charge_ma",power::battery().chargeMa());
    }
    if(event==power::Event::Click) runButtonAction(player::kButtonPowerSingle);
    else if(event==power::Event::Hold && transfer==Transfer::None) { wakeScreen(); ui::openPowerMenu(); }
    else if(event==power::Event::Empty) shutDown("Battery empty","Plug in to charge.",ui::PowerAction::Off);
    if(powerRequest<0) return;
    const ui::PowerAction action=ui::PowerAction(powerRequest); powerRequest=-1;
    if(action==ui::PowerAction::Sleep) goToSleep();
    else if(action==ui::PowerAction::Off) powerOff();
    else restart();
}
static constexpr player::ButtonTiming kRepeatButtonTiming{player::kButtonDebounceMs,player::kButtonDoubleGapMs,player::kButtonLongMs,player::kButtonRepeatMs};
static player::ButtonGesture buttonA(kRepeatButtonTiming,
    player::kButtonADouble==player::ButtonAction::None && player::kButtonALong==player::ButtonAction::None,false);
static player::ButtonGesture buttonB(kRepeatButtonTiming,
    player::kButtonBDouble==player::ButtonAction::None && player::kButtonBLong==player::ButtonAction::None,false);
static player::ButtonGesture buttonBoot(kRepeatButtonTiming,
    player::kButtonBootDouble==player::ButtonAction::None && player::kButtonBootHold==player::ButtonAction::None,false);
static void IRAM_ATTR buttonInterrupt() {
    BaseType_t woken=pdFALSE;
    if(uiTaskHandle) vTaskNotifyGiveFromISR(uiTaskHandle,&woken);
    if(woken) portYIELD_FROM_ISR();
}
static void runButtonAction(player::ButtonAction action) {
    using A=player::ButtonAction;
    if(action==A::None || booting || transfer!=Transfer::None) return;
    idleSince=millis();
    if(action==A::WakeScreen) { wakeScreen(); return; }
    const uint32_t keep=lastActivity;
    if(action==A::PlayPause) sendAction(TOGGLE);
    else if(action==A::Next) userStep(1);
    else if(action==A::Previous) userStep(-1);
    else if(action==A::Restart) seekTo(0);
    else if(action==A::VolumeUp || action==A::VolumeDown) {
        const int step=action==A::VolumeUp ? player::kVolumeStep : -int(player::kVolumeStep);
        setVolumeLevel(uint8_t(std::max(0,std::min(100,int(volumeLevel)+step)))); ui::setVolume(volumeLevel);
    }
    lastActivity=keep;
}
static void dispatchButton(player::ButtonEvent event,player::ButtonAction single,player::ButtonAction twice,player::ButtonAction hold) {
    if(event==player::ButtonEvent::Single) runButtonAction(single);
    else if(event==player::ButtonEvent::Double) runButtonAction(twice);
    else if(event==player::ButtonEvent::Long) runButtonAction(hold);
}
static void setupButtons() {
    for(int pin : {player::kButtonAPin,player::kButtonBPin,player::kButtonBootPin}) {
        if(pin<0) continue;
        pinMode(pin,INPUT_PULLUP);
        attachInterrupt(pin,buttonInterrupt,CHANGE);
    }
}
static bool pollButtons() {
    const uint32_t now=millis();
    bool pending=false;
    if(player::kButtonAPin>=0) {
        dispatchButton(buttonA.update(digitalRead(player::kButtonAPin)==LOW,now),
                       player::kButtonASingle,player::kButtonADouble,player::kButtonALong);
        pending|=buttonA.pending();
    }
    if(player::kButtonBPin>=0) {
        dispatchButton(buttonB.update(digitalRead(player::kButtonBPin)==LOW,now),
                       player::kButtonBSingle,player::kButtonBDouble,player::kButtonBLong);
        pending|=buttonB.pending();
    }
    if(player::kButtonBootPin>=0) {
        dispatchButton(buttonBoot.update(digitalRead(player::kButtonBootPin)==LOW,now),
                       player::kButtonBootSingle,player::kButtonBootDouble,player::kButtonBootHold);
        pending|=buttonBoot.pending();
    }
    return pending;
}
static void serviceIdleSleep(bool buttonsPending) {
    if(booting) return;
    const uint32_t now=millis();
    const AudioState state=snapshot();
    const bool playing=state.running && !state.paused;
    const bool transferring=transfer!=Transfer::None;
    if(playing || transferring || buttonsPending || physicalTouch || power::usbHost()) { idleSince=now; return; }
    if(player::shouldIdleSleep(now,idleSince,player::kIdleSleepMs,playing,transferring,false))
        idleSleep();
}

static void serialCommand(const String &line) {
    if(line=="status" || line=="metrics") {
        const AudioState state=snapshot();
        const upload::Status wifi=upload::status();
        Serial.printf("STATUS storage=%s path=%s state=%s position=%u/%u elapsed_ms=%u duration_ms=%u track=%u/%u flushes=%u touches=%u heap=%u boot_ms=%u screen=%u i2s_writes=%u frames=%u read_refills=%u audio_slices=%u transfer=%u volume=%u gain_q12=%u http_requests=%u stations=%u error=%s\n",
            state.sd?"microSD":"internal",state.path,state.failed?"failed":state.paused?"paused":state.running?"playing":"stopped",
            state.position,state.bytes,state.elapsedMs,state.durationMs,unsigned(selectedTrack+1),unsigned(tracks.size()),flushCount,touchCount,ESP.getFreeHeap(),readyMs,unsigned(screenMode),
            state.writes,state.frames,state.readCalls,state.slices,unsigned(transfer),unsigned(state.volume),unsigned(state.gainQ12),
            unsigned(wifi.httpRequests),unsigned(wifi.stations),state.error);
        return;
    }
    if(line=="touch-log") {
        const uint32_t end=traced, first=end>kTraceSize ? end-kTraceSize : 0;
        Serial.printf("TOUCH_LOG %u\n",unsigned(end-first));
        for(uint32_t i=first;i<end;++i) {
            const TouchTrace &t=touchTrace[i%kTraceSize];
            Serial.printf("%u %u %u %d %d\n",unsigned(t.at),t.woke,t.count,t.x,t.y);
        }
        Serial.println("TOUCH_END"); traced=0; return;
    }
    if(line=="battery") {
        const player::BatteryModel &battery=power::battery();
        Serial.printf("BATTERY mv=%u percent=%d powered=%u full=%u usb_host=%u left_min=%u to_full_min=%u use_ma=%.0f charge_ma=%.0f\n",
            unsigned(battery.millivolts()),battery.shownPercent(),battery.powered(),battery.full(),power::usbHost(),
            battery.minutesLeft(),battery.minutesToFull(),battery.dischargeMa(),battery.chargeMa());
        return;
    }
    if(transfer==Transfer::Usb) return; // the card belongs to the computer until restart
    if(line=="wifi-on") { transferRequest=Transfer::Wifi; return; }
    if(line=="wifi-off") { if(transfer==Transfer::Wifi) transferExitRequested=true; return; }
    if(line=="usb-drive") { transferRequest=Transfer::Usb; return; }
    if(line.startsWith("usb-cancel ") || line.startsWith("usb-added ")) {
        usbTestAdded=line.startsWith("usb-added "); usbTestAt=millis()+1000*line.substring(line.indexOf(' ')+1).toInt();
        transferRequest=Transfer::Usb; return;
    }
    if(line=="rescan") { if(transfer==Transfer::None) rescanLibrary(); return; }
    if(line=="screen-off") {
        lastActivity=millis()-player::kGameScreenOffAfterMs; applyScreenPolicy(); return;
    }
    wakeScreen();
    if(line=="pause") sendAction(PAUSE);
    else if(line=="play") sendAction(RESUME);
    else if(line=="next") userStep(1);
    else if(line=="prev") userStep(-1);
    else if(line=="shuffle") toggleShuffle();
    else if(line.startsWith("seek ")) seekTo(uint32_t(line.substring(5).toInt())*1000);
    else if(line.startsWith("volume ")) { setVolumeLevel(uint8_t(line.substring(7).toInt())); ui::setVolume(volumeLevel); }
    else if(line=="games" || line=="school") { ui::showAppGroup(line=="school"); ui::showTab(ui::kApps); }
    else if(line=="playlists" || line=="queue" || line=="songs") {
        searching=false; searchQuery.clear();
        segment=line=="queue" ? ui::kQueue : line=="songs" ? ui::kSongs : ui::kPlaylists;
        openPlaylist=-1; populateBrowser(true); ui::showTab(ui::kLibrary);
    }
    else if(line=="search" || line.startsWith("search ")) {
        if(!booting && !tracks.empty()) {
            searching=true; segment=ui::kSongs; openPlaylist=-1;
            searchQuery=line.length()>7 ? line.substring(7).c_str() : "";
            populateBrowser(true); ui::showTab(ui::kLibrary); ui::setSearchText(searchQuery.c_str());
        }
    }
    else if(line.startsWith("open ")) openItem(size_t(line.substring(5).toInt()));
    else if(line.startsWith("menu ")) itemMenu(size_t(line.substring(5).toInt()));
    else if(line=="menu-close") ui::closeItemMenu();
    else if(line=="play-next") { ui::closeItemMenu(); menuAction(ui::MenuAction::PlayNext); }
    else if(line=="power-off") powerOff();
    else if(line=="restart") restart();
    else if(line=="sleep") goToSleep();
    else if(line=="power-menu") ui::openPowerMenu();
    else if(line.startsWith("app ")) openApp(size_t(line.substring(4).toInt()));
    else if(line=="app-close") closeApp();
    else if(line.startsWith("tap ")) {
        player::TouchSample sample{};
        int x=0,y=0;
        if(sscanf(line.c_str(),"tap %d %d",&x,&y)==2) {
            sample.points[0]={int16_t(x),int16_t(y)};
            sample.at=millis(); sample.count=1; xQueueSend(touchQueue,&sample,0);
            sample.count=0; xQueueSend(touchQueue,&sample,0);
        }
    }
    else if(line.startsWith("swipe ")) {
        player::TouchSample sample{};
        int x=0,y=0,to=0;
        if(sscanf(line.c_str(),"swipe %d %d %d",&x,&y,&to)==3) {
            sample.points[0]={int16_t(x),int16_t(y)}; sample.at=millis(); sample.count=1; xQueueSend(touchQueue,&sample,0);
            sample.points[0].x=int16_t(to); xQueueSend(touchQueue,&sample,0);
            sample.count=0; xQueueSend(touchQueue,&sample,0);
        }
    }
    else if(line=="app-back") { if(openGame && openGame->back) Serial.printf("APP_BACK %d\n",int(openGame->back())); }
    else if(line=="delete") { ui::closeItemMenu(); menuAction(ui::MenuAction::Delete); }
    else if(line=="files") ui::showTab(ui::kLibrary);
    else if(line=="add") ui::showTab(ui::kAdd);
    else if(line=="storage" || line=="info") ui::showTab(ui::kInfo);
    else if(line=="player") ui::showTab(ui::kPlayer);
    else if(line=="music" && transfer==Transfer::None) { populateBrowser(); ui::showTab(ui::kLibrary); }
    else if(line=="shot") {
        // Allocate/copy the diagnostic framebuffer only while taking a shot.
        screenPixels=static_cast<uint16_t*>(ps_calloc(240*320,2));
        if(!screenPixels) { Serial.println("FRAME_ERROR no framebuffer memory"); return; }
        refreshPlayer(); lv_obj_invalidate(lv_scr_act()); lv_refr_now(nullptr);
        Serial.println("FRAME_BEGIN 240 320 RGB565BE");
        Serial.write(reinterpret_cast<uint8_t*>(screenPixels),240*320*2); Serial.println("\nFRAME_END");
        free(screenPixels); screenPixels=nullptr;
    }
}
void setup() {
    power::latch();
    if(power::sleptTooLong()) power::off();
    pinMode(5,OUTPUT); digitalWrite(5,LOW); Serial.begin(115200);
    lastActivity=idleSince=millis();
    uiTaskHandle=xTaskGetCurrentTaskHandle();
    audioReady=audioBegin(uiTaskHandle);
    loadVolume();
    shuffleOn=prefs.getBool("shuffle",false);
    update::begin(prefs);
    settings=player::parseSettings(prefs.getString("settings","").c_str());
    ui::theme=settings.theme;
    games::host.loadBest=[](const char *id)->uint32_t{ return prefs.getUInt((String("g_")+id).c_str(),0); };
    games::host.saveBest=[](const char *id,uint32_t value){ bestKey=String("g_")+id; bestValue=value; };
    games::host.touchPoints=[](lv_point_t *out,size_t most)->size_t{
        const size_t count=std::min(most,size_t(touched.count));
        for(size_t i=0;i<count;++i) { out[i].x=touched.points[i].x; out[i].y=touched.points[i].y; }
        return count;
    };
    games::host.random=[]()->uint32_t{ return esp_random(); };
    games::host.setTitle=ui::setAppTitle;
    games::host.listFiles=[](const char *folder){
        std::vector<std::string> names;
        File dir=sdReady ? SD_MMC.open(folder) : File();
        if(dir && dir.isDirectory())
            for(File file=dir.openNextFile();file && names.size()<player::kMaxAppFiles;file=dir.openNextFile())
                if(!file.isDirectory()) names.push_back(file.name());
        dir.close();
        for(std::string &name : names) {
            if(name.size()<=5 || name.compare(name.size()-5,5,".part")) continue;
            const std::string draft=std::string(folder)+"/"+name, target=draft.substr(0,draft.size()-5);
            if(!SD_MMC.exists(target.c_str()) && SD_MMC.rename(draft.c_str(),target.c_str())) name.resize(name.size()-5);
        }
        return names;
    };
    games::host.readFile=[](const char *path,std::string &out,size_t most){
        if(!sdReady || !SD_MMC.exists(path)) return false;
        File file=SD_MMC.open(path);
        if(!file || file.isDirectory() || file.size()>most) return false;
        out.resize(file.size());
        return file.read(reinterpret_cast<uint8_t*>(&out[0]),out.size())==out.size();
    };
    games::host.writeFile=[](const char *path,const std::string &text){
        if(!sdReady) return false;
        const std::string target(path), draft=target+".part";
        for(size_t at=target.find('/',1);at!=std::string::npos;at=target.find('/',at+1)) {
            const std::string folder=target.substr(0,at);
            if(!SD_MMC.exists(folder.c_str())) SD_MMC.mkdir(folder.c_str());
        }
        File file=SD_MMC.open(draft.c_str(),FILE_WRITE);
        if(!file) return false;
        const bool written=file.write(reinterpret_cast<const uint8_t*>(text.data()),text.size())==text.size();
        file.close();
        if(!written) { SD_MMC.remove(draft.c_str()); return false; }
        SD_MMC.remove(path);
        return SD_MMC.rename(draft.c_str(),path);
    };
    power::begin(prefs.getFloat("use_ma",0),prefs.getFloat("charge_ma",0));
    touchQueue=xQueueCreate(32,sizeof(player::TouchSample));
    touchTrace=static_cast<TouchTrace*>(heap_caps_calloc(kTraceSize,sizeof(TouchTrace),MALLOC_CAP_SPIRAM));
    LCD_Init();
    TaskHandle_t touchTask=nullptr;
    xTaskCreatePinnedToCore(watchTouch,"touch",4096,nullptr,3,&touchTask,1);
    Touch_SetWakeTask(touchTask);
    Backlight_Init(); Set_Backlight(player::kBrightness);
    tracks.reserve(player::kMaxTracks);
    createUI(); // A visible UI before card scans or imports; no fixed USB wait.
    setupButtons();
    pinMode(21,OUTPUT); digitalWrite(21,HIGH); delay(10);
    sdReady=mountCard();
    if(sdReady) {
        applyCardChanges();
        scanStartedAt=millis();
        scanMusic("/Music"); // Prioritize songs before unrelated game/save folders.
        scanMusic("/");
        // One filesystem-stat pass; no repeated song hashes on normal boots.
        sdTotal=SD_MMC.totalBytes(); sdUsed=SD_MMC.usedBytes();
        if(tracks.empty()) {
            flashReady=LittleFS.begin(false); importSong();
            if(copiedSong) { tracks.push_back({importPath,true}); sdUsed=SD_MMC.usedBytes(); }
        } else importResult="Songs loaded from microSD.";
    } else { sdReady=false; importResult="microSD unavailable; no formatting performed."; }
    if(tracks.empty()) {
        if(!flashReady) flashReady=LittleFS.begin(false);
        if(flashReady && LittleFS.exists("/test.mp3")) tracks.push_back({"/test.mp3",false});
    }
    sortTracks(); loadPlaylists();
    lastPlayed=prefs.getString(kLastPlayedKey,"");
    const auto found=std::find_if(tracks.begin(),tracks.end(),[](const Track &track){return track.path==lastPlayed;});
    if(found!=tracks.end()) selectedTrack=found-tracks.begin();
    const bool resume=usbResume.magic==kUsbResumeMagic && esp_reset_reason()==ESP_RST_SW;
    usbResume.magic=0;
    const String resumePath=resume ? String(usbResume.path) : String();
    const auto resumed=std::find_if(tracks.begin(),tracks.end(),[&](const Track &track){return resume && track.path==resumePath;});
    const uint32_t savedPosition=found!=tracks.end() ? prefs.getUInt("position",0) : 0;
    if(prefs.isKey("position")) prefs.remove("position");
    booting=false; updateStorage();
    if(resumed!=tracks.end()) selectedTrack=resumed-tracks.begin();
    setSource(-1,selectedTrack);
    populateBrowser(true);
    if(resumed!=tracks.end()) startTrack(selectedTrack,usbResume.positionMs,false);
    else startTrack(selectedTrack,savedPosition,true);
    if(!audioReady) ui::setMessage("Audio task could not start.");
    readyMs=millis(); lastActivity=idleSince=readyMs;
    if(Serial) Serial.printf("UI_READY boot_ms=%u songs=%u cpu_mhz=%u\n",readyMs,unsigned(tracks.size()),getCpuFrequencyMhz());
}
void loop() {
    static uint32_t refreshedAt=0; static String command;
    static const bool reserved=command.reserve(128); (void)reserved;
    // Bound host input processing, so a noisy serial client cannot starve touch.
    for(unsigned read=0; read<64 && Serial.available(); ++read) {
        const char c=Serial.read();
        if(c=='\n') { command.trim(); serialCommand(command); command=""; }
        else if(c!='\r' && command.length()<128) command+=c;
    }
    serviceTransfer();
    if(millis()>=player::kUpdateConfirmMs) update::confirm(prefs);
    saveVolumeIfIdle();
    servicePower();
    advanceWhenDone();
    const bool buttonsPending=pollButtons() || power::pending();
    serviceIdleSleep(buttonsPending);
    applyScreenPolicy();
    uint32_t waitMs=player::kTouchFallbackMs;
    if(screenMode==player::ScreenMode::Off) {
        lv_indev_data_t ignored={}; readTouch(nullptr,&ignored);
    }
    if(screenMode!=player::ScreenMode::Off) {
        const bool moving=physicalTouch || lv_indev_get_scroll_obj(touchDevice);
        lv_timer_set_period(touchDevice->driver->read_timer,moving?player::kTouchUiMs:player::kTouchFallbackMs);
        if(uxQueueMessagesWaiting(touchQueue)) lv_timer_ready(touchDevice->driver->read_timer);
        if(millis()-refreshedAt>=player::kUiUpdateMs) { refreshedAt=millis(); refreshPlayer(); }
        lv_disp_t *display=lv_disp_get_default();
        if(display->inv_p || physicalTouch || lv_anim_count_running()) {
            lv_timer_resume(display->refr_timer);
            if(display->inv_p) lv_timer_ready(display->refr_timer);
        }
        waitMs=lv_timer_handler();
        if(display->inv_p) { // Input callbacks may just have created a dirty region.
            lv_timer_resume(display->refr_timer); lv_timer_ready(display->refr_timer);
            waitMs=lv_timer_handler();
        }
        if(!display->inv_p && !physicalTouch && !lv_anim_count_running()) lv_timer_pause(display->refr_timer);
        const uint32_t elapsed=millis()-refreshedAt;
        const uint32_t uiDelay=elapsed>=player::kUiUpdateMs?0:player::kUiUpdateMs-elapsed;
        if(waitMs>uiDelay) waitMs=uiDelay;
    }
    if(waitMs>player::kTouchFallbackMs) waitMs=player::kTouchFallbackMs;
    if(transfer!=Transfer::None && waitMs>100) waitMs=100; // progress text + timeouts
    if(buttonsPending && waitMs>10) waitMs=10;            // debounce / double-click timing
    if(volumeDirty && waitMs>100) waitMs=100;              // save the volume once it settles
    if(waitMs<1 || Serial.available()) waitMs=1;
    // Touch ISR wakes this wait immediately; no fixed 3 ms GUI polling loop.
    ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(waitMs));
}
