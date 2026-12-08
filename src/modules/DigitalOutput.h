#ifndef SAK_MODULE_DIGITAL_OUTPUT_H
#define SAK_MODULE_DIGITAL_OUTPUT_H

/*
  OUTPUT (LED, relais…)
    -> /setup/output [PIN]
    <- /output/N/status N
    -> /output/N/run [VALUE]      0 = LOW, autre = HIGH
    <- /output/N/run/status VALUE
*/

#include "../core/Core.h"

class DigitalOutput : public sak::Device {
    uint8_t pin;
    int32_t value = 0;
  public :
    explicit DigitalOutput(const sak::Message& setup) : pin(setup.getInt(0)) {
      pinMode(pin, OUTPUT);
      addCommand("run", "i", [this](const sak::Message& m) {
        value = m.getInt(0) == 0 ? 0 : 1;
        digitalWrite(pin, value ? HIGH : LOW);
        reply("run", value);
      });
    }
};
SAK_REGISTER_DEVICE(DigitalOutput, "output", "i", 16)

#endif
