// Faux Adafruit_SSD1306 : compte les rafraîchissements, garde la dernière image.
#ifndef ADAFRUIT_SSD1306_STUB_H
#define ADAFRUIT_SSD1306_STUB_H

#include "Arduino.h"
#include "Wire.h"
#include <vector>

#define SSD1306_SWITCHCAPVCC 0x02
#define SSD1306_WHITE 1

namespace stub { extern bool ssd1306BeginOk; }

class Adafruit_SSD1306 {
  public :
    uint8_t w, h, addr = 0;
    int displays = 0;
    std::vector<uint8_t> shown;
    static Adafruit_SSD1306*& last() { static Adafruit_SSD1306* p = nullptr; return p; }

    Adafruit_SSD1306(uint8_t w, uint8_t h, TwoWire*) : w(w), h(h) { last() = this; }
    bool begin(uint8_t, uint8_t a) { addr = a; return stub::ssd1306BeginOk; }
    void clearDisplay() { shown.assign(w * h / 8, 0); }
    void drawBitmap(int16_t, int16_t, const uint8_t* bmp, int16_t bw, int16_t bh, uint16_t) {
      shown.assign(bmp, bmp + bw * bh / 8);
    }
    void display() { displays++; }
};

#endif
