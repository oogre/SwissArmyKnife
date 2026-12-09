#ifndef ECHO_TIMER_H
#define ECHO_TIMER_H

/*
  Mesure la durée d'une impulsion sur une broche, par interruption, sans
  bloquer (utilisé par modules/UltraSonic.h).

  L'interruption est définie dans EchoTimer.cpp, et pas ici : sur ESP32, une
  fonction IRAM_ATTR définie dans un header (donc inline) fait échouer
  l'édition de liens ("dangerous relocation: l32r: literal placed after use").
*/

#include <Arduino.h>

struct EchoTimer {
  uint8_t pin = 255;
  // Écrits par l'interruption : volatile pour que le code principal voie leur valeur à jour.
  volatile uint32_t riseUs = 0;
  volatile uint32_t fallUs = 0;
  volatile bool     done = false;

  void attach(uint8_t echoPin);
  void detach();

  void     reset()            { riseUs = 0; fallUs = 0; done = false; }
  bool     ready() const      { return done && riseUs != 0; }
  uint32_t durationUs() const { return fallUs - riseUs; }
};

#endif
