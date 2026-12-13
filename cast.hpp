#pragma once
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cerrno>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <arpa/inet.h>
#include <sys/socket.h>

enum Layout { Top, Bottom, Stack, Side, Count };
struct Config {
    char ip[16] = {};
    int layout = Top;
    int rate = 5;
    int video = 1;
    int port = 7000;
    bool valid() const {
        in_addr addr{};
        if (ip[15] || inet_pton(AF_INET, ip, &addr) != 1) return false;
        unsigned n = ntohl(addr.s_addr);
        return (n >> 24 == 10 || n >> 20 == 0xac1 || n >> 16 == 0xc0a8)
            && port>0 && port<=65535 && (video==0 || video==1) && layout >= Top && layout < Count && rate >= 1 && rate <= 5;
    }
};
struct Canvas {
    int w, h, step;
    unsigned char rgb[400*480*3];
    void reset(int mode, bool small=false) {
        step=small?2:1;
        w = mode == Bottom ? 320 : mode == Side ? 720 : 400;
        h = mode == Stack ? 480 : 240;
        w/=step; h/=step;
        memset(rgb, 0, sizeof rgb);
    }
    template<class Reader>
    void capture(int mode, bool top, Reader read) {
        if (mode == (top ? Bottom : Top)) return;
        int offset = top ? 0 : mode == Stack ? (240*w+40)/step : mode == Side ? 400/step : 0;
        for (int x=0; x<(top ? 400 : 320)/step; ++x)
            for (int y=0; y<240/step; ++y)
                read(x*step,y*step,rgb+3*(offset+y*w+x));
    }
};

struct Connection {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    ~Connection() { if (fd >= 0) close(fd); }
    bool ready(int events) {
        pollfd p{};
        p.fd = fd;
        p.events = events;
        return poll(&p,1,1200)>0 && (p.revents & events);
    }
    bool writeAll(const void *data, size_t size) {
        auto ptr = static_cast<const char*>(data);
        while (size) {
            if (!ready(POLLOUT)) return false;
            int n = send(fd,ptr,size>8192 ? 8192 : size,0);
            if (n<=0) return false;
            ptr += n;
            size -= n;
        }
        return true;
    }
};

// Legacy AirPlay still images only. Never queue frames behind a slow TV.
inline int photo(const char *ip, const void *jpeg, unsigned size, int port=7000) {
    Connection c;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET,ip,&addr.sin_addr)!=1 || c.fd<0 ||
        fcntl(c.fd,F_SETFL,O_NONBLOCK)<0) return -1;
    if (connect(c.fd,(sockaddr*)&addr,sizeof addr)<0 &&
        (errno!=EINPROGRESS || !c.ready(POLLOUT))) return -2;
    char buf[512];
    int len = snprintf(buf,sizeof buf,"PUT /photo HTTP/1.1\r\nHost: %s:%d\r\n"
        "User-Agent: DSAirPlay/0.2\r\nContent-Type: image/jpeg\r\n"
        "Content-Length: %u\r\nConnection: close\r\n\r\n",ip,port,size);
    if (!c.writeAll(buf,len) || !c.writeAll(jpeg,size)) return -3;
    size_t used=0;
    while (used<sizeof(buf)-1 && c.ready(POLLIN)) {
        int n=recv(c.fd,buf+used,sizeof(buf)-1-used,0);
        if (n<=0) break;
        used+=n;
        buf[used]=0;
        if (strchr(buf,'\n')) {
            int code;
            if (sscanf(buf,"HTTP/1.%*1d %3d",&code)==1) return code;
            break;
        }
    }
    return -4;
}
