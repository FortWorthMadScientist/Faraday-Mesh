#include "forge/FrameDiff.h"
#include <cassert>
using namespace forge;
int main() {
    uint16_t a[24]{}, b[24]{};
    PixelRect all{0,0,6,4};
    assert(changedPixels(a,b,6,all).empty());
    a[7]=4; a[16]=5;
    auto r=changedPixels(a,b,6,all);
    assert(r.left==1 && r.right==5 && r.top==1 && r.bottom==3);
    copyPixels(a,b,6,r);
    assert(changedPixels(a,b,6,all).empty());
    a[23]=7;
    r=changedPixels(a,b,6,PixelRect{0,0,3,4});
    assert(r.empty());
}
