#ifndef SAK_MODULE_DC_MOTOR_H
#define SAK_MODULE_DC_MOTOR_H

/*
  DCMOTOR (moteur à courant continu, via un pont en H)

  3 broches : L298N, L9110 avec broche ENABLE…
    -> /setup/DCmotor [PIN_A, PIN_B, SPEED_PIN]
       A et B donnent le sens, SPEED_PIN reçoit le PWM (la vitesse).
  2 broches : DRV8833, TB6612 sans PWMA, MX1508…
    -> /setup/DCmotor [IN1, IN2]
       le PWM va sur IN1 (avant) ou sur IN2 (arrière), l'autre reste à 0.
  Signature "ii[i]" : le nombre de broches choisit le mode.

    <- /DCmotor/N/status N
    -> /DCmotor/N/speed [SPEED]    0 à 100 (%)
    <- /DCmotor/N/speed/status SPEED
    -> /DCmotor/N/dir [DIR]        -1 : arrière, 0 : arrêt, 1 : avant
                                   (seul le signe compte : -5 = -1)
    <- /DCmotor/N/dir/status DIR

  Le moteur démarre à l'arrêt, vitesse 0. Arrêt = roue libre (toutes les
  sorties à 0).

  Dans les deux modes, le moteur n'utilise qu'une paire de canaux PWM sur
  les 8 partagés avec PWM et servo : en 2 broches, IN1 et IN2 prennent les
  deux canaux de la même paire (même fréquence, 1000 Hz).
*/

#include "PwmChannels.h"

class DCMotor : public sak::Device {
    bool    twoPins;
    uint8_t pinA;
    uint8_t pinB;
    uint8_t pinSpeed;
    int32_t speed = 0;
    int32_t dir = 0;

    // Applique sens et vitesse sur les broches, selon le mode.
    void apply() {
      int32_t duty = speed * 255 / 100;
      Pwm& pwm = pwmShared::driver();
      if (twoPins) {
        pwm.write(pinA, dir > 0 ? duty : 0);
        pwm.write(pinB, dir < 0 ? duty : 0);
      } else {
        digitalWrite(pinA, dir < 0 ? HIGH : LOW);
        digitalWrite(pinB, dir > 0 ? HIGH : LOW);
        pwm.write(pinSpeed, duty);
      }
    }

    // 3 broches : seule SPEED_PIN est en PWM, sa paire de canaux est réservée.
    String attachThreePins() {
      uint8_t ch = pwmShared::driver().attach(pinSpeed);
      if (!pwmShared::attached(ch)) return pwmShared::attachError(pinSpeed, ch);
      pwmShared::reservePair(pinSpeed, ch);
      pinMode(pinA, OUTPUT);
      pinMode(pinB, OUTPUT);
      return "";
    }

    // 2 broches : IN1 et IN2 sur les deux canaux d'une même paire.
    // On vérifie tout avant d'attacher quoi que ce soit : en cas d'erreur,
    // aucun canal n'est occupé pour rien.
    String attachTwoPins() {
      Pwm& pwm = pwmShared::driver();
      if (pinA == pinB) return "IN1 and IN2 must be different pins";
      const uint8_t pins[2] = { pinA, pinB };
      for (uint8_t i = 0; i < 2; i++) {
        uint8_t state = pwm.attached(pins[i]);
        if (state == 254) return pwmShared::attachError(pins[i], 254);
        if (state < 16) return "pin " + String((int)pins[i]) + " is already used by another PWM component";
      }
      uint8_t ch = pwm.firstFreeCh();
      uint8_t partner = ch % 2 == 0 ? ch + 1 : ch - 1;
      if (ch >= 16 || pwm.mem[partner].pin != 255) return "no free PWM channel";
      pwm.attach(pinA, ch);
      pwm.attach(pinB, partner);
      return "";
    }

  public :
    explicit DCMotor(const sak::Message& setup)
      : twoPins(setup.size() == 2),
        pinA(setup.getInt(0)), pinB(setup.getInt(1)),
        pinSpeed(setup.size() > 2 ? setup.getInt(2) : 255) {
      String err = twoPins ? attachTwoPins() : attachThreePins();
      if (err.length()) { fail(err); return; }
      apply();

      addCommand("speed", "i", [this](const sak::Message& m) {
        speed = pwmShared::clamp(m.getInt(0), 0, 100);
        apply();
        reply("speed", speed);
      });
      addCommand("dir", "i", [this](const sak::Message& m) {
        int32_t v = m.getInt(0);
        dir = (v > 0) - (v < 0);
        apply();
        reply("dir", dir);
      });
    }
};
SAK_REGISTER_DEVICE_USING(DCMotor, "DCmotor", "ii[i]", 8, pwmShared::channels())

#endif
