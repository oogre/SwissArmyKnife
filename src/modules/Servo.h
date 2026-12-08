#ifndef SAK_MODULE_SERVO_H
#define SAK_MODULE_SERVO_H

/*
  SERVO – 50 Hz
    -> /setup/servo [PIN]
    <- /servo/N/status N
    -> /servo/N/pos [POS]          0 à 180 (degrés)
    <- /servo/N/pos/status POS

  Partage les 8 canaux PWM avec PWM et DCmotor (voir PwmChannels.h).
*/

#include "PwmChannels.h"

class ServoMotor : public sak::Device {
    uint8_t pin;
    int32_t pos = 0;
  public :
    explicit ServoMotor(const sak::Message& setup) : pin(setup.getInt(0)) {
      uint8_t ch = pwmShared::driver().attachServo(pin);
      if (!pwmShared::attached(ch)) { fail(pwmShared::attachError(pin, ch)); return; }
      pwmShared::reservePair(pin, ch);

      addCommand("pos", "i", [this](const sak::Message& m) {
        pos = pwmShared::clamp(m.getInt(0), 0, 180);
        pwmShared::driver().writeServo(pin, (float)pos);
        reply("pos", pos);
      });
    }
};
SAK_REGISTER_DEVICE_USING(ServoMotor, "servo", "i", 8, pwmShared::channels())

#endif
