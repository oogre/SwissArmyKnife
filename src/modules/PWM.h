#ifndef SAK_MODULE_PWM_H
#define SAK_MODULE_PWM_H

/*
  PWM (LED variable, ventilateur…) – 1000 Hz, 8 bits
    -> /setup/PWM [PIN]
    <- /PWM/N/status N
    -> /PWM/N/run [VALUE]          0 à 255
    <- /PWM/N/run/status VALUE

  Partage les 8 canaux PWM avec servo et DCmotor (voir PwmChannels.h).
*/

#include "PwmChannels.h"

class PwmOutput : public sak::Device {
    uint8_t pin;
    int32_t value = 0;
  public :
    explicit PwmOutput(const sak::Message& setup) : pin(setup.getInt(0)) {
      uint8_t ch = pwmShared::driver().attach(pin);
      if (!pwmShared::attached(ch)) { fail(pwmShared::attachError(pin, ch)); return; }
      pwmShared::reservePair(pin, ch);

      addCommand("run", "i", [this](const sak::Message& m) {
        value = pwmShared::clamp(m.getInt(0), 0, 255);
        pwmShared::driver().write(pin, value);
        reply("run", value);
      });
    }
};
SAK_REGISTER_DEVICE_USING(PwmOutput, "PWM", "i", 8, pwmShared::channels())

#endif
