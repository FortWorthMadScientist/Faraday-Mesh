#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include "forge/splash/ForgeSplashData.h"

namespace forge {
// Adapted from the supplied RevB renderer. The caller owns display transactions.
class NativeSplashRenderer {
public:
    using Blit=void (*)(void*,int,int,int,int,const uint16_t*);
private:
    Blit blit_;
    void* context_;
    uint32_t start_=0,last_=0;
    uint16_t pixels_[256]{};
    bool previous_[sizeof(forgeTiles)/sizeof(forgeTiles[0])]{};
public:
    NativeSplashRenderer(Blit blit,void* context):blit_(blit),context_(context) {}
    void begin(uint32_t now) {
        start_=now; last_=now-33u;
        memset(previous_,0,sizeof previous_);
        for (int y=0;y<240;y+=16) blit_(context_,0,y,320,16,forgeBackground+y*320);
    }
    void tick(uint32_t now) {
        if (uint32_t(now-last_)<33u) return;
        last_=now;
        static constexpr uint8_t paths[2][8]={{2,1,0,3,4,0,2,2},{7,6,8,5,9,8,6,7}};
        float px[2],py[2];
        uint32_t elapsed=now-start_;
        for (int i=0;i<2;++i) {
            unsigned k=(elapsed/420u)%(i?7:6);
            float f=(elapsed%420u)/420.f;
            auto a=forgeNodes[paths[i][k]], b=forgeNodes[paths[i][k+1]];
            px[i]=a.x+(b.x-a.x)*f; py[i]=a.y+(b.y-a.y)*f;
        }
        for (size_t k=0;k<sizeof(forgeTiles)/sizeof(forgeTiles[0]);++k) {
            auto t=forgeTiles[k];
            // Only draw whole tiles inside the panel.
            if (t.x<0 || t.y<0 || t.x+16>320 || t.y+16>240) continue;
            bool active=false;
            for (int i=0;i<2;++i)
                if (px[i]>=t.x-10 && px[i]<=t.x+25 && py[i]>=t.y-10 && py[i]<=t.y+25) active=true;
            if (!active && !previous_[k]) continue;
            previous_[k]=active;
            for (int y=0;y<16;++y) for (int x=0;x<16;++x) {
                int X=t.x+x,Y=t.y+y,n=Y*320+X;
                uint16_t c=forgeBackground[n]; float q=0;
                if ((forgeMask[n/8]>>(n%8))&1)
                    for (int i=0;i<2;++i) {
                        float dx=X-px[i],dy=Y-py[i],v=1-(dx*dx+dy*dy)/100;
                        if (v>0 && v*v>q) q=v*v;
                    }
                int r=(c>>11)+int(q*7+.5f), g=((c>>5)&63)+int(q*19+.5f), b=(c&31)+int(q*9+.5f);
                pixels_[y*16+x]=uint16_t(((r>31?31:r)<<11)|((g>63?63:g)<<5)|(b>31?31:b));
            }
            blit_(context_,t.x,t.y,16,16,pixels_);
        }
    }
};
}
