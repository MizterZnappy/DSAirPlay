#pragma once
#include "video.hpp"
#include <strings.h>

struct Stream {
    int listener=-1, control=-1, client=-1;
    in_addr receiver{};
    int port=0, requests=0;
    char request[1024], response[256];
    int used=0, received=0;
    uint64_t deadline=0, clientLimit=0;
    static void drop(int &fd) { if (fd>=0) close(fd); fd=-1; }
    void stop() { drop(listener); drop(control); drop(client); }
    bool start(const char *ip) {
        stop();
        requests=0;
        sockaddr_in a{};
        a.sin_family=AF_INET;
        socklen_t len=sizeof a;
        listener=socket(AF_INET,SOCK_STREAM,0);
        if (listener<0 || inet_pton(AF_INET,ip,&receiver)!=1 ||
            fcntl(listener,F_SETFL,O_NONBLOCK)<0 ||
            bind(listener,(sockaddr*)&a,len)<0 || listen(listener,3)<0 ||
            getsockname(listener,(sockaddr*)&a,&len)<0) { stop(); return false; }
        port=ntohs(a.sin_port);
        return port!=0;
    }
    // Keep serving the playlist while the receiver processes POST /play.
    bool play(const Config &cfg,uint64_t now) {
        Connection c;
        sockaddr_in a{};
        a.sin_family=AF_INET; a.sin_addr=receiver; a.sin_port=htons(cfg.port);
        socklen_t len=sizeof a;
        if (c.fd<0 || fcntl(c.fd,F_SETFL,O_NONBLOCK)<0 ||
            (connect(c.fd,(sockaddr*)&a,len)<0 && (errno!=EINPROGRESS || !c.ready(POLLOUT))) ||
            getsockname(c.fd,(sockaddr*)&a,&len)<0) return false;
        char body[160],header[384];
        int n=snprintf(body,sizeof body,"Content-Location: http://%s:%d/live.m3u8\r\nStart-Position: 0.000000\r\n",
            inet_ntoa(a.sin_addr),port);
        int h=snprintf(header,sizeof header,"POST /play HTTP/1.1\r\nHost: %s:%d\r\n"
            "User-Agent: DSAirPlay/0.2\r\nContent-Type: text/parameters\r\n"
            "Content-Length: %d\r\nConnection: keep-alive\r\n\r\n",cfg.ip,cfg.port,n);
        if (!c.writeAll(header,h) || !c.writeAll(body,n)) return false;
        control=c.fd; c.fd=-1;
        received=0; deadline=now+10000;
        return true;
    }
    int status(uint64_t now) {
        if (!deadline) return 200;
        int n=recv(control,response+received,sizeof response-1-received,0);
        if (n>0) {
            received+=n; response[received]=0;
            if (strchr(response,'\n')) {
                int code=0;
                deadline=0;
                return sscanf(response,"HTTP/1.%*1d %3d",&code)==1 && code>=100?code:-4;
            }
        } else if (!n || (errno!=EAGAIN && errno!=EWOULDBLOCK)) return -4;
        return now>deadline?-4:0;
    }
    void serve(Video &v,uint64_t now) {
        if (client<0) {
            sockaddr_in addr{};
            socklen_t len=sizeof addr;
            client=accept(listener,(sockaddr*)&addr,&len);
            if (client<0) return;
            if (addr.sin_addr.s_addr!=receiver.s_addr || fcntl(client,F_SETFL,O_NONBLOCK)<0) {
                drop(client); return;
            }
            used=0; clientLimit=now+1000;
        }
        int n=recv(client,request+used,sizeof request-used-1,0);
        if (n<=0) {
            if (n==0 || now>=clientLimit || (errno!=EAGAIN && errno!=EWOULDBLOCK)) drop(client);
            return;
        }
        used+=n; request[used]=0;
        if (!strstr(request,"\r\n\r\n")) return;
        Connection out{client};
        client=-1;
        bool head=!strncmp(request,"HEAD /",6);
        char playlist[512],header[256];
        const void *data=nullptr;
        int length=0;
        if (head || !strncmp(request,"GET /",5)) {
            const char *path=request+(head?6:5);
            if (!strncmp(path,"live.m3u8 ",10)) {
                length=v.playlist(playlist,sizeof playlist);
                data=playlist;
            } else {
                int index=-1, consumed=0;
                if (sscanf(path,"%9d.ts%n",&index,&consumed)==1 && consumed && path[consumed]==' '
                    && index>=0 && index<v.count && v.ring[index%v.slots].id==index) {
                    auto &s=v.ring[index%v.slots];
                    data=s.bytes; length=s.size;
                }
            }
        }
        int h=snprintf(header,sizeof header,"HTTP/1.1 %s\r\nContent-Type: %s\r\n"
            "Cache-Control: no-store\r\nContent-Length: %d\r\nConnection: close\r\n\r\n",
            data?"200 OK":"404 Not Found",data==playlist?"application/vnd.apple.mpegurl":"video/mp2t",length);
        if (out.writeAll(header,h) && !head && data && out.writeAll(data,length) && data!=playlist) ++requests;
    }
};
