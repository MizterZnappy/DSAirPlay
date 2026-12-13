#pragma once
#include "cast.hpp"
#include <strings.h>

// One-shot mDNS query from an ephemeral port. Use the responder's address
// only after the user selects it and the settings pass private-LAN checks.
struct Discovery {
    struct Device { char name[64]; char ip[16]; int port; };
    Device devices[8]{};
    int count=0, selected=0, fd=-1;
    void stop() { if (fd>=0) close(fd); fd=-1; }
    bool start() {
        stop();
        count=selected=0;
        fd=socket(AF_INET,SOCK_DGRAM,0);
        sockaddr_in group{};
        group.sin_family=AF_INET; group.sin_port=htons(5353);
        inet_pton(AF_INET,"224.0.0.251",&group.sin_addr);
        const unsigned char q[]={0,0,0,0,0,1,0,0,0,0,0,0,
            8,'_','a','i','r','p','l','a','y',4,'_','t','c','p',5,'l','o','c','a','l',0,0,12,0,1};
        if (fd<0 || fcntl(fd,F_SETFL,O_NONBLOCK)<0 ||
            sendto(fd,q,sizeof q,0,(sockaddr*)&group,sizeof group)!=int(sizeof q)) {
            stop(); return false;
        }
        return true;
    }
    void parse(const unsigned char *p,int size,const char *ip) {
        if (size<12 || !(p[2]&128)) return;
        auto word=[&](int i){ return p[i]*256+p[i+1]; };
        int questions=word(4), records=word(6)+word(8)+word(10);
        int offset=12;
        for (int r=-questions;r<records;r++) {
            char name[256]{};
            int pos=offset, end=-1, len=0;
            for (int hops=0;;hops++) {
                if (pos>=size || hops>=64) return;
                int n=p[pos++];
                if (!n) break;
                if ((n&192)==192) {
                    if (pos>=size) return;
                    if (end<0) end=pos+1;
                    pos=((n&63)<<8)|p[pos];
                    continue;
                }
                if (n>63 || pos+n>size || len+n+1>=256) return;
                if (len) name[len++]='.';
                for (int j=0;j<n;j++) {
                    unsigned char c=p[pos++];
                    name[len++]=c>=32 && c<127?c:'?';
                }
            }
            offset=end<0?pos:end;
            if (r<0) { offset+=4; continue; }
            if (offset+10>size) return;
            int type=word(offset), bytes=word(offset+8);
            offset+=10;
            if (offset+bytes>size) return;
            const char suffix[]="._airplay._tcp.local";
            int cut=len-int(sizeof suffix)+1;
            if (type==33 && bytes>=7 && cut>0 && cut<64 && !strcasecmp(name+cut,suffix)) {
                Config c;
                snprintf(c.ip,sizeof c.ip,"%s",ip);
                c.port=word(offset+4);
                if (!c.valid()) return;
                for (int i=0;i<count;i++) if (!strcmp(devices[i].ip,ip)) return;
                if (count==8) return;
                auto &d=devices[count++];
                memcpy(d.name,name,cut); d.name[cut]=0;
                strcpy(d.ip,c.ip); d.port=c.port;
            }
            offset+=bytes;
        }
    }
    void update() {
        unsigned char data[1536];
        sockaddr_in from{};
        socklen_t len=sizeof from;
        int n=recvfrom(fd,data,sizeof data,0,(sockaddr*)&from,&len);
        if (n>0 && from.sin_port==htons(5353)) parse(data,n,inet_ntoa(from.sin_addr));
    }
};
