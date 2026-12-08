#ifndef SAK_MODULE_STEPPER_H
#define SAK_MODULE_STEPPER_H

/*
  STEPPER (moteur pas à pas)

    -> /setup/stepper [DIR_PIN, STEP_PIN]               2 fils : driver STEP/DIR (A4988, DRV8825, TMC…)
    -> /setup/stepper [PIN_A, PIN_B, PIN_C, PIN_D]      4 fils : bobines en direct (28BYJ-48 + ULN2003…)
       signature "ii[ii]" : 2 ou 4 broches, le nombre choisit le mode
    <- /stepper/N/status N
    -> /stepper/N/speed [SPEED]     0 à 100, défaut 50, sauvegardé par /burn
    <- /stepper/N/speed/status SPEED
    -> /stepper/N/dist [STEPS]      >0 : sens horaire, <0 : anti-horaire
                                    remplace le déplacement en cours, 0 : arrêt
    <- /stepper/N/dist/status STEPS
    <- /stepper/N/dist/status 0     quand le déplacement est terminé

  Un pas à la fois dans update() : le moteur ne bloque plus le reste de
  l'ESP (l'ancien code faisait un delay() à chaque pas en 4 fils).
  Vitesse 0 : un pas toutes les 20 ms (50 pas/s). Vitesse 100 : toutes les 3 ms (≈333 pas/s).
*/

#include "../core/Core.h"

class Stepper : public sak::Device {
    static const uint32_t SLOWEST_MS = 20;
    static const uint32_t FASTEST_MS = 3;

    uint8_t  pins[4];
    bool     fourWires;
    int32_t  speed = 50;
    uint32_t stepInterval = 0;
    uint32_t remaining = 0;
    bool     forward = true;
    uint8_t  phase = 0;           // bobine active, en 4 fils
    uint32_t lastStepAt = 0;

    void setSpeed(int32_t value) {
      speed = value < 0 ? 0 : (value > 100 ? 100 : value);
      stepInterval = SLOWEST_MS - (uint32_t)speed * (SLOWEST_MS - FASTEST_MS) / 100;
    }

    void step() {
      if (fourWires) {
        // Une bobine à la fois (wave drive), dans un sens ou dans l'autre.
        phase = forward ? (phase + 1) % 4 : (phase + 3) % 4;
        for (uint8_t i = 0; i < 4; i++) digitalWrite(pins[i], i == phase ? HIGH : LOW);
      } else {
        digitalWrite(pins[0], forward ? HIGH : LOW);   // DIR
        digitalWrite(pins[1], HIGH);                   // impulsion STEP
        delayMicroseconds(5);
        digitalWrite(pins[1], LOW);
      }
    }

  public :
    explicit Stepper(const sak::Message& setup) : fourWires(setup.size() == 4) {
      for (uint8_t i = 0; i < 4; i++) pins[i] = i < setup.size() ? setup.getInt(i) : 255;
      for (uint8_t i = 0; i < setup.size(); i++) {
        pinMode(pins[i], OUTPUT);
        digitalWrite(pins[i], LOW);
      }
      phase = 3;   // le premier pas en avant active la bobine A
      setSpeed(speed);

      addParam("speed", [this]() { return speed; }, [this](int32_t v) { setSpeed(v); });

      addCommand("dist", "i", [this](const sak::Message& m) {
        int32_t steps = m.getInt(0);
        forward = steps > 0;
        remaining = steps < 0 ? -steps : steps;
        reply("dist", steps);
      });
    }

    void update() override {
      if (remaining == 0) return;
      uint32_t now = millis();
      if (now - lastStepAt < stepInterval) return;
      lastStepAt = now;
      step();
      if (--remaining == 0) reply("dist", 0);
    }
};
SAK_REGISTER_DEVICE(Stepper, "stepper", "ii[ii]", 8)

#endif
