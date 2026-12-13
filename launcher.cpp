#include <3ds.h>
#include "discovery.hpp"

alignas(4096) static u32 socketMemory[0x10000];

int main() {
    gfxInitDefault();
    consoleInit(GFX_TOP,nullptr);
    Config cfg;
    Discovery scan;
    bool network=false;
    u64 until=0;
    const char *path="sdmc:/DSAirPlay.bin";
    FILE *file=fopen(path,"rb");
    if (file) {
        if (!fread(&cfg,sizeof cfg,1,file) || !cfg.valid()) cfg=Config{};
        fclose(file);
    }
    const char *layouts[]={"Top only","Bottom only","Stacked","Side by side"};
    const char *status="Set the TV address, then save.";
    bool redraw=true;
    while (aptMainLoop()) {
        if (scan.fd>=0) {
            int old=scan.count;
            scan.update();
            if (scan.count!=old) redraw=true;
            if (osGetTime()>=until) {
                scan.stop();
                status=scan.count?"R selects the next receiver.":"No TV found. X for manual entry.";
                redraw=true;
            }
        }
        if (redraw) {
            consoleClear();
            printf("\x1b[36m\n   D S  /  AIRPLAY               N3DS XL   0.2\x1b[0m\n\n"
                   "   Y   Find TVs         R   Select next\n"
                   "       %.36s\n\n"
                   "   X   Address     %s  :%d\n\n"
                   "   B   Mode        %s\n"
                   "   <>  Layout      %s\n"
                   "   ^v  Target      %d fps\n\n"
                   "   A   Save settings       START   Exit\n\n   %s\n\n"
                   "   In game: L + R + DOWN to toggle.\n"
                   "   Trusted Wi-Fi only. No audio or pairing.\n",
                   scan.count?scan.devices[scan.selected].name:"Manual IPv4 available",
                   cfg.ip[0]?cfg.ip:"Not set",cfg.port,cfg.video?"H.264 live video":"JPEG photos",
                   layouts[cfg.layout],cfg.rate,status);
            redraw=false;
        }
        hidScanInput();
        u32 k=hidKeysDown();
        if (k&KEY_START) break;
        if (k) { redraw=true; status="Press A to save."; }
        if (k&KEY_B) cfg.video=!cfg.video;
        if (k&KEY_Y) {
            if (!network) network=R_SUCCEEDED(socInit(socketMemory,sizeof socketMemory));
            status=network && scan.start()?"Looking for AirPlay TVs...":"Wi-Fi scan unavailable.";
            until=osGetTime()+3000;
        }
        if ((k&KEY_R) && scan.count) {
            if (!strcmp(scan.devices[scan.selected].ip,cfg.ip))
                scan.selected=(scan.selected+1)%scan.count;
            auto &tv=scan.devices[scan.selected];
            strcpy(cfg.ip,tv.ip);
            cfg.port=tv.port;
        }
        if (k&KEY_LEFT) cfg.layout=(cfg.layout+Count-1)%Count;
        if (k&KEY_RIGHT) cfg.layout=(cfg.layout+1)%Count;
        if ((k&KEY_UP) && cfg.rate<5) ++cfg.rate;
        if ((k&KEY_DOWN) && cfg.rate>1) --cfg.rate;
        if (k&KEY_X) {
            static SwkbdState kb;
            swkbdInit(&kb,SWKBD_TYPE_NORMAL,2,15);
            swkbdSetHintText(&kb,"TV IPv4 address e.g. 192.168.1.20");
            swkbdSetInitialText(&kb,cfg.ip);
            Config edited=cfg;
            edited.port=7000;
            if (swkbdInputText(&kb,edited.ip,sizeof edited.ip)==SWKBD_BUTTON_RIGHT) {
                if (edited.valid()) cfg=edited;
                else status="Enter a private IPv4 address.";
            }
        }
        if (k&KEY_A) {
            status="Set a valid receiver first.";
            if (cfg.valid()) {
                file=fopen(path,"wb");
                bool ok=file && fwrite(&cfg,sizeof cfg,1,file)==1;
                if (file && fclose(file)) ok=false;
                status=ok?"Saved. Press START to exit.":"SD write failed.";
            }
        }
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
    scan.stop();
    if (network) socExit();
    gfxExit();
}
