// Faux DIYables_LCD_I2C : enregistre les appels dans log.
#ifndef DIYABLES_LCD_I2C_STUB_H
#define DIYABLES_LCD_I2C_STUB_H

#include "Arduino.h"
#include "Wire.h"
#include <string>

class DIYables_LCD_I2C {
  public :
    uint8_t addr, cols, rows;
    std::string log;
    static DIYables_LCD_I2C*& last() { static DIYables_LCD_I2C* p = nullptr; return p; }

    DIYables_LCD_I2C(uint8_t a, uint8_t c, uint8_t r, TwoWire&) : addr(a), cols(c), rows(r) { last() = this; }
    void note(const std::string& s) { log += s + ";"; }
    void init() { note("init"); }
    void clear() { note("clear"); }
    void clearRow(uint8_t r) { note("clearRow" + std::to_string(r)); }
    void home() { note("home"); }
    void display() { note("display"); }
    void noDisplay() { note("noDisplay"); }
    void backlight() { note("backlight"); }
    void noBacklight() { note("noBacklight"); }
    void cursor() { note("cursor"); }
    void noCursor() { note("noCursor"); }
    void blink() { note("blink"); }
    void noBlink() { note("noBlink"); }
    void leftToRight() { note("leftToRight"); }
    void rightToLeft() { note("rightToLeft"); }
    void autoscroll() { note("autoscroll"); }
    void noAutoscroll() { note("noAutoscroll"); }
    void setCursor(uint8_t c, uint8_t r) { note("setCursor" + std::to_string(c) + "," + std::to_string(r)); }
    void print(const String& s) { note(std::string("print:") + s.c_str()); }
    void drawProgressBar(uint8_t row, uint8_t percent) { note("bar" + std::to_string(row) + "," + std::to_string(percent)); }
    bool isConnected() { return stub::i2cPresent[addr]; }
};

#endif
