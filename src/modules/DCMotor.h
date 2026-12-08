#ifndef SAK_MODULE_DC_MOTOR_H
#define SAK_MODULE_DC_MOTOR_H

/*
  DCMOTOR (via un pont en H : L298N, L9110…)
    -> /setup/DCmotor [PIN_A, PIN_B, SPEED_PIN]
    <- /DCmotor/N/status N
    -> /DCmotor/N/speed [SPEED]    0 à 100 (%)
    <- /DCmotor/N/speed/status SPEED
    -> /DCmotor/N/dir [DIR]        -1 : arrière, 0 : arrêt, 1 : avant
                                   (seul le signe compte : -5 = -1)
    <- /DCmotor/N/dir/status DIR

  Le moteur démarre à l'arrêt, vitesse 0.
  Seule SPEED_PIN utilise un canal PWM, partagé avec PWM et servo.
*/

#include "PwmChannels.h"

class DCMotor : public sak::Device {
    uint8_t pinA;
    uint8_t pinB;
    uint8_t pinSpeed;
    int32_t speed = 0;
    int32_t dir = 0;

    void applyDir() {
      digitalWrite(pinA, dir < 0 ? HIGH : LOW);
      digitalWrite(pinB, dir > 0 ? HIGH : LOW);
    }

  public :
    explicit DCMotor(const sak::Message& setup)
      : pinA(setup.getInt(0)), pinB(setup.getInt(1)), pinSpeed(setup.getInt(2)) {
      uint8_t ch = pwmShared::driver().attach(pinSpeed);
      if (!pwmShared::attached(ch)) { fail(pwmShared::attachError(pinSpeed, ch)); return; }
      pwmShared::reservePair(pinSpeed, ch);

      pinMode(pinA, OUTPUT);
      pinMode(pinB, OUTPUT);
      applyDir();
      pwmShared::driver().write(pinSpeed, 0);

      addCommand("speed", "i", [this](const sak::Message& m) {
        speed = pwmShared::clamp(m.getInt(0), 0, 100);
        pwmShared::driver().write(pinSpeed, speed * 255 / 100);
        reply("speed", speed);
      });
      addCommand("dir", "i", [this](const sak::Message& m) {
        int32_t v = m.getInt(0);
        dir = (v > 0) - (v < 0);
        applyDir();
        reply("dir", dir);
      });
    }
};
SAK_REGISTER_DEVICE_USING(DCMotor, "DCmotor", "iii", 8, pwmShared::channels())

#endif
