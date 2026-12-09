// Faux pwmWrite (ESP32-ESP32S2-AnalogWrite) pour les tests sur ordinateur.
// Reproduit l'attribution des canaux et les codes d'erreur 254 / 255.
#ifndef PWM_WRITE_STUB_H
#define PWM_WRITE_STUB_H

#include <cstdint>
#include <map>

class Pwm {
  public :
    struct mem_t { int pin = 255; };
    const uint8_t chMax = 16;
    mem_t mem[16];
    std::map<int, uint32_t> duty;     // dernière valeur écrite par broche
    std::map<int, float>    servo;    // dernière position servo par broche
    std::map<int, uint32_t> freq;     // dernière fréquence demandée par broche

    static bool isPwmPin(int pin) { return pin >= 0 && pin < 34; }  // 34..39 : entrées seules

    uint8_t attached(int pin) {
      if (!isPwmPin(pin)) return 254;
      bool freeCh = false;
      for (uint8_t ch = 0; ch < chMax; ch++) {
        if (mem[ch].pin == pin) return ch;
        if (mem[ch].pin == 255) freeCh = true;
      }
      return freeCh ? 253 : 255;
    }
    uint8_t attach(int pin) {
      uint8_t ch = attached(pin);
      if (ch != 253) return ch;
      for (uint8_t c = 0; c < chMax; c++) {
        if (mem[c].pin == 255) { mem[c].pin = pin; return c; }
      }
      return 255;
    }
    // Comme la vraie bibliothèque : attache sur ce canal s'il est libre, sans
    // vérifier que la broche sait faire du PWM, et renvoie ch dans tous les cas.
    uint8_t attach(int pin, int ch) {
      if (mem[ch].pin == 255) mem[ch].pin = pin;
      return ch;
    }
    uint8_t firstFreeCh() {
      for (uint8_t c = 0; c < chMax; c++) if (mem[c].pin == 255) return c;
      return 255;
    }
    uint8_t attachServo(int pin) { return attach(pin); }
    float write(int pin, uint32_t d) { duty[pin] = d; return 0; }
    float write(int pin, uint32_t d, uint32_t f, uint8_t) { duty[pin] = d; freq[pin] = f; return f; }
    float writeServo(int pin, float v) { servo[pin] = v; return v; }

    void reset() { for (uint8_t c = 0; c < chMax; c++) mem[c].pin = 255; duty.clear(); servo.clear(); freq.clear(); }
};

#endif
