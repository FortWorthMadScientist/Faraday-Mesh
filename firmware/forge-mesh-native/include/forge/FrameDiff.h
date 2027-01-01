#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
namespace forge {
struct PixelRect {
    int left,top,right,bottom; // Exclusive right and bottom
    bool empty() const { return left>=right || top>=bottom; }
};
// Narrow a clipped dirty rectangle to the pixels that actually changed.
inline PixelRect changedPixels(const uint16_t* next,const uint16_t* previous,int stride,PixelRect r) {
    PixelRect out{r.right,r.bottom,r.left,r.top};
    for (int y=r.top;y<r.bottom;++y) {
        const uint16_t* a=next+y*stride, *b=previous+y*stride;
        if (!memcmp(a+r.left,b+r.left,(r.right-r.left)*sizeof(uint16_t))) continue;
        int l=r.left, end=r.right;
        while (l<end && a[l]==b[l]) ++l;
        while (end>l && a[end-1]==b[end-1]) --end;
        out.left=std::min(out.left,l); out.right=std::max(out.right,end);
        out.top=std::min(out.top,y); out.bottom=std::max(out.bottom,y+1);
    }
    return out;
}
inline void copyPixels(const uint16_t* src,uint16_t* dst,int stride,PixelRect r) {
    for (int y=r.top;y<r.bottom;++y)
        memcpy(dst+y*stride+r.left,src+y*stride+r.left,(r.right-r.left)*sizeof(uint16_t));
}
}
