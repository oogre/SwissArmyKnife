// Faux SoftwareSerial (EspSoftwareSerial) pour les tests sur ordinateur.
// stub::serialIn[rx] : octets qui arrivent sur la broche RX.
// stub::serialOut[tx] : ce qui a été envoyé sur la broche TX.
#ifndef SOFTWARE_SERIAL_STUB_H
#define SOFTWARE_SERIAL_STUB_H

#include "Arduino.h"
#include <deque>
#include <map>
#include <string>

#define SWSERIAL_8N1 0

namespace stub {
  extern std::map<int, std::deque<char> > serialIn;
  extern std::map<int, std::string> serialOut;
}

class SoftwareSerial {
    int8_t rx = -1, tx = -1;
    bool valid = false;
  public :
    uint32_t baud = 0;
    void begin(uint32_t b, int, int8_t r, int8_t t, bool) {
      baud = b; rx = r; tx = t;
      // comme sur ESP32 : 34..39 en entrée seulement, 6..11 réservées à la flash
      bool rxOk = r >= 0 && r < 40 && !(r >= 6 && r <= 11);
      bool txOk = t == -1 || (t >= 0 && t < 34 && !(t >= 6 && t <= 11));
      valid = rxOk && txOk;
    }
    explicit operator bool() const { return valid; }
    int available() { return (int)stub::serialIn[rx].size(); }
    int read() {
      if (stub::serialIn[rx].empty()) return -1;
      char c = stub::serialIn[rx].front(); stub::serialIn[rx].pop_front();
      return (unsigned char)c;
    }
    size_t print(const String& s) { stub::serialOut[tx] += s.c_str(); return s.length(); }
    size_t print(const char* s) { stub::serialOut[tx] += s; return 0; }
};

#endif
