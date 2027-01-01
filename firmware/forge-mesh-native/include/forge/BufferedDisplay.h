#pragma once
#include <Adafruit_ST7789.h>
#include <esp_heap_caps.h>
#include <algorithm>
#include <cstring>
#include "forge/FrameDiff.h"

namespace forge {
// Compose the UI in RAM. Only present completed regions to the LCD.
class BufferedDisplay : public Adafruit_GFX {
    static constexpr int W=320,H=240;
    Adafruit_ST7789* lcd_=nullptr;
    uint16_t* pixels_=nullptr;
    uint16_t* shadow_=nullptr;
    bool shadowValid_=false;
    alignas(4) uint16_t transfer_[W*4+2]{};
    int x0_=W,y0_=H,x1_=0,y1_=0,depth_=0;
    void dirty(int x,int y,int w,int h) {
        if (!pixels_ || w<=0 || h<=0) return;
        int l=std::max(0,x), t=std::max(0,y);
        int r=std::min(W,x+w), b=std::min(H,y+h);
        if (l>=r || t>=b) return;
        x0_=std::min(x0_,l); y0_=std::min(y0_,t);
        x1_=std::max(x1_,r); y1_=std::max(y1_,b);
    }
public:
    BufferedDisplay():Adafruit_GFX(W,H) {}
    bool begin(Adafruit_ST7789& lcd) {
        lcd_=&lcd;
        pixels_=static_cast<uint16_t*>(heap_caps_malloc(W*H*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        if (!pixels_ && heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>=W*H*2 &&
            heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>W*H*2+80000)
            pixels_=static_cast<uint16_t*>(heap_caps_malloc(W*H*2,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
        if (pixels_) {
            memset(pixels_,0,W*H*2); dirty(0,0,W,H);
            shadow_=static_cast<uint16_t*>(heap_caps_malloc(W*H*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        }
        return pixels_!=nullptr;
    }
    void drawPixel(int16_t x,int16_t y,uint16_t c) override {
        if (x<0 || y<0 || x>=W || y>=H) return;
        if (!pixels_) { if (lcd_) lcd_->drawPixel(x,y,c); return; }
        pixels_[y*W+x]=c; dirty(x,y,1,1);
    }
    void fillRect(int16_t x,int16_t y,int16_t w,int16_t h,uint16_t c) override {
        if (w<=0 || h<=0) return;
        int l=std::max(0,int(x)), t=std::max(0,int(y));
        int r=std::min(W,int(x)+w), b=std::min(H,int(y)+h);
        if (l>=r || t>=b) return;
        if (!pixels_) { if (lcd_) lcd_->fillRect(l,t,r-l,b-t,c); return; }
        for (int yy=t;yy<b;++yy) std::fill_n(pixels_+yy*W+l,r-l,c);
        dirty(l,t,r-l,b-t);
    }
    void fillScreen(uint16_t c) override { fillRect(0,0,W,H,c); }
    void drawFastHLine(int16_t x,int16_t y,int16_t w,uint16_t c) override { fillRect(x,y,w,1,c); }
    void drawFastVLine(int16_t x,int16_t y,int16_t h,uint16_t c) override { fillRect(x,y,1,h,c); }
    void writeFillRect(int16_t x,int16_t y,int16_t w,int16_t h,uint16_t c) override { fillRect(x,y,w,h,c); }
    void writeFastHLine(int16_t x,int16_t y,int16_t w,uint16_t c) override { drawFastHLine(x,y,w,c); }
    void writeFastVLine(int16_t x,int16_t y,int16_t h,uint16_t c) override { drawFastVLine(x,y,h,c); }
    void drawRGBBitmap(int16_t x,int16_t y,const uint16_t* src,int16_t w,int16_t h) {
        if (!src || w<=0 || h<=0) return;
        if (!pixels_) { if (lcd_) lcd_->drawRGBBitmap(x,y,src,w,h); return; }
        int l=std::max(0,int(x)), t=std::max(0,int(y));
        int r=std::min(W,int(x)+w), b=std::min(H,int(y)+h);
        if (l>=r || t>=b) return;
        for (int yy=t;yy<b;++yy)
            memcpy(pixels_+yy*W+l,src+(yy-y)*w+(l-x),(r-l)*sizeof(uint16_t));
        dirty(l,t,r-l,b-t);
    }
    void drawRGBBitmap(int16_t x,int16_t y,uint16_t* src,int16_t w,int16_t h) {
        drawRGBBitmap(x,y,static_cast<const uint16_t*>(src),w,h);
    }
    void beginFrame() { ++depth_; }
    void endFrame() { if (depth_>0) --depth_; present(); }
    void present() {
        if (depth_ || !lcd_ || !pixels_ || x0_>=x1_ || y0_>=y1_) return;
        PixelRect r{x0_,y0_,x1_,y1_};
        // A splash or initial LCD state may have bypassed the framebuffer.
        if (shadow_ && !shadowValid_) r={0,0,W,H};
        else if (shadow_) r=changedPixels(pixels_,shadow_,W,r);
        if (!r.empty()) {
            int w=r.right-r.left, h=r.bottom-r.top;
            lcd_->startWrite(); lcd_->setAddrWindow(r.left,r.top,w,h);
            // Arduino's ESP32 SPI writePixels reads 32-bit words. Copy to an
            // aligned internal buffer even when the dirty rectangle starts
            // on an odd pixel or the framebuffer lives in PSRAM.
            for (int y=r.top;y<r.bottom;) {
                int rows=std::min(4,r.bottom-y);
                for (int j=0;j<rows;++j)
                    memcpy(transfer_+j*w,pixels_+(y+j)*W+r.left,w*sizeof(uint16_t));
                transfer_[rows*w]=0;
                lcd_->writePixels(transfer_,uint32_t(rows*w),true);
                y+=rows;
            }
            lcd_->endWrite();
            if (shadow_) { copyPixels(pixels_,shadow_,W,r); shadowValid_=true; }
        }
        x0_=W; y0_=H; x1_=y1_=0;
    }
};
}
