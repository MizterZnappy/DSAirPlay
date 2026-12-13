#pragma once
#include "cast.hpp"
#include <cstdlib>
#define H264E_MAX_THREADS 0
#define H264E_SVC_API 0
#include "build/h264/minih264e.h"

using Byte = unsigned char;

// MPEG-TS with one AVC elementary stream. Keep continuity across segments.
struct Segment {
    int id=-1, size=0;
    Byte bytes[188*384];
    Byte *packet(int pid, int cc, bool start) {
        if (size+188>int(sizeof bytes)) return nullptr;
        Byte *p=bytes+size;
        size+=188;
        memset(p,0xff,188);
        p[0]=0x47;
        p[1]=(pid>>8)|(start?0x40:0);
        p[2]=pid&255;
        p[3]=0x10|(cc&15);
        return p;
    }
    template<size_t N>
    void table(int pid, const Byte (&data)[N]) {
        Byte *p=packet(pid,id,true)+4;
        *p++=0;
        uint32_t crc=~0u;
        for (Byte b:data) {
            *p++=b;
            crc^=uint32_t(b)<<24;
            for (int i=0;i<8;i++) crc=(crc<<1)^((crc>>31)?0x04c11db7:0);
        }
        for (int i=24;i>=0;i-=8) *p++=crc>>i;
    }
    void begin(int index) {
        id=index;
        size=0;
        const Byte pat[]={0,0xb0,13,0,1,0xc1,0,0,0,1,0xf0,0};
        const Byte pmt[]={2,0xb0,18,0,1,0xc1,0,0,0xe1,0,0xf0,0,0x1b,0xe1,0,0xf0,0};
        table(0,pat);
        table(4096,pmt);
    }
    bool append(Byte *data,int length,uint64_t clock,bool key,unsigned &cc) {
        uint64_t pts=clock+9000;
        Byte pes[]={0,0,1,0xe0,0,0,0x80,0x80,5,Byte(0x21|((pts>>29)&14)),
            Byte(pts>>22),Byte((pts>>14)|1),Byte(pts>>7),Byte((pts<<1)|1),
            0,0,0,1,9,0xf0};
        bool first=true;
        while (length>0) {
            Byte *p=packet(256,cc++,first);
            if (!p) return false;
            int header=first?sizeof pes:0;
            int room=184-header-(first?8:0);
            int n=length<room?length:room;
            int pad=184-header-n;
            if (pad) {
                p[3]|=0x20;
                p[4]=pad-1;
                if (pad>1) p[5]=0;
            }
            if (first) {
                p[5]=key?0x50:0x10;
                p[6]=clock>>25; p[7]=clock>>17; p[8]=clock>>9;
                p[9]=clock>>1; p[10]=(clock<<7)|0x7e; p[11]=0;
                memcpy(p+4+pad,pes,header);
            }
            memcpy(p+188-n,data,n);
            data+=n;
            length-=n;
            first=false;
        }
        return true;
    }
};

struct Video {
    static constexpr int slots=7;
    Segment ring[slots];
    int count=0, fps=0, frames=0;
    unsigned cc=0;
    H264E_persist_t *enc=nullptr;
    H264E_scratch_t *scratch=nullptr;
    alignas(16) Byte planes[256*240*3/2];
    H264E_io_yuv_t yuv{};
    void stop() {
        free(enc); free(scratch);
        enc=nullptr; scratch=nullptr;
    }
    bool start(const Canvas &frame,int rate) {
        stop();
        count=frames=cc=0;
        fps=rate;
        H264E_create_param_t opt{};
        opt.width=frame.w;
        opt.height=frame.h;
        opt.const_input_flag=1;
        opt.gop=fps;
        opt.vbv_size_bytes=32000;
        opt.fine_rate_control_flag=1;
        int a,b;
        if (H264E_sizeof(&opt,&a,&b)) return false;
        enc=(H264E_persist_t*)malloc(a);
        scratch=(H264E_scratch_t*)malloc(b);
        if (!enc || !scratch || H264E_init(enc,&opt)) { stop(); return false; }
        int stride=(frame.w+31)&~31;
        int area=stride*frame.h;
        yuv={{planes,planes+area,planes+area+area/4},{stride,stride/2,stride/2}};
        return true;
    }
    bool push(const Canvas &f) {
        for (int y=0;y<f.h;y++) {
            const Byte *p=f.rgb+y*f.w*3;
            for (int x=0;x<f.w;x++,p+=3) {
                int r=p[0],g=p[1],b=p[2];
                yuv.yuv[0][y*yuv.stride[0]+x]=16+((66*r+129*g+25*b+128)>>8);
                if (!((x|y)&1)) {
                    int i=y/2*yuv.stride[1]+x/2;
                    yuv.yuv[1][i]=128+((-38*r-74*g+112*b+128)>>8);
                    yuv.yuv[2][i]=128+((112*r-94*g-18*b+128)>>8);
                }
            }
        }
        H264E_run_param_t run{};
        run.encode_speed=H264E_SPEED_FASTEST;
        run.qp_min=24; run.qp_max=50;
        run.desired_frame_bytes=32000/fps;
        bool key=frames%fps==0;
        run.frame_type=key?H264E_FRAME_TYPE_KEY:H264E_FRAME_TYPE_P;
        Byte *data;
        int size;
        if (H264E_encode(enc,scratch,&run,&yuv,&data,&size) || size<=0) return false;
        auto &seg=ring[count%slots];
        if (key) seg.begin(count);
        if (!seg.append(data,size,uint64_t(frames)*90000/fps,key,cc)) return false;
        if (++frames%fps==0) ++count;
        return true;
    }
    int playlist(char *out,size_t capacity) const {
        int base=count>4?count-4:0;
        int n=snprintf(out,capacity,"#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:1\n"
            "#EXT-X-INDEPENDENT-SEGMENTS\n#EXT-X-MEDIA-SEQUENCE:%d\n",base);
        for(int i=base;i<count && size_t(n)<capacity;i++)
            n+=snprintf(out+n,capacity-n,"#EXTINF:1.000,\n%d.ts\n",i);
        return n;
    }
};
