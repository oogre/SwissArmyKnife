#ifndef SAK_MODULE_TONE_H
#define SAK_MODULE_TONE_H

/*
  TONE (buzzer passif, petit haut-parleur…) – signal carré, 8 bits
    -> /setup/tone [PIN]
    <- /tone/N/status N
    -> /tone/N/freq [HZ]           0 : silence, 1 à 20000 : fréquence en Hz
    <- /tone/N/freq/status HZ

  Le son est un PWM à 50 % (moitié haut, moitié bas) dont on change la
  fréquence. On passe par pwmWrite, comme PWM, servo et DCmotor, et non
  par la fonction tone() d'Arduino : celle-ci prend toujours le canal
  LEDC 0, sans prévenir pwmWrite, et couperait le premier PWM, servo ou
  moteur créé. Elle ne sait pas non plus jouer deux sons à la fois.
  Ici, chaque tone a sa propre paire de canaux, donc sa propre fréquence :
  plusieurs sons en même temps sont possibles.

  Partage les 8 canaux PWM avec PWM, servo et DCmotor (voir PwmChannels.h).
  Un buzzer actif (qui sonne tout seul dès qu'on l'alimente) ne joue pas de
  notes : le piloter avec output.
*/

#include "PwmChannels.h"

class Tone : public sak::Device {
    uint8_t pin;
    int32_t freq = 0;

    static const uint8_t  RESOLUTION = 8;
    static const uint32_t HALF = 128;      // rapport cyclique 50 % en 8 bits

    void apply() {
      Pwm& pwm = pwmShared::driver();
      if (freq == 0) pwm.write(pin, 0);    // sortie à 0 : silence
      else pwm.write(pin, HALF, freq, RESOLUTION);
    }

  public :
    explicit Tone(const sak::Message& setup) : pin(setup.getInt(0)) {
      uint8_t ch = pwmShared::driver().attach(pin);
      if (!pwmShared::attached(ch)) { fail(pwmShared::attachError(pin, ch)); return; }
      pwmShared::reservePair(pin, ch);
      apply();

      addCommand("freq", "i", [this](const sak::Message& m) {
        freq = pwmShared::clamp(m.getInt(0), 0, 20000);
        apply();
        reply("freq", freq);
      });
    }
};
SAK_REGISTER_DEVICE_USING(Tone, "tone", "i", 8, pwmShared::channels())

#endif
