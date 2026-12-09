#ifndef SAK_MODULE_ENCODER_H
#define SAK_MODULE_ENCODER_H

/*
  ENCODER (encodeur rotatif)
    -> /setup/encoder [DT, CLK]
    <- /encoder/N/status N
    <- /encoder/N VALUE              position en crans (int32), à chaque changement
    -> /encoder/N/reset              remet la position à 0
    <- /encoder/N/reset/status 0
    -> /encoder/N/delay  [ms]        défaut 0     (hérité de Sensor)
    -> /encoder/N/active [0|1]                    (hérité de Sensor)
    -> /encoder/N/strob  [0|1]       0 : envoi sur changement, 1 : envoi continu

  Le comptage est fait par le matériel (PCNT) : aucun cran n'est perdu,
  même avec un delay élevé. L'ESP32 a 8 compteurs, d'où le max de 8.
*/

#include "../core/Core.h"
#include <ESP32Encoder.h>

class Encoder : public sak::Sensor<int32_t> {
    // Membre direct (pas de pointeur) : créé et détruit avec le composant,
    // pas de new / delete à gérer.
    ESP32Encoder encoder;
  public :
    explicit Encoder(const sak::Message& setup)
      : Sensor(0) {
      encoder.attachHalfQuad(setup.getInt(0), setup.getInt(1));   // DT, CLK
      encoder.setCount(0);
      addCommand("reset", "", [this](const sak::Message&) {
        encoder.setCount(0);
        reply("reset", 0);
      });
    }

    int32_t read() override {
      return encoder.getCount() / 2;   // half-quad : 2 impulsions par cran
    }
};
SAK_REGISTER_DEVICE(Encoder, "encoder", "ii", 8)

#endif
