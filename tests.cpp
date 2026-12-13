#include "encode.hpp"
#include <cassert>
#include <cstdlib>
#include <thread>
#include <chrono>
#include <string>

static Canvas frame;
static void receiver(int listener,int mode,int status) {
    int sock=accept(listener,nullptr,nullptr);
    assert(sock>=0);
    std::string msg;
    char buf[4096];
    auto readMore=[&] {
        int n=recv(sock,buf,sizeof buf,0);
        assert(n>0);
        msg.append(buf,n);
    };
    while (msg.find("\r\n\r\n")==std::string::npos) readMore();
    assert(msg.find("PUT /photo HTTP/1.1\r\n")==0);
    assert(msg.find("Content-Type: image/jpeg\r\n")!=std::string::npos);
    size_t start=msg.find("\r\n\r\n")+4;
    size_t bytes=std::stoul(msg.substr(msg.find("Content-Length: ")+16));
    while (msg.size()<start+bytes) readMore();
    assert(msg.size()==start+bytes);
    auto data=(unsigned char*)msg.data()+start;
    auto decoder=tjInitDecompress();
    int w,h,sub;
    assert(tjDecompressHeader2(decoder,data,bytes,&w,&h,&sub)==0);
    assert(w==(mode==Side?720:mode==Bottom?320:400));
    assert(h==(mode==Stack?480:240));
    static unsigned char out[400*480*3];
    assert(tjDecompress2(decoder,data,bytes,out,w,0,h,TJPF_RGB,TJFLAG_FASTUPSAMPLE)==0);
    tjDestroy(decoder);
    for (int y=0;y<h;y+=8) for (int x=0;x<w;x+=8) {
        bool top=mode!=Bottom && x<400 && y<240;
        bool border=mode==Stack && y>=240 && (x<40 || x>=360);
        auto p=out+3*(y*w+x);
        if(abs(p[0]-(top?255:0))>=12) fprintf(stderr,"mode %d at %d,%d: %d %d\n",mode,x,y,p[0],p[1]);
        assert(abs(p[0]-(top?255:0))<12);
        assert(abs(p[1]-(!top&&!border?255:0))<12);
    }
    if (!status) std::this_thread::sleep_for(std::chrono::milliseconds(1400));
    else {
        std::string reply=status<0?"garbage\r\n":"HTTP/1.1 "+std::to_string(status)+" Test\r\n\r\n";
        assert(send(sock,reply.data(),5,0)==5);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        assert(send(sock,reply.data()+5,reply.size()-5,0)>0);
    }
    close(sock);
}

int main() {
    Config cfg{"192.168.10.1"};
    assert(cfg.valid());
    cfg.rate=6;
    assert(!cfg.valid());
    assert(!Config{"8.8.8.8"}.valid());
    assert(!Config{"172.32.0.1"}.valid());
    assert(Config{"172.31.0.1"}.valid());
    assert(!Config{"10.999.0.1"}.valid());
    Connection server;
    sockaddr_in addr{};
    addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    socklen_t len=sizeof addr;
    assert(bind(server.fd,(sockaddr*)&addr,len)==0);
    assert(getsockname(server.fd,(sockaddr*)&addr,&len)==0);
    assert(listen(server.fd,1)==0);
    auto encoder=tjInitCompress();
    for (int mode=0;mode<Count;mode++) {
        frame.reset(mode);
        frame.capture(mode,true,[](int,int,unsigned char *p){ p[0]=255; });
        frame.capture(mode,false,[](int,int,unsigned char *p){ p[1]=255; });
        for (int code:{200,401,403,404,-1,0}) {
            if (mode && code!=200) continue;
            std::thread tv(receiver,server.fd,mode,code);
            int result=sendFrame(encoder,frame,"127.0.0.1",ntohs(addr.sin_port));
            tv.join();
            assert(result==(code>0?code:-4));
            printf("layout %d, mock status %d passed\n",mode,code);
        }
    }
    tjDestroy(encoder);
}
