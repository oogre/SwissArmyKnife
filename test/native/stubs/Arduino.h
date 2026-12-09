// Stub minimal de l'API Arduino pour compiler et tester le noyau sur ordinateur.
// Ne couvre que ce que src/core et src/modules utilisent.
#ifndef ARDUINO_STUB_H
#define ARDUINO_STUB_H

#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <string>

class String {
    std::string v;
  public :
    String() {}
    String(const char* s) : v(s ? s : "") {}
    String(const std::string& s) : v(s) {}
    String(char c) : v(1, c) {}
    String(int n) : v(std::to_string(n)) {}
    String(unsigned int n) : v(std::to_string(n)) {}
    String(long n) : v(std::to_string(n)) {}
    String(unsigned long n) : v(std::to_string(n)) {}
    String(float f) { char b[32]; snprintf(b, sizeof b, "%.2f", f); v = b; }

    unsigned int length() const { return (unsigned int)v.size(); }
    char charAt(unsigned int n) const { return n < v.size() ? v[n] : 0; }
    int indexOf(char c, unsigned int from = 0) const {
      size_t p = v.find(c, from); return p == std::string::npos ? -1 : (int)p;
    }
    String substring(unsigned int a, unsigned int b) const {
      if (a > v.size()) return String();
      if (b > v.size()) b = (unsigned int)v.size();
      return b > a ? String(v.substr(a, b - a)) : String();
    }
    String substring(unsigned int a) const { return substring(a, length()); }
    bool startsWith(const String& p) const { return v.compare(0, p.v.size(), p.v) == 0; }
    long toInt() const { return std::atol(v.c_str()); }
    float toFloat() const { return (float)std::atof(v.c_str()); }
    void trim() {
      size_t a = v.find_first_not_of(" \r\n\t"), b = v.find_last_not_of(" \r\n\t");
      v = a == std::string::npos ? "" : v.substr(a, b - a + 1);
    }
    const char* c_str() const { return v.c_str(); }

    String& operator+=(const String& o) { v += o.v; return *this; }
    friend String operator+(const String& a, const String& b) { return String(a.v + b.v); }
    friend String operator+(const String& a, const char* b) { return String(a.v + b); }
    friend String operator+(const char* a, const String& b) { return String(a + b.v); }
    bool operator==(const String& o) const { return v == o.v; }
    bool operator==(const char* o) const { return v == o; }
    bool operator!=(const String& o) const { return v != o.v; }
    bool operator!=(const char* o) const { return v != o; }
    friend bool operator==(const char* a, const String& b) { return b == a; }
};

#define INPUT        0x01
#define OUTPUT       0x03
#define INPUT_PULLUP 0x05
#define LOW  0
#define HIGH 1
#define CHANGE 0x03
#define IRAM_ATTR

namespace stub {
  extern uint32_t now;
  extern int pinModes[64];
  extern int digitalLevels[64];   // niveau imposé de l'extérieur (ce que lit digitalRead)
  extern int outputLevels[64];    // dernier niveau écrit par digitalWrite
  extern int risingEdges[64];     // nombre de passages LOW -> HIGH (impulsions)
  extern uint16_t analogLevels[64];
  extern uint16_t touchLevels[64];
  extern uint32_t nowUs;                           // micros()
  // interruptions attachées : fonction + argument par broche
  extern void (*isr[64])(void*);
  extern void* isrArg[64];
}
inline uint32_t millis() { return stub::now; }
inline uint32_t micros() { return stub::nowUs; }
inline void attachInterruptArg(uint8_t p, void (*fn)(void*), void* arg, int) { stub::isr[p] = fn; stub::isrArg[p] = arg; }
inline void detachInterrupt(uint8_t p) { stub::isr[p] = nullptr; stub::isrArg[p] = nullptr; }
inline void pinMode(uint8_t p, uint8_t m) { stub::pinModes[p] = m; }
inline int digitalRead(uint8_t p) { return stub::digitalLevels[p]; }
inline void digitalWrite(uint8_t p, uint8_t v) {
  if (v == HIGH && stub::outputLevels[p] == LOW) stub::risingEdges[p]++;
  stub::outputLevels[p] = v;
}
inline void delayMicroseconds(unsigned int) {}
inline uint16_t analogRead(uint8_t p) { return stub::analogLevels[p]; }
inline uint16_t touchRead(uint8_t p) { return stub::touchLevels[p]; }

#endif
