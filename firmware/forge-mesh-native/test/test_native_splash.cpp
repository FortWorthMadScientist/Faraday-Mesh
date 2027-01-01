#include "forge/NativeSplashRenderer.h"
#include <cassert>
#include <algorithm>
#include <vector>
using namespace forge;
struct Panel {
    std::vector<uint16_t> pixels=std::vector<uint16_t>(320*240);
    unsigned writes=0;
    static void blit(void* ctx,int x,int y,int w,int h,const uint16_t* src) {
        auto& p=*static_cast<Panel*>(ctx);
        assert(x>=0 && y>=0 && w>0 && h>0 && x+w<=320 && y+h<=240 && src);
        for (int j=0;j<h;++j) std::copy_n(src+j*w,w,p.pixels.begin()+(y+j)*320+x);
        ++p.writes;
    }
};
int main() {
    Panel p;
    NativeSplashRenderer splash(Panel::blit,&p);
    splash.begin(1000);
    assert(std::equal(p.pixels.begin(),p.pixels.end(),forgeBackground));
    unsigned initial=p.writes;
    splash.tick(1001);
    unsigned changed=0;
    for (uint32_t t=1033;t<5000;t+=33) {
        splash.tick(t);
        for (size_t i=0;i<p.pixels.size();++i)
            if (p.pixels[i]!=forgeBackground[i]) {
                assert((forgeMask[i/8]>>(i%8))&1);
                ++changed;
            }
    }
    assert(changed && p.writes>initial);
    splash.begin(0xfffffff0u);
    splash.tick(0xfffffff1u);
    splash.tick(20u);
}
