// Faux Adafruit_NeoPixel : garde les couleurs envoyées et compte les show().
#ifndef ADAFRUIT_NEOPIXEL_STUB_H
#define ADAFRUIT_NEOPIXEL_STUB_H

#include "Arduino.h"
#include <vector>

#define NEO_GRB    0x52
#define NEO_KHZ800 0x0000

namespace stub { extern bool neoPixelMemoryOk; }

class Adafruit_NeoPixel {
  public :
    std::vector<uint32_t> shown;     // couleurs après luminosité, au dernier show()
    std::vector<uint32_t> buffer;
    uint8_t brightness = 255;
    int16_t pin;
    int shows = 0;
    bool begun = false;
    static Adafruit_NeoPixel*& last() { static Adafruit_NeoPixel* p = nullptr; return p; }

    Adafruit_NeoPixel(uint16_t n, int16_t p, uint16_t) : pin(p) {
      if (stub::neoPixelMemoryOk) buffer.assign(n, 0);
      last() = this;
    }
    static uint32_t Color(uint8_t r, uint8_t g, uint8_t b) { return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b; }
    uint16_t numPixels() const { return buffer.size(); }
    void begin() { begun = true; }
    void setBrightness(uint8_t b) { brightness = b; }
    void setPixelColor(uint16_t n, uint32_t c) {
      uint8_t r = (c >> 16) * brightness / 255, g = ((c >> 8) & 0xFF) * brightness / 255, b = (c & 0xFF) * brightness / 255;
      buffer[n] = Color(r, g, b);
    }
    void show() { shown = buffer; shows++; }
};

#endif
