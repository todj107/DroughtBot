#include "Display.h"
#include "Display_ST7701.h"
#include "I2C_Driver.h"
#include <algorithm>
#include <Adafruit_GFX.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>



namespace {
constexpr int16_t INDENT = 1;
constexpr uint16_t BLACK=0x0000, WHITE=0xFFFF, CYAN=0x07FF;
constexpr uint16_t RED=0xF800, GREEN=0x07E0, BLUE=0x001F;
// Native panel is portrait; map landscape coordinates to native RGB coordinates.
class RGBGraphics : public Adafruit_GFX {
public:
    RGBGraphics() : Adafruit_GFX(640, 480) {}

    void drawPixel(int16_t x, int16_t y, uint16_t c) override {
        fillRect(x,y,1,1,c);
    }

    void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) override {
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
};//Class

RGBGraphics graphics;
} //namespace

Display::Display() {}

bool Display::begin() {
    I2C_Init();
    TCA9554PWR_Init(0x00);
    Set_EXIO(EXIO_PIN8,Low);
    pinMode(LCD_Backlight_PIN,OUTPUT);
    digitalWrite(LCD_Backlight_PIN,LOW);
    LCD_Init();
    delay(150);
    if(!panel_handle) { 
        Serial.println("LCD initialization failed!");
        return false; 
    }

    gfx=&graphics;
    gfx->fillScreen(BLACK);
    delay(50);
    digitalWrite(LCD_Backlight_PIN,HIGH);

    return true;
}

void Display::clear_header() {
    gfx->fillRect(0, _head_box_y[0], _width, _head_box_y[1] - _head_box_y[0], CYAN);
}

void Display::clear_message() {
    gfx->fillRect(0, _msg_box_y[0], _width, _msg_box_y[1] - _msg_box_y[0], BLACK);
}

void Display::clear_button() {
    gfx->fillRect(0, _btn_box_y[0],
                  _width, _btn_box_y[1] - _btn_box_y[0], BLACK);
}

void Display::set_header(char *text) {
    clear_header();
    gfx->setFont(&FreeSansBold9pt7b);
    gfx->setTextSize(3);
    gfx->setTextWrap(false);
    gfx->setTextColor(BLACK);
    gfx->setCursor(INDENT, _head_cursor_y);
    gfx->print(text);
}

void Display::set_message(char *text) {
    clear_message();
    gfx->setTextWrap(true);
    gfx->setFont(&FreeSans9pt7b);
    gfx->setTextSize(2);
    gfx->setTextWrap(true);
    gfx->setTextColor(WHITE);
    gfx->setCursor(INDENT, _msg_cursor_y);   // baseline, not top
    gfx->print(text);
}

void Display::set_button(char *text[3]) {
    clear_button();

    gfx->setFont(&FreeSans9pt7b);
    gfx->setTextSize(2);
    gfx->setTextWrap(false);
    gfx->setTextColor(WHITE);

    int16_t x1, y1;
    uint16_t w, h;
    for (int i = 0; i < 3; i++) {
        uint32_t t0 = micros();
        gfx->getTextBounds(text[i], _btn_cursor_x[i], _btn_cursor_y, &x1, &y1, &w, &h);

        if (i == 2) {
            Serial.println(w);
            gfx->setCursor(_btn_cursor_x[i] - w, _btn_cursor_y);
        }
        else {
            Serial.println(w);
            gfx->setCursor(_btn_cursor_x[i] - w/2, _btn_cursor_y);
        }
        
        gfx->print(text[i]);
        Serial.printf("btn%d draw=%lu us  heap=%u  psram=%u\n",
                  i, (unsigned long)(micros() - t0),
                  ESP.getFreeHeap(), ESP.getFreePsram());
    }   
}

void Display::mark_series(int i, uint8_t id) {
    if (i > _break) {
        gfx->fillRect(_width/2, _msg_cursor_y + (i -2- _break)*40 + 5, _width/2, 40, WHITE);
        gfx->setCursor(_width/2, _msg_cursor_y + (i-1-_break)*40);
    }
    else {
        gfx->fillRect(0, _msg_cursor_y + (i-1)*40 + 5, _width/2 - 5, 40, WHITE);
        gfx->setCursor(INDENT, _msg_cursor_y + i*40);
    }
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "Series id: %d", id);
    gfx->setTextColor(BLACK);
    gfx->print(buffer);
    gfx->setTextColor(WHITE);
}

void Display::unmark_series(int i, uint8_t id) {
    if (i > _break) {
        gfx->fillRect(_width/2, _msg_cursor_y + (i -2- _break)*40 + 5, _width/2, 40, BLACK);
        gfx->setCursor(_width/2, _msg_cursor_y + (i-1-_break)*40);
    }
    else {
        gfx->fillRect(0, _msg_cursor_y + (i-1)*40 + 5, _width/2 - 5, 40, BLACK);
        gfx->setCursor(INDENT, _msg_cursor_y + i*40);
    }
    
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "Series id: %d", id);
    gfx->setTextColor(WHITE);
    gfx->print(buffer);
}

void Display::choose_series(uint8_t nr_of_series, uint8_t series_ids[10]) {
    // line toggle 20px
    clear_message();
    gfx->setTextSize(2);
    char buffer[32];
    for (int i = 0; i < nr_of_series; i++) {
        if (i > _break) {
            gfx->setCursor(_width/2, _msg_cursor_y + (i-1-_break)*40);
        }
        else {
            gfx->setCursor(INDENT, _msg_cursor_y + i*40);
        }

        snprintf(buffer, sizeof(buffer), "Series id: %d", series_ids[i]);
        gfx->print(buffer);
    }
}