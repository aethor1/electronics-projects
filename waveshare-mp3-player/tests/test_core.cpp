#include "PlayerCore.h"
#include "TransferCore.h"
#include "ButtonCore.h"
#include "PlaybackCore.h"
#include "SearchCore.h"
#include "BatteryCore.h"
#include "SettingsCore.h"
#include "TouchCore.h"
#include "BatchedI2S.h"
#include "vendor/Display_ST7789.h"
#include <algorithm>
#include <assert.h>
#include <cmath>
#include <fstream>
#include <iostream>
#include <random>
#include <vector>

uint8_t Touch_Init() { return 1; }
struct MemorySource {
    std::vector<uint8_t> data;
    uint32_t pos=0, reads=0, seeks=0;
    uint32_t getPos() const { return pos; }
    uint32_t getSize() const { return data.size(); }
    uint32_t read(void *out,uint32_t size) {
        ++reads; uint32_t n=std::min<uint32_t>(size,data.size()-pos);
        memcpy(out,data.data()+pos,n); pos+=n; return n;
    }
    bool seek(int32_t where,int origin) {
        ++seeks; if(origin!=SEEK_SET || where<0 || uint32_t(where)>data.size()) return false;
        pos=where; return true;
    }
};
static void check(bool condition,const char *message) {
    if(!condition) { std::cerr<<"FAIL: "<<message<<'\n'; std::exit(1); }
}
static void testPolicy() {
    using namespace player;
    check(screenMode(14999,0,15000,30000)==ScreenMode::Awake,"screen remains awake before dim deadline");
    check(screenMode(15000,0,15000,30000)==ScreenMode::Dim,"screen dims at deadline");
    check(screenMode(30000,0,15000,30000)==ScreenMode::Off,"screen turns off at deadline");
    check(screenMode(999,UINT32_MAX-1000,1500,3000)==ScreenMode::Dim,"inactivity handles millis wrap");
    for(unsigned p=0;p<=255;++p) check(backlightDuty(p)<=1023,"PWM never overflows 10-bit range");
    check(backlightDuty(0)==0 && backlightDuty(100)==1023,"PWM endpoints");
    WakeGesture gate;
    check(!gate.filter(true,true),"wake press suppressed");
    check(!gate.filter(true,false),"held wake press suppressed");
    check(!gate.filter(false,false),"wake release suppressed");
    check(gate.filter(true,false),"next independent press delivered");
}
static void testTags() {
    using namespace player;
    uint8_t h[10]={'I','D','3',4,0,0,0,0,1,0}; uint32_t next=0;
    check(leadingTag(h,10,1000,0,next)==TagResult::Valid && next==138,"ID3v2.4 synchsafe size");
    h[5]=0x10;
    check(leadingTag(h,10,1000,20,next)==TagResult::Valid && next==168,"footer and nonzero tag position");
    h[6]=0x80; check(leadingTag(h,10,1000,0,next)==TagResult::Invalid,"non-synchsafe tag rejected");
    h[6]=0; check(leadingTag(h,10,100,0,next)==TagResult::Invalid,"truncated tag rejected");
    check(leadingTag(h,5,1000,0,next)==TagResult::Invalid,"short ID3 header rejected");
    h[3]=3; h[5]=0;
    check(leadingTag(h,10,1000,0,next)==TagResult::Valid && next==138,"ID3v2.3 size");
    h[3]=2; check(leadingTag(h,10,1000,0,next)==TagResult::Valid,"ID3v2.2 header");
    h[0]='x'; check(leadingTag(h,10,1000,0,next)==TagResult::None,"untagged MP3 untouched");
}
static void testReadAhead() {
    std::mt19937 random(7241);
    MemorySource source; source.data.resize(100003);
    for(auto &byte:source.data) byte=random();
    uint8_t storage[16384]; player::ReadAhead<MemorySource> reader(source,storage,sizeof(storage));
    for(unsigned i=0;i<12000;++i) {
        uint32_t target=random()%(source.data.size()+1);
        check(reader.seek(target,SEEK_SET),"random seek accepted");
        const uint32_t amount=random()%3000; std::vector<uint8_t> out(amount);
        const uint32_t count=reader.read(out.data(),amount);
        check(count==std::min<uint32_t>(amount,source.data.size()-target),"read length at EOF");
        check(std::equal(out.begin(),out.begin()+count,source.data.begin()+target),"random reads preserve bytes");
        check(reader.position()==target+count,"logical position ignores prefetch");
    }
    check(!reader.seek(-1,SEEK_SET),"negative seek rejected");
    check(!reader.seek(1,12345),"invalid seek origin rejected");
    check(reader.seek(-7,SEEK_END),"relative end seek");
    check(reader.seek(-3,SEEK_CUR),"relative current seek");
    source.pos=900;
    player::ReadAhead<MemorySource> afterTag(source,storage,sizeof(storage));
    check(afterTag.seek(0,SEEK_SET) && source.pos==0,"empty cache must not fake a seek");
    source.pos=0; source.reads=0;
    player::ReadAhead<MemorySource> sequential(source,storage,sizeof(storage));
    std::vector<uint8_t> out(source.data.size());
    for(size_t i=0;i<out.size();++i) check(sequential.read(&out[i],1)==1,"byte-wise reader");
    check(out==source.data && source.reads==7,"100003 one-byte reads use seven source reads");
    std::cout<<"read_ahead_source_calls="<<source.reads<<" for_bytes="<<out.size()<<'\n';
}
static void testBatch() {
    std::mt19937 random(3999);
    player::PcmBatch<256> batch; std::vector<uint8_t> result,expected;
    size_t calls=0;
    auto writer=[&](const uint8_t *data,size_t bytes) {
        ++calls; size_t n=std::min<size_t>(bytes,(random()%80)*4);
        result.insert(result.end(),data,data+n); return n;
    };
    for(unsigned i=0;i<200003;++i) {
        const uint32_t frame=random();
        const auto *bytes=reinterpret_cast<const uint8_t*>(&frame);
        expected.insert(expected.end(),bytes,bytes+4);
        while(!batch.push(frame,writer)) check(!batch.failed(),"valid short writes do not fail");
    }
    while(!batch.drain(writer)) check(!batch.failed(),"partial tail makes progress");
    check(result==expected,"PCM bytes identical under random short writes and backpressure");
    player::PcmBatch<1> bad;
    check(bad.push(1,writer),"first sample staged");
    check(!bad.push(2,[](const uint8_t*,size_t){return size_t(3);}) && bad.failed(),"misaligned sink write rejected");
    std::cout<<"partial_pcm_write_calls="<<calls<<" frames="<<expected.size()/4<<'\n';
}
static void testPcm() {
    std::mt19937 random(491);
    for(unsigned i=0;i<300000;++i) {
        int16_t l=random(),r=random(); const int16_t originalLeft=l, originalRight=r;
        uint8_t gain=random(); bool mono=random()&1;
        auto ref=[&](int32_t sample) { int32_t n=(sample*gain)>>6; return uint16_t(std::max(-32767,std::min(32767,n))); };
        if(mono) { const int16_t m=(int32_t(l)+r)>>1; l=r=m; }
        const uint32_t expected=(uint32_t(ref(r))<<16)|ref(l);
        // Old Q6 gain g == Q12 gain g*64: same bits, same saturation, same mono mix.
        check(player::packPcm(originalLeft,originalRight,uint16_t(gain*64),mono)==expected,"Q12 gain matches the Q6 baseline bit for bit");
    }
    for(unsigned i=0;i<100000;++i) {
        const int16_t s=random(); const uint16_t g=random()%(player::kUnityGainQ12+1);
        const int32_t a=player::amplify(s,g);
        check(std::abs(a)<=std::abs(int32_t(s)) && std::abs(a)<=32767,"gain <= unity never boosts or clips");
    }
    check(player::amplify(-32768,player::kUnityGainQ12)==-32767 && player::amplify(12345,player::kUnityGainQ12)==12345,"unity is transparent (symmetric clamp)");
}
static void testVolume() {
    using namespace player;
    for(uint16_t max : {kSpeakerMaxGainQ12,kEarbudMaxGainQ12,kUnityGainQ12}) {
        check(volumeGainQ12(0,max)==0 && volumeGainQ12(100,max)==max,"curve endpoints");
        for(unsigned v=1;v<=100;++v) check(volumeGainQ12(v,max)>=volumeGainQ12(v-1,max),"curve never decreases");
        for(unsigned v=101;v<=255;++v) check(volumeGainQ12(v,max)==max,"levels above 100 clamp to the max");
    }
    auto dB=[](double a,double b){ return 20*std::log10(a/b); };
    check(std::fabs(dB(volumeGainQ12(kSpeakerDefaultVolume,kSpeakerMaxGainQ12),5*64))<0.25,"speaker default = old 5/64 loudness");
    check(std::fabs(dB(volumeGainQ12(kEarbudDefaultVolume,kEarbudMaxGainQ12),44))<0.1,"earbud default loudness");
    check(kEarbudMaxGainQ12==226,"earbud cap is 3 dB above 2.5/64 for the bridged mono jack");
    check(kSpeakerMaxGainQ12<=kUnityGainQ12,"speaker never above unity");
    check(std::fabs(dB(volumeGainQ12(50,4096),4096)+18.06)<0.1,"half volume is about -18 dB");
    BatchedI2S output;
    check(output.gainQ12()==volumeGainQ12(kDefaultVolume,kMaxGainQ12),"adapter starts at the build default");
    output.setVolume(255); check(output.gainQ12()==kMaxGainQ12,"adapter clamps to this build's cap");
    check(!output.SetGain(4.0f) && output.gainQ12()==kMaxGainQ12,"library SetGain cannot bypass the cap");
    char artist[32], title[32];
    splitTrackName("TLC - No Scrubs",artist,sizeof(artist),title,sizeof(title));
    check(!strcmp(artist,"TLC") && !strcmp(title,"No Scrubs"),"artist - title split");
    splitTrackName("Intro",artist,sizeof(artist),title,sizeof(title));
    check(!artist[0] && !strcmp(title,"Intro"),"no dash: all title");
    splitTrackName(" - x",artist,sizeof(artist),title,sizeof(title));
    check(!artist[0] && !strcmp(title," - x"),"leading dash is not an artist");
    std::cout<<"volume_default_gain_q12="<<volumeGainQ12(kDefaultVolume,kMaxGainQ12)<<" max_q12="<<kMaxGainQ12<<'\n';
}
static void testActualAudioOutput() {
    pcmBytes.clear(); writeCalls=installs=uninstalls=0; writeLimit=SIZE_MAX;
    std::vector<uint8_t> expected;
    {
        BatchedI2S output; check(output.begin(),"actual I2S adapter starts");
        check(lastPins.mck_io_num==I2S_PIN_NO_CHANGE && lastPins.bck_io_num==48 && lastPins.ws_io_num==38 && lastPins.data_out_num==47,"known pinout and no MCLK");
        for(unsigned i=0;i<44100;++i) {
            if(i%player::kPcmSliceFrames==0) output.beginSlice();
            int16_t sample[2]={int16_t(i*17),int16_t(-int(i*11))};
            const uint32_t packed=player::packPcm(sample[0],sample[1],output.gainQ12(),player::kMonoOutput);
            const auto *bytes=reinterpret_cast<const uint8_t*>(&packed); expected.insert(expected.end(),bytes,bytes+4);
            check(output.ConsumeSample(sample),"actual audio accepts a valid slice");
        }
        output.flush(); check(pcmBytes==expected,"actual I2S adapter emits exact expected PCM");
        check(writeCalls==173,"one second at 44.1 kHz uses 173 batched writes rather than 44100");
        check(output.pause(true) && !i2sActive,"pause stops I2S clocks");
        check(output.pause(false) && i2sActive,"resume restarts I2S clocks");
        output.stop(); check(output.begin() && installs==1,"track restart reuses driver allocation");
        pcmBytes.clear(); output.beginSlice();
        int16_t quantumSample[2]={1024,-512};
        for(unsigned i=0;i<player::kPcmSliceFrames;++i)
            check(output.ConsumeSample(quantumSample),"slice accepts its exact frame budget");
        check(!output.ConsumeSample(quantumSample),"full slice yields to command handling");
        output.beginSlice(); check(output.ConsumeSample(quantumSample),"unaccepted sample retried in next slice");
        output.flush(); check(pcmBytes.size()==(player::kPcmSliceFrames+1)*4,"slice boundary loses or duplicates no PCM");
        output.stop(); check(output.begin(),"output restart before error injection");
        output.beginSlice(); mockWriteError=true;
        int16_t sample[2]={1,2};
        for(unsigned i=0;i<257;++i) output.ConsumeSample(sample);
        check(output.failed(),"write failures propagated"); mockWriteError=false;
    }
    check(uninstalls==1,"driver released once at shutdown");
    std::cout<<"i2s_writes_per_44100_frames=173 baseline=44100\n";
}
static void testActualLcd() {
    LCD_Init();
    bool endianFixed=false;
    for(size_t i=0;i+2<wireBytes.size();++i)
        if(!wireBytes[i].data && wireBytes[i].value==0xB0 && wireBytes[i+2].value==0xE0) endianFixed=true;
    check(endianFixed,"verified RGB565 byte-order correction retained");
    wireBytes.clear(); transactions=0;
    uint16_t pixels[4]={0x3412,0x7856,0xbc9a,0xf0de};
    LCD_addWindow(12,300,13,301,pixels);
    const uint8_t expected[]={0x2A,0,12,0,13,0x2B,1,44,1,45,0x2C,0x12,0x34,0x56,0x78,0x9a,0xbc,0xde,0xf0};
    check(transactions==1 && wireBytes.size()==sizeof(expected),"one SPI transaction per rectangle");
    for(size_t i=0;i<sizeof(expected);++i) check(wireBytes[i].value==expected[i],"LCD window coordinates and pixel byte order");
    check(!wireBytes[0].data && !wireBytes[5].data && !wireBytes[10].data,"LCD commands use command mode");
    const size_t before=wireBytes.size(); LCD_addWindow(0,0,240,319,pixels);
    check(wireBytes.size()==before,"invalid rectangles emit nothing");
    Set_Backlight(100); check(pwmDuty==1023,"actual backlight full-scale value");
    LCD_SetSleep(true); check(pwmDuty==0,"sleep turns backlight fully off");
    const uint32_t at=mockTime; LCD_SetSleep(false);
    check(mockTime-at>=120,"LCD wake honors stabilization delay");
    std::cout<<"lcd_transactions_per_rect=1 baseline=12\n";
}
static void testTransfer() {
    using namespace player;
    check(sanitizeUploadName("Malcolm Todd - Chest Pain.mp3")=="Malcolm Todd - Chest Pain.mp3","plain names unchanged");
    check(sanitizeUploadName("a/b\\c:d*e?.MP3")=="c_d_e_.mp3","paths stripped, FAT-illegal chars replaced");
    check(sanitizeUploadName("Beyonc\xc3\xa9.mp3")=="Beyonc__.mp3","each non-ASCII byte becomes one underscore");
    check(sanitizeUploadName("  ..song.. .mp3")=="song.mp3","leading/trailing spaces and dots trimmed");
    check(sanitizeUploadName(".mp3")=="song.mp3" && sanitizeUploadName("")=="song.mp3","empty names get a default");
    check(sanitizeUploadName(std::string(200,'x')+".mp3").size()==100,"long names capped at 96+4 bytes");
    check(sanitizeUploadName("track.wav")=="track.wav.mp3","non-MP3 extension kept inside the stem");
    const std::string once=sanitizeUploadName("We\xe2\x80\x99re \"Live\" | 2024.mp3");
    check(sanitizeUploadName(once)==once,"sanitizing is idempotent (Mac and player agree)");
    check(hasMp3Extension("x.Mp3") && !hasMp3Extension("x.mp4") && !hasMp3Extension("mp3"),"extension check");
    check(numberedName("Song.mp3",1)=="Song.mp3" && numberedName("Song.mp3",3)=="Song (3).mp3","collision names");
    check(wifiQrPayload("Addy's MP3-Player","whyisadityasupercool")=="WIFI:T:WPA;S:Addy's MP3-Player;P:whyisadityasupercool;;","Wi-Fi QR payload");
    check(wifiQrEscape("a;b,c:d\"e\\")=="a\\;b\\,c\\:d\\\"e\\\\","Wi-Fi QR escaping");
    check(jsonEscape("a\"b\\c\n")=="a\\\"b\\\\c\\u000a","JSON escaping");
    check(!sessionExpired(299999,0,300000) && sessionExpired(300000,0,300000),"5 minute idle timeout");
    check(sessionExpired(1000,UINT32_MAX-298999,300000),"idle timeout handles millis wrap");
    check(sessionSecondsLeft(0,0,300000)==300 && sessionSecondsLeft(299001,0,300000)==1,"countdown rounds up");
}
static void testButtons() {
    using namespace player;
    const ButtonTiming t{25,350,700};
    auto run=[&](ButtonGesture &b,std::vector<std::pair<uint32_t,bool>> edges,uint32_t until){
        std::vector<ButtonEvent> events; bool level=false; size_t next=0;
        for(uint32_t now=0;now<=until;now+=5) {
            while(next<edges.size() && edges[next].first<=now) level=edges[next++].second;
            const ButtonEvent e=b.update(level,now); if(e!=ButtonEvent::None) events.push_back(e);
        }
        return events;
    };
    { ButtonGesture b(t); auto e=run(b,{{100,true},{200,false}},1200);
      check(e.size()==1 && e[0]==ButtonEvent::Single,"single click after double window"); }
    { ButtonGesture b(t); auto e=run(b,{{100,true},{180,false},{300,true},{380,false}},1500);
      check(e.size()==1 && e[0]==ButtonEvent::Double,"double click"); }
    { ButtonGesture b(t); auto e=run(b,{{100,true},{1000,false}},2000);
      check(e.size()==1 && e[0]==ButtonEvent::Long,"long press, release ignored"); }
    { ButtonGesture b(t); auto e=run(b,{{100,true},{105,false},{110,true},{115,false},{120,true},{220,false}},1200);
      check(e.size()==1 && e[0]==ButtonEvent::Single,"contact bounce debounced"); }
    { ButtonGesture b(t,true); auto e=run(b,{{100,true},{200,false},{300,true},{400,false}},1200);
      check(e.size()==2 && e[0]==ButtonEvent::Single && e[1]==ButtonEvent::Single,"immediate-single mode"); }
    { ButtonGesture b(t); auto e=run(b,{{100,true},{180,false},{800,true},{880,false}},2000);
      check(e.size()==2 && e[0]==ButtonEvent::Single && e[1]==ButtonEvent::Single,"slow clicks are two singles"); }
    { const ButtonTiming rep{25,300,700,200};
      ButtonGesture b(rep);
      auto e=run(b,{{100,true},{1300,false}},2000);
      check(e.size()==3 && e[0]==ButtonEvent::Long && e[1]==ButtonEvent::Long && e[2]==ButtonEvent::Long,"hold repeats at repeatMs and release emits no single"); }
    { const ButtonTiming rep{25,300,700,200};
      ButtonGesture b(rep,false,false);
      check(!b.armed() && !b.pending(),"unarmed button does not keep loop busy");
      auto e=run(b,{{0,true},{1500,false},{1505,true},{1510,false},{1600,true},{1680,false}},2500);
      check(b.armed() && e.size()==1 && e[0]==ButtonEvent::Single,"held during boot is ignored until released, bounce ignored, next click works"); }
    { const ButtonTiming pwr{25,300,1000};
      ButtonGesture b(pwr,true,false);
      auto e=run(b,{{0,true},{1200,false},{1400,true},{1500,false}},2000);
      check(e.size()==1 && e[0]==ButtonEvent::Single,"power button held during boot does not sleep until released and pressed again"); }
    { check(kIdleSleepMs==10UL*60UL*1000UL,"idle sleep timeout is 10 minutes");
      check(!shouldIdleSleep(kIdleSleepMs-1,0,kIdleSleepMs,false,false,false),"does not sleep before idle deadline");
      check(shouldIdleSleep(kIdleSleepMs,0,kIdleSleepMs,false,false,false),"sleeps at idle deadline when idle");
      check(!shouldIdleSleep(kIdleSleepMs+5000,0,kIdleSleepMs,true,false,false),"never sleeps while playing");
      check(!shouldIdleSleep(kIdleSleepMs+5000,0,kIdleSleepMs,false,true,false),"never sleeps during transfer");
      check(!shouldIdleSleep(kIdleSleepMs+5000,0,kIdleSleepMs,false,false,true),"never sleeps with USB host");
      const uint32_t start=UINT32_MAX-1000;
      check(!shouldIdleSleep(uint32_t(start+kIdleSleepMs-1),start,kIdleSleepMs,false,false,false),"idle sleep before wraparound deadline");
      check(shouldIdleSleep(uint32_t(start+kIdleSleepMs),start,kIdleSleepMs,false,false,false),"idle sleep handles millis wrap"); }
    { check(kButtonAPin==43 && kButtonASingle==ButtonAction::VolumeDown && kButtonADouble==ButtonAction::Previous && kButtonALong==ButtonAction::VolumeDown,"GPIO43 button mapping");
      check(kButtonBPin==44 && kButtonBSingle==ButtonAction::VolumeUp && kButtonBDouble==ButtonAction::Next && kButtonBLong==ButtonAction::VolumeUp,"GPIO44 button mapping");
      check(kButtonBootPin==0 && kButtonBootSingle==ButtonAction::VolumeUp && kButtonBootDouble==ButtonAction::Next && kButtonBootHold==ButtonAction::VolumeDown,"BOOT button mapping"); }
}
static std::vector<uint8_t> xingSong(unsigned frames,bool toc) {
    const unsigned size=384;
    std::vector<uint8_t> song(size*(frames+1));
    for(unsigned i=0;i<=frames;++i) {
        uint8_t *h=&song[i*size]; h[0]=0xFF; h[1]=0xFB; h[2]=0x94; h[3]=0x00;
    }
    uint8_t *tag=&song[4+32];
    memcpy(tag,"Xing",4); tag[7]=toc?7:3;
    auto put=[&](uint8_t *p,uint32_t v){ p[0]=v>>24; p[1]=v>>16; p[2]=v>>8; p[3]=v; };
    put(tag+8,frames); put(tag+12,uint32_t(song.size()));
    if(toc) for(int i=0;i<100;++i) tag[16+i]=uint8_t(i*256/100);
    return song;
}
static void testSongInfo() {
    using namespace player;
    for(bool toc : {false,true}) {
        const auto song=xingSong(1000,toc);
        const Mp3Info info=readMp3Info(song.data(),4096,5000,uint32_t(5000+song.size()));
        check(info.durationMs==24000 && info.audioStart==5000 && info.hasToc==toc,"Xing duration and table");
        check(mp3OffsetAt(info,0)==5000,"seek to zero lands on the first frame");
        uint32_t last=0;
        for(uint32_t ms=0;ms<=30000;ms+=37) {
            const uint32_t at=mp3OffsetAt(info,ms);
            check(at>=last && at<5000+song.size(),"seek offsets rise and stay inside the file"); last=at;
            const double wanted=5000+double(song.size())*std::min<uint32_t>(ms,23999)/24000;
            check(std::fabs(at-wanted)<song.size()*0.011,"seek lands within about 1 percent");
        }
    }
    auto song=xingSong(100,false);
    Mp3Frame frame;
    check(findMp3Frame(song.data()+200,4000,frame)==184 && frame.sampleRate==48000 && frame.bitrate==128000,"frame search re-aligns after a jump");
    memcpy(&song[36],"none",4);
    check(readMp3Info(song.data(),4096,0,uint32_t(song.size())).durationMs==song.size()*8000/128000,"constant bitrate estimate without a Xing tag");
    const std::vector<uint8_t> junk(4096,0x55);
    check(readMp3Info(junk.data(),junk.size(),0,4096).durationMs==0,"no frame means unknown length");
    check(readMp3Info(junk.data(),0,0,0).durationMs==0,"empty read is harmless");
}
static void testNames() {
    using namespace player;
    check(displayText("\xc3\xa9\xc3\xa8\xc3\xbb\xc3\x89 \xe2\x98\x85 \xe2\x99\xa5 \xe2\x80\x99")=="eeuE * <3 '","accents and symbols the font lacks");
    check(displayText("\xc3")=="" && displayText("a\xe2\x98")=="a","cut-off UTF-8 is dropped safely");
    for(uint32_t c=0xC0;c<=0xFF;++c) {
        const char text[]={char(0xC0|(c>>6)),char(0x80|(c&0x3F)),0};
        const std::string shown=displayText(text);
        check(!shown.empty() && shown[0]>=0x20 && shown[0]<0x7F,"every Latin-1 letter maps to ASCII");
    }
    TrackNames n=trackNames("/Music/Arctic Monkeys/505.mp3");
    check(n.artist=="Arctic Monkeys" && n.title=="505","artist from the folder");
    n=trackNames("/Music/TLC - No Scrubs.mp3");
    check(n.artist=="TLC" && n.title=="No Scrubs","artist from the file name");
    n=trackNames("/Music/TLC/TLC - No Scrubs.MP3");
    check(n.artist=="TLC" && n.title=="No Scrubs","folder artist not repeated");
    n=trackNames("/Music/Intro.mp3");
    check(n.artist.empty() && n.title=="Intro","unknown artist stays empty");
    check(trackNames("").title.empty(),"no song");
    check(m3uTrackPath("../Music/SZA/Good Days.mp3\r\n","/Playlists")=="/Music/SZA/Good Days.mp3","relative playlist entry");
    check(m3uTrackPath("\xEF\xBB\xBF/Music/a.mp3","/Playlists")=="/Music/a.mp3","byte order mark");
    check(m3uTrackPath("D:\\Music\\a.mp3","/Playlists")=="/Music/a.mp3","Windows playlist entry");
    check(m3uTrackPath("#EXTM3U","/Playlists").empty() && m3uTrackPath("  ","/Playlists").empty(),"comments and blanks skipped");
    check(m3uTrackPath("../../../x.mp3","/Playlists")=="/x.mp3","cannot climb above the card");
}
static void testOrder() {
    using namespace player;
    PlayOrder order;
    order.reset(5,3,false,1);
    check(order.step(1)==4 && order.step(1)==0 && order.step(-1)==4,"plain order wraps both ways");
    for(uint32_t seed=0;seed<200;++seed) {
        order.reset(172,seed%172,true,seed);
        check(order.position()==seed%172,"shuffle keeps the current song");
        std::vector<bool> seen(172); seen[order.position()]=true;
        for(int i=1;i<172;++i) { const size_t at=order.step(1); check(!seen[at],"no repeats in one shuffle pass"); seen[at]=true; }
        const size_t last=order.position(); order.step(-1);
        check(order.step(1)==last,"previous then next returns");
    }
    order.reset(0,0,true,1); check(order.step(1)==0 && order.position()==0,"empty library");
    order.reset(1,0,true,1); check(order.step(1)==0 && order.step(-1)==0,"single song");
}
static void testBattery() {
    using namespace player;
    float last=-1;
    for(int mv=3000;mv<=4300;++mv) { const float p=lipoPercent(float(mv)); check(p>=last && p>=0 && p<=100,"percent rises with voltage"); last=p; }
    uint32_t now=0;
    auto run=[&](BatteryModel &b,float mv,bool host,uint32_t ms){ for(uint32_t end=now+ms;now<end;now+=2000) b.update(now,mv,host); };
    { BatteryModel b; run(b,3840,false,60000);
      check(!b.powered() && b.shownPercent()>=48 && b.shownPercent()<=56,"half charge on battery");
      const unsigned left=b.minutesLeft(); check(left>600 && left<900,"time left uses the default 120 mA");
      run(b,3930,false,30000); check(b.powered(),"wall charger seen as a voltage step");
      const int before=b.shownPercent(); check(before>=48 && before<=58,"percent does not jump when charging starts");
      check(b.minutesToFull()>60 && b.minutesToFull()<180,"time to full is sensible");
      run(b,3840,false,30000); check(!b.powered(),"unplugging seen as a voltage drop"); }
    { BatteryModel b; run(b,3900,true,20000); check(b.powered(),"computer USB means charging");
      run(b,3830,false,20000); check(!b.powered(),"computer unplugged"); }
    { BatteryModel b; run(b,3290,false,10000); check(!b.empty(),"a short dip does not shut down");
      run(b,3600,false,30000); check(!b.empty(),"recovery clears the timer");
      run(b,3250,false,40000); check(b.empty() && b.low(),"a sustained low voltage shuts down"); }
    { BatteryModel b; run(b,2850,false,40000); check(b.empty(),"a badly drained pack still shuts down"); }
    { BatteryModel b; run(b,200,false,120000); check(!b.empty(),"no pack connected never shuts down"); }
    { BatteryModel b; run(b,3250,true,60000); check(!b.empty(),"never shuts down on USB power"); }
    { BatteryModel b; run(b,3800,true,20000); run(b,4190,true,4*3600000); check(b.full() && b.shownPercent()==100 && b.minutesToFull()==0,"reaches full while charging"); }
    { BatteryModel b; now=UINT32_MAX-30000; for(int i=0;i<60;++i,now+=2000) b.update(now,3840,false); check(!b.empty() && !b.powered(),"handles millis wrap"); now=0; }
    { BatteryModel b; float mv=4100; for(int i=0;i<9*1800;++i,now+=2000) { mv-=0.03f; b.update(now,mv,false); }
      check(b.takeLearned() && !b.takeLearned(),"learns the real drain once per save");
      check(b.dischargeMa()>=30 && b.dischargeMa()<=500,"learned drain stays plausible");
      BatteryModel c; c.setLearned(5,9000); check(c.dischargeMa()==120 && c.chargeMa()==1200,"bad saved values ignored"); }
    char text[24];
    auto shown=[&](unsigned m){ batteryTimeText(text,sizeof(text),m); return std::string(text); };
    check(shown(7)=="7 min" && shown(43)=="45 min" && shown(60)=="1 h" && shown(134)=="2 h 15 min" && shown(1423)=="24 h","time text");
}
static void testSettings() {
    using namespace player;
    const Settings none=parseSettings("");
    check(!none.queue && !none.remove && !none.hasApps && none.theme.accent==ui::Theme().accent,"empty settings are the defaults");
    const Settings s=parseSettings("\xEF\xBB\xBFqueue=1\r\ndelete=1\r\n# color.ink=000000\napps=chess,,flappy\ncolor.accent=00ff7A\ncolor.body=12345\ncolor.ink=zzzzzz\ncolor.nope=111111\njunk\nfuture=9");
    check(s.queue && s.remove && s.hasApps && s.apps.size()==2 && s.apps[1]=="flappy","switches and app order");
    check(s.theme.accent==0x00FF7A && s.theme.body==ui::Theme().body && s.theme.ink==ui::Theme().ink,"good colours used, bad ones ignored");
    check(parseSettings("apps=").hasApps && parseSettings("apps=").apps.empty(),"no apps installed");
    const std::string sha(64,'a');
    const UpdateInfo u=parseUpdate("version=1.0.1\nsize=1404141\nsha256="+sha+"\n");
    check(u.valid(0x300000) && u.version=="1.0.1" && u.size==1404141,"update file");
    check(!parseUpdate("version=1.0.1\nsize=9999999\nsha256="+sha).valid(0x300000),"oversized update refused");
    check(!parseUpdate("version=1.0.1\nsize=1404141\nsha256=XYZ").valid(0x300000) && !parseUpdate("").valid(0x300000),"damaged update file refused");
}
static void testTouch() {
    player::TouchFilter filter(45);
    player::TouchSample out;
    uint16_t x[2]={100,500}, y[2]={50,400};
    check(!filter.update(x,y,0,0,out) && !filter.down(),"no finger, no sample");
    check(filter.update(x,y,2,10,out) && out.count==2 && out.points[0].x==100 && out.points[1].x==239 && out.points[1].y==319,"press with clamped edges");
    check(!filter.update(x,y,0,50,out) && filter.down(),"a missed report is not a release");
    y[0]=80; check(filter.update(x,y,1,54,out) && out.points[0].y==80,"movement continues after a missed report");
    check(!filter.update(x,y,0,98,out) && filter.update(x,y,0,99,out) && out.count==0 && !filter.down(),"one release after the hold time");
    check(!filter.update(x,y,0,200,out),"release is reported once");
    check(filter.update(x,y,1,UINT32_MAX-5,out) && !filter.update(x,y,0,20,out) && filter.update(x,y,0,40,out),"clock wrap");
}
static void testSearch() {
    using namespace player;
    const std::vector<TrackNames> library = {
        {"Beyonc\xc3\xa9", "Halo"},
        {"Dua Lipa", "Don't Start Now"},
        {"A$AP Rocky", "Praise The Lord"},
        {"TLC", "No Scrubs"},
        {"Arctic Monkeys", "505"},
        {"Chef", "Pineapple"},
        {"Baker", "Apple Pie"},
        {"Drake", "Hotline Bling"},
        {"Pop", "Drake Song"},
    };
    auto at = [&](size_t i) -> const TrackNames & { return library[i]; };
    auto hits = [&](const std::string &q) { return searchSongs(library.size(), q, at); };
    check(hits("beyonce") == std::vector<uint16_t>({0}), "beyonce finds accented Beyonce");
    check(hits("BEYONC\xc3\x89") == std::vector<uint16_t>({0}), "BEYONCE accented finds Beyonce");
    check(hits("dont") == std::vector<uint16_t>({1}), "dont finds Don't Start Now");
    check(hits("asap") == std::vector<uint16_t>({2}), "asap finds A$AP Rocky");
    check(hits("tlc scrubs") == std::vector<uint16_t>({3}), "tlc scrubs finds TLC / No Scrubs");
    check(hits("scrubs tlc") == std::vector<uint16_t>({3}), "scrubs tlc finds TLC / No Scrubs");
    check(hits("505") == std::vector<uint16_t>({4}), "505 finds 505");
    check(hits("zzz").empty(), "zzz finds none");
    check(hits("apple") == std::vector<uint16_t>({6, 5}), "Apple Pie ranks before Pineapple");
    check(hits("drake") == std::vector<uint16_t>({8, 7}), "title prefix ranks before artist match");
    std::vector<uint16_t> all;
    for (size_t i = 0; i < library.size(); ++i) all.push_back(uint16_t(i));
    check(hits("") == all && hits("   ") == all && hits("!!!") == all, "empty and punctuation-only queries return all songs in order");
    check(searchSongs(0, "a", at).empty() && searchSongs(0, "", at).empty(), "empty library");
    std::vector<TrackNames> big(512);
    for (size_t i = 0; i < big.size(); ++i) big[i] = {"Artist " + std::to_string(i), "Song " + std::to_string(i)};
    const auto bigAll = searchSongs(big.size(), "", [&](size_t i) { return big[i]; });
    check(bigAll.size() == 512 && bigAll.front() == 0 && bigAll.back() == 511, "512 songs empty query");
    const auto bigHit = searchSongs(big.size(), "511", [&](size_t i) { return big[i]; });
    check(bigHit == std::vector<uint16_t>({511}), "512 songs returns original index");
}
int main() {
    testPolicy(); testTags(); testReadAhead(); testBatch(); testPcm(); testVolume(); testActualAudioOutput(); testActualLcd(); testTransfer(); testButtons();
    testSongInfo(); testNames(); testOrder(); testBattery(); testSettings(); testTouch(); testSearch();
    std::cout<<"PASS: core, PCM fidelity, volume curve/cap, short writes, I2S lifecycle, ID3 bounds, read-ahead, sleep/wake, LCD protocol, upload names, buttons, seek, names, shuffle, battery, settings, touch, search\n";
}
