#pragma once
#include "cast.hpp"
#include <turbojpeg.h>

inline int sendFrame(tjhandle compressor, Canvas &frame, const char *ip, int port=7000) {
    unsigned char *data=nullptr;
    unsigned long size=0;
    int result=-5;
    if (tjCompress2(compressor,frame.rgb,frame.w,0,frame.h,TJPF_RGB,
                    &data,&size,TJSAMP_420,60,TJFLAG_FASTDCT)==0)
        result=photo(ip,data,size,port);
    tjFree(data);
    return result;
}
