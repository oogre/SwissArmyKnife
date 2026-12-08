// Faux ESP32Encoder pour les tests sur ordinateur.
#ifndef ESP32_ENCODER_STUB_H
#define ESP32_ENCODER_STUB_H

#include <cstdint>
#include <vector>

class ESP32Encoder {
  public :
    int dt = -1, clk = -1;
    int64_t count = 0;
    ESP32Encoder() { instances().push_back(this); }
    // Permet aux tests de retrouver les encodeurs créés et de simuler une rotation.
    static std::vector<ESP32Encoder*>& instances() { static std::vector<ESP32Encoder*> all; return all; }
    void attachHalfQuad(int a, int b) { dt = a; clk = b; }
    void setCount(int64_t v) { count = v; }
    int64_t getCount() { return count; }
};

#endif
