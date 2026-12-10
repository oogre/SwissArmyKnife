#ifndef SAK_MODULE_TONE_H
#define SAK_MODULE_TONE_H

/*
  OUTPUT (LED, relais…)
    -> /setup/tone [PIN]
    <- /tone/N/status N
    -> /tone/N/tone [VALUE]      Frequency
    <- /tone/N/tone/status VALUE
*/

#include "../core/Core.h"

class Tone : public sak::Device {
    uint8_t pin;
    int32_t value = 0;
  public :
    explicit Tone(const sak::Message& setup) : pin(setup.getInt(0)) {
      addCommand("freq", "i", [this](const sak::Message& m) {
        value = m.getInt(0);
        if(value == 0){
            noTone(pin); 
        }else{
            tone(pin, value);
        }
        reply("freq", value);
      });
    }
};
SAK_REGISTER_DEVICE(Tone, "tone", "i", 16)

#endif
