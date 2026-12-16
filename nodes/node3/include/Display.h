#pragma once
#include <Arduino.h>
#include <Adafruit_GFX.h>


class Display
{
private:
    Adafruit_GFX *gfx;

    int _width = 640;
    int _height = 480;

    int _head_cursor_y = 50;
    int _head_box_y[2] = {0, 65};

    int _msg_box_y[2] = {70, _height - 40};
    int _msg_cursor_y = _msg_box_y[0] + 30;

    int _btn_box_y[2] = {_height-50, _height};
    int _btn_cursor_y = _height - 10;
    int _btn_cursor_x[3] = {84,264,630}; // CHANGE TO CORRECT POS
    int _btn_length[3] = {0,0,0};

    int _break = 7;

public:
    /**
     * Create display object and configure SPI.
     */
    Display();

    /**
     * Initialize the display and show the startup screen.
     * Must be called in setup() before using other functions.
     */
    bool begin();

    /**
     * Set the header text at the top of the display.
     * Replaces the previous header.
     *
     * @param text Text to display in the header.
     */
    void set_header(char *text);

    void set_message(char *text);

    void set_button(char *text[3]);

    void clear_message();

    void clear_button();

    void clear_header();

    void mark_series(int i, uint8_t id);

    void unmark_series(int i, uint8_t id);

    void choose_series(uint8_t nr_of_series, uint8_t series_ids[16]);
};
