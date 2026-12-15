#include "Display.h"
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>

#define LCD_BL   14
#define LCD_DC   11
#define LCD_CS   12
#define LCD_SCK  10
#define LCD_MOSI 13
#define LCD_RST   9

#define INDENT 3
#define LINE_BREAK 10

/**
 * 
 * Number of characters pert line, with font size,
 *      - 1: 26 chars (size (6x8))
 *      - 2: 13 chars (size (12x16))
 * 
 * God line break size:
 *      - 1: ca 10px
 *      - 2: ca 15px
 */

Display::Display() {
    bus = new Arduino_HWSPI(
        LCD_DC,
        LCD_CS,
        LCD_SCK,
        LCD_MOSI
    );

    gfx = new Arduino_ST7789(
        bus,
        LCD_RST,
        1,          // Rotation
        true,       // IPS
        170, 320,   // Resolution
        35, 0, 35, 0
    );
}

bool Display::begin() {
    if (!gfx->begin()) {
        return false;
    }

    gfx->fillScreen(RGB565_BLACK);
    gfx->setTextSize(2);
    gfx->setTextColor(RGB565_WHITE);
    gfx->setCursor(3, 50);
    gfx->print("DroughtBot v1");

    return true;
}
void Display::clear_header() {
    gfx->fillRect(0, _head_box_y[0], _width, _head_box_y[1] - _head_box_y[0], RGB565_CYAN);
}

void Display::clear_message() {
    gfx->fillRect(0, _msg_box_y[0], _width, _msg_box_y[1] - _msg_box_y[0], RGB565_BLACK);
}

void Display::clear_button(int btn) {
    gfx->fillRect(_btn_cursor_x[btn], _btn_box_y[0],
                  _btn_length[btn], _btn_box_y[1] - _btn_box_y[0], RGB565_BLACK);
}

void Display::set_header(char *text) {
    clear_header();
    gfx->setFont(&FreeSansBold9pt7b);
    gfx->setTextSize(1);
    gfx->setTextWrap(false);
    gfx->setTextColor(RGB565_BLACK);
    gfx->setCursor(INDENT, _head_cursor_y);
    gfx->print(text);
}

void Display::set_message(char *text) {
    clear_message();
    gfx->setFont(&FreeSans9pt7b);
    gfx->setTextSize(1);
    gfx->setTextWrap(true);
    gfx->setTextColor(RGB565_WHITE);
    gfx->setCursor(INDENT, _msg_box_y[0] + 18);   // baseline, not top
    gfx->print(text);
}

void Display::set_button(int btn, char *text) {
    clear_button(btn);                            // uses the previous text's width

    gfx->setFont(&FreeSans9pt7b);
    gfx->setTextSize(1);
    gfx->setTextWrap(false);
    gfx->setTextColor(RGB565_WHITE);

    int16_t x1, y1;
    uint16_t w, h;
    gfx->getTextBounds(text, _btn_cursor_x[btn], _btn_cursor_y, &x1, &y1, &w, &h);
    _btn_length[btn] = w + 4;                     // small margin

    gfx->setCursor(_btn_cursor_x[btn], _btn_cursor_y);
    gfx->print(text);
}