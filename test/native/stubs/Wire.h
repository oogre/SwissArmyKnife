// Faux Wire (I2C) pour les tests sur ordinateur.
// stub::i2cPresent[adresse] décide si un module répond (ACK).
#ifndef WIRE_STUB_H
#define WIRE_STUB_H

#include <cstdint>

namespace stub {
  extern bool i2cPresent[128];
}

class TwoWire {
  public :
    int      begins = 0;
    uint16_t timeout = 50;
    uint8_t  txAddress = 0;
    bool begin() { begins++; return true; }
    void setTimeOut(uint16_t ms) { timeout = ms; }
    void beginTransmission(uint8_t address) { txAddress = address; }
    uint8_t endTransmission() { return txAddress < 128 && stub::i2cPresent[txAddress] ? 0 : 2; }
};

extern TwoWire Wire;

#endif
