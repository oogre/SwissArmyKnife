// Faux DHT (Adafruit) : stub::dhtTemperature / dhtHumidity, NAN = pas de réponse.
#ifndef DHT_STUB_H
#define DHT_STUB_H

#include "Arduino.h"
#include <math.h>

static const uint8_t DHT11{11};
static const uint8_t DHT12{12};
static const uint8_t DHT21{21};
static const uint8_t DHT22{22};

namespace stub {
  extern float dhtTemperature, dhtHumidity;
  extern int dhtBegins;
}

class DHT {
  public :
    uint8_t pin, type;
    DHT(uint8_t p, uint8_t t, uint8_t = 6) : pin(p), type(t) {}
    void begin(uint8_t = 55) { stub::dhtBegins++; }
    float readTemperature(bool = false, bool = false) { return stub::dhtTemperature; }
    float readHumidity(bool = false) { return stub::dhtHumidity; }
};

#endif
