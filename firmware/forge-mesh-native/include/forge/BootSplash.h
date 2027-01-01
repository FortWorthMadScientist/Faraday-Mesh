#pragma once
#include <Arduino.h>
#include <Adafruit_ST7789.h>
#include "forge/NativeSplashRenderer.h"

namespace forge {
// LCD access stays on the main task. The aligned transfer buffer is in RAM.
class BootSplash {
    Adafruit_ST7789* lcd_=nullptr;
    alignas(4) uint16_t transfer_[320*4+2]{};
    NativeSplashRenderer renderer_{blit,this};
    uint32_t started_=0;
    bool active_=false, ready_=false;
    static void blit(void* context,int x,int y,int w,int h,const uint16_t* src) {
        auto& self=*static_cast<BootSplash*>(context);
        if (!self.lcd_ || !src || x<0 || y<0 || w<=0 || h<=0 || x+w>320 || y+h>240) return;
        self.lcd_->startWrite();
        self.lcd_->setAddrWindow(x,y,w,h);
        for (int row=0;row<h;) {
            int rows=h-row<4?h-row:4;
            memcpy(self.transfer_,src+row*w,rows*w*sizeof(uint16_t));
            self.transfer_[rows*w]=0;
            self.lcd_->writePixels(self.transfer_,rows*w,true);
            row+=rows;
        }
        self.lcd_->endWrite();
    }
public:
    bool begin(Adafruit_ST7789& lcd) {
        cancel();
        if (lcd.width()!=320 || lcd.height()!=240) return false;
        lcd_=&lcd; started_=millis(); ready_=false; active_=true;
        renderer_.begin(started_);
        return true;
    }
    void startupReady() { ready_=true; }
    bool active() const { return active_; }
    void cancel() { active_=false; lcd_=nullptr; }
    void tick(uint32_t now) {
        if (!active_) return;
        // Give the pulses time to appear while startup finishes. Never wait
        // after startup if initialization has already taken this long.
        if (ready_ && uint32_t(now-started_)>=1260u) { cancel(); return; }
        renderer_.tick(now);
    }
};
}
