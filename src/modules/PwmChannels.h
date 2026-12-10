#ifndef SAK_MODULE_PWM_CHANNELS_H
#define SAK_MODULE_PWM_CHANNELS_H

/*
  Partagé par PWM.h, Servo.h, DCMotor.h et Tone.h.

  L'ESP32 a 16 canaux PWM (LEDC), regroupés par paires sur 8 timers :
  les deux canaux d'une paire ont forcément la même fréquence. Un servo
  (50 Hz) ne peut donc pas partager sa paire avec un PWM (1000 Hz).
  Chaque composant réserve une paire entière, d'où 8 composants au plus,
  tous types confondus. C'est ce que compte la ressource pwmChannels().
*/

#include "../core/Core.h"
#include <pwmWrite.h>

namespace pwmShared {

  // Le pilote de la bibliothèque pwmWrite, unique pour tous les composants.
  inline Pwm& driver() {
    static Pwm pwm;
    return pwm;
  }

  // Les 8 paires de canaux, partagées par PWM, servo, DCmotor et tone.
  inline sak::Resource& channels() {
    static sak::Resource r("PWM channel", 8);
    return r;
  }

  // pwmWrite renvoie le canal attribué (0 à 15), ou un code d'erreur.
  inline bool attached(uint8_t ch) { return ch < 16; }

  inline String attachError(uint8_t pin, uint8_t ch) {
    if (ch == 254) return "pin " + String((int)pin) + " can't output PWM";
    return "no free PWM channel";
  }

  // Marque l'autre canal de la paire comme occupé par la même broche,
  // pour que pwmWrite ne le donne pas à un composant d'une autre fréquence.
  inline void reservePair(uint8_t pin, uint8_t ch) {
    driver().mem[ch % 2 == 0 ? ch + 1 : ch - 1].pin = pin;
  }

  inline int32_t clamp(int32_t v, int32_t lo, int32_t hi) {
    return v < lo ? lo : (v > hi ? hi : v);
  }
}

#endif
