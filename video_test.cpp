#include "stream.hpp"
#include "discovery.hpp"
#include <cassert>
#include <thread>
#include <string>
#include <fstream>
static Video video;
static Canvas canvas;
static Stream server;
static int local(int port) {
    int fd=socket(AF_INET,SOCK_STREAM,0);
    sockaddr_in a{};
    a.sin_family=AF_INET; a.sin_addr.s_addr=htonl(INADDR_LOOPBACK); a.sin_port=htons(port);
    assert(connect(fd,(sockaddr*)&a,sizeof a)==0);
    return fd;
}
static std::string get(const char *path) {
    int s=local(server.port);
    std::string req="GET /"+std::string(path)+" HTTP/1.1\r\nHost: localhost\r\n\r\n";
    assert(send(s,req.data(),req.size(),0)==int(req.size()));
    server.serve(video,1);
    std::string reply;
    char buf[4096];
    int n;
    while ((n=recv(s,buf,sizeof buf,0))>0) reply.append(buf,n);
    close(s);
    return reply;
}
int main() {
    Discovery scan;
    const Byte mdns[]={0,0,0x84,0,0,1,0,1,0,0,0,0,
        8,'_','a','i','r','p','l','a','y',4,'_','t','c','p',5,'l','o','c','a','l',0,0,12,0,1,
        2,'T','V',0xc0,12,0,33,0,1,0,0,0,120,0,7,0,0,0,0,0x1b,0x59,0};
    for (int n=0;n<int(sizeof mdns);n++) scan.parse(mdns,n,"192.168.1.1");
    assert(scan.count==0);
    scan.parse(mdns,sizeof mdns,"192.168.1.1");
    scan.parse(mdns,sizeof mdns,"192.168.1.1");
    assert(scan.count==1 && scan.devices[0].port==7001 && !strcmp(scan.devices[0].name,"TV"));
    Config cfg{"127.0.0.1"};
    Connection tv;
    sockaddr_in addr{};
    addr.sin_family=AF_INET; addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    socklen_t len=sizeof addr;
    assert(bind(tv.fd,(sockaddr*)&addr,len)==0 && listen(tv.fd,1)==0);
    assert(getsockname(tv.fd,(sockaddr*)&addr,&len)==0);
    cfg.port=ntohs(addr.sin_port);
    for (int mode=0;mode<Count;mode++) {
        canvas.reset(mode,true);
        for (int rate=1;rate<=5;rate++) {
            assert(video.start(canvas,rate));
            for (int i=0;i<rate*2;i++) {
                for(int j=0;j<canvas.w*canvas.h*3;j++) canvas.rgb[j]=rand();
                assert(video.push(canvas));
            }
            assert(video.count==2);
            video.stop();
        }
        canvas.reset(mode,true);
        assert(video.start(canvas,5));
        std::ofstream file("build/layout"+std::to_string(mode)+".ts",std::ios::binary);
        for (int i=0;i<40;i++) {
            canvas.capture(mode,true,[&](int x,int y,Byte *p){p[0]=200; p[1]=(x+y+i*8)%150;});
            canvas.capture(mode,false,[&](int x,int y,Byte *p){p[2]=200; p[1]=(x+y+i*8)%150;});
            assert(video.push(canvas));
            if (i%5==4) {
                auto &s=video.ring[(video.count-1)%video.slots];
                file.write((char*)s.bytes,s.size);
            }
        }
        assert(server.start(cfg.ip));
        assert(server.play(cfg,0));
        int fd=accept(tv.fd,nullptr,nullptr);
        assert(fd>=0);
        std::string msg;
        char buf[512];
        while (msg.find("Start-Position: 0.000000\r\n")==std::string::npos) {
            int n=recv(fd,buf,sizeof buf,0); assert(n>0); msg.append(buf,n);
        }
        assert(msg.find("POST /play HTTP/1.1")==0);
        assert(msg.find("http://127.0.0.1:"+std::to_string(server.port)+"/live.m3u8")!=std::string::npos);
        assert(get("live.m3u8").find("#EXT-X-MEDIA-SEQUENCE:4")!=std::string::npos);
        assert(get("0.ts").find("404 Not Found")!=std::string::npos);
        assert(get("8.ts").find("404 Not Found")!=std::string::npos);
        auto segment=get("7.ts");
        assert(segment.substr(segment.find("\r\n\r\n")+4)==std::string((char*)video.ring[0].bytes,video.ring[0].size));
        std::string reply=mode?"HTTP/1.1 200 OK\r\n\r\n":"HTTP/1.1 403 Forbidden\r\n\r\n";
        assert(send(fd,reply.data(),reply.size(),0)==int(reply.size()));
        assert(server.status(1)==(mode?200:403));
        close(fd);
        server.stop(); video.stop();
    }
}
