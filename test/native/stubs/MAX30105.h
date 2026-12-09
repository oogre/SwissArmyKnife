// Faux MAX30105 (SparkFun) : stub::maxSamples contient les échantillons IR à venir.
#ifndef MAX30105_STUB_H
#define MAX30105_STUB_H

#include "Arduino.h"
#include "Wire.h"
#include <deque>

#define MAX30105_ADDRESS   0x57
#define I2C_SPEED_STANDARD 100000
#define I2C_SPEED_FAST     400000

namespace stub {
  extern bool maxBeginOk;
  extern uint32_t maxSpeed;
  extern std::deque<uint32_t> maxSamples;   // arrivent dans le capteur
}

class MAX30105 {
    std::deque<uint32_t> fifo;
  public :
    bool begin(TwoWire&, uint32_t speed, uint8_t) { stub::maxSpeed = speed; return stub::maxBeginOk; }
    void setup() {}
    void setPulseAmplitudeRed(uint8_t) {}
    uint16_t check() {
      uint16_t n = stub::maxSamples.size();
      while (!stub::maxSamples.empty()) { fifo.push_back(stub::maxSamples.front()); stub::maxSamples.pop_front(); }
      return n;
    }
    uint8_t available() { return fifo.size(); }
    uint32_t getFIFOIR() { return fifo.front(); }
    void nextSample() { fifo.pop_front(); }
    void clearFIFO() { fifo.clear(); }
};

#endif
