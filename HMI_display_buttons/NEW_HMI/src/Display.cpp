#include "Display.h"
#include "Display_ST7701.h"
#include "I2C_Driver.h"
#include <algorithm>

namespace {
constexpr uint16_t BLACK=0x0000, WHITE=0xFFFF, CYAN=0x07FF;
constexpr uint16_t RED=0xF800, GREEN=0x07E0, BLUE=0x001F;
// Native panel is portrait; map landscape coordinates to native RGB coordinates.
class RGBGraphics : public Adafruit_GFX {
public:
    RGBGraphics() : Adafruit_GFX(640, 480) {}
    void drawPixel(int16_t x, int16_t y, uint16_t c) override {
        fillRect(x,y,1,1,c);
    }
    void fillRect(int16_t x,int16_t y,int16_t w,int16_t h,uint16_t c) override {
        int x0=std::max(0,(int)x), y0=std::max(0,(int)y);
        int x1=std::min(640,(int)x+w), y1=std::min(480,(int)y+h);
        if(x0>=x1 || y0>=y1 || !panel_handle) return;
        // Native rectangle: (479-y, x). Batch up to 8 native rows.
        static uint16_t pixels[480*8];
        int nw=y1-y0;
        std::fill_n(pixels,nw*8,c);
        for(int ny=x0;ny<x1;ny+=8) {
            int end=std::min(ny+8,x1);
            esp_lcd_panel_draw_bitmap(panel_handle,480-y1,ny,480-y0,end,pixels);
        }
    }
};
RGBGraphics graphics;
}
Display::Display() {}
void Display::begin() {
    I2C_Init();
    TCA9554PWR_Init(0x00);
    Set_EXIO(EXIO_PIN8,Low);
    pinMode(LCD_Backlight_PIN,OUTPUT);
    digitalWrite(LCD_Backlight_PIN,LOW);
    LCD_Init();
    if(!panel_handle) { Serial.println("LCD initialization failed!"); return; }
    gfx=&graphics;
    gfx->fillScreen(BLACK);
    digitalWrite(LCD_Backlight_PIN,HIGH);
    gfx->setTextWrap(false);
    test_colors();
    gfx->fillScreen(BLACK);
    gfx->setTextColor(WHITE);
    gfx->setTextSize(5); gfx->setCursor(125,130); gfx->print("DroughtBot v1");
    gfx->setTextSize(3); gfx->setCursor(221,230); gfx->print("Every drop,");
    gfx->setCursor(104,270); gfx->print("intelligently delivered");
    delay(2000); gfx->fillScreen(BLACK);
}
void Display::set_header(String text) {
    if(!gfx) return;
    gfx->fillRect(0,0,640,80,CYAN);
    gfx->setTextSize(5); gfx->setTextColor(BLACK);
    gfx->setCursor(16,20); gfx->print(text);
}
void Display::set_line(int line,String text) {
    if(!gfx || line<0 || line>=4) return;
    int y=90+line*95;
    gfx->fillRect(0,y,640,95,BLACK);
    gfx->setTextSize(4); gfx->setTextColor(WHITE);
    gfx->setCursor(16,y+25); gfx->print(text);
}
void Display::test_colors() {
    if(!gfx) return;
    gfx->fillRect(0,0,213,60,RED);
    gfx->fillRect(213,0,213,60,GREEN);
    gfx->fillRect(426,0,214,60,BLUE);
    delay(200);
}
