#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <atomic>
#include "encode.hpp"
#include "stream.hpp"

namespace CTRPluginFramework {
static Video video;
static Stream stream;
static Config cfg;
static Canvas frame;
static std::atomic<int> pending{0};
static std::atomic<bool> exiting{false};
static bool network;
alignas(4096) static unsigned char socBuffer[0x40000];

void PatchProcess(FwkSettings &) {}
void OnProcessExit() { exiting = true; }

static bool sample(const Screen &screen) {
    const int bit = screen.IsTop ? 1 : 2;
    if (pending.load() & bit) {
        frame.capture(cfg.layout,screen.IsTop,[&](int x,int y,unsigned char *dst) {
            Color c;
            screen.ReadPixel(x,y,c);
            dst[0]=c.r;
            dst[1]=c.g;
            dst[2]=c.b;
        });
        pending.fetch_and(~bit);
    }
    return true;
}

static bool load() {
    File file("/DSAirPlay.bin",File::READ);
    return file.IsOpen() && file.GetSize()==sizeof cfg &&
        file.Read(&cfg,sizeof cfg)==0 && cfg.valid();
}

int main() {
    if (!load()) {
        OSD::Notify("Run DSAirPlay settings first");
        return 0;
    }
    if (!System::IsNew3DS()) {
        OSD::Notify("Requires a New 3DS");
        return 1;
    }
    frame.reset(cfg.layout,cfg.video);
    auto compressor=cfg.video?nullptr:tjInitCompress();
    if (!cfg.video && !compressor) return 1;
    OSD::Run(sample);
    OSD::Notify("DSAirPlay: L+R+Down to cast");
    bool active=false, held=false, waiting=false, playing=false, fetched=false;
    u64 next=0, started=0, playTime=0, report=0;
    int sent=0;
    auto stop=[&](const char *reason) {
        pending.store(0);
        active=waiting=playing=fetched=false;
        stream.stop();
        video.stop();
        OSD::Notify(reason);
    };
    while (!exiting) {
        svcSleepThread(active?4000000:16000000);
        Controller::Update();
        bool pressed=Controller::IsKeysDown(Key::L | Key::R | Key::DPadDown);
        u64 now=osGetTime();
        if (pressed && !held) {
            if (active) stop("Cast off");
            else {
                if (!network) network=R_SUCCEEDED(socInit((u32*)socBuffer,sizeof socBuffer));
                if (!network) OSD::Notify("Network unavailable");
                else if (cfg.video && (!video.start(frame,cfg.rate) || !stream.start(cfg.ip)))
                    stop("Video setup failed");
                else {
                    active=true;
                    next=report=now;
                    sent=0;
                    OSD::Notify(cfg.video?"Buffering video":"Casting photos");
                }
            }
        }
        held=pressed;
        if (!active) continue;
        int result=200;
        if (playing) {
            stream.serve(video,now);
            result=stream.status(now);
            if (!fetched && stream.requests) {
                fetched=true;
                OSD::Notify("TV requested video");
            }
            if (!fetched && now-playTime>15000) {
                stop("TV did not fetch video");
                continue;
            }
        }
        if (result && result!=200) {
            char msg[64];
            snprintf(msg,sizeof msg,"AirPlay reply: %d",result);
            stop(msg);
            continue;
        }
        if (waiting && pending.load()==0) {
            waiting=false;
            if (cfg.video) {
                if (!video.push(frame)) { stop("Video encode failed"); continue; }
                if (!playing && video.count>=3) {
                    if (!stream.play(cfg,now)) { stop("TV connection failed"); continue; }
                    playing=true;
                    playTime=now;
                }
            } else {
                result=sendFrame(compressor,frame,cfg.ip,cfg.port);
                if (result!=200) {
                    char msg[64];
                    snprintf(msg,sizeof msg,"Photo reply: %d",result);
                    stop(msg);
                    continue;
                }
            }
            ++sent;
            if (now-report>=10000) {
                char msg[64];
                int tenths=sent*10000/(now-report);
                snprintf(msg,sizeof msg,"Sender %d.%d fps",tenths/10,tenths%10);
                OSD::Notify(msg);
                sent=0;
                report=now;
            }
        } else if (waiting && now-started>2500) {
            stop("Missing screen. Try top only.");
        } else if (!waiting && now>=next) {
            started=now;
            next=now+1000/cfg.rate;
            waiting=true;
            pending=cfg.layout==Top?1:cfg.layout==Bottom?2:3;
        }
    }
    OSD::Stop(sample);
    stream.stop();
    video.stop();
    if (compressor) tjDestroy(compressor);
    if (network) socExit();
    return 0;
}
}
