#pragma once
#include <Arduino.h>
#include <Adafruit_GFX.h>
class Display {
private:
    Adafruit_GFX *gfx = nullptr;
public:
    Display();
    void begin();
    void set_header(String text);
    void set_line(int line, String text);
    void test_colors();
};
