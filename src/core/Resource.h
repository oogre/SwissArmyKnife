#ifndef SAK_CORE_RESOURCE_H
#define SAK_CORE_RESOURCE_H

/*
  Resource : une ressource matérielle limitée, partagée entre plusieurs
  types de composants (canaux PWM, compteurs PCNT, canaux RMT…).

  Déclaration (une seule fois, dans un header de modules/) :

    inline sak::Resource& pwmChannels() {
      static sak::Resource r("PWM channel", 8);
      return r;
    }

  Utilisation :

    SAK_REGISTER_DEVICE_USING(Servo, "servo", "i", 8, pwmChannels())

  Le Router vérifie qu'il reste de la place AVANT de construire le
  composant : quand c'est plein, /error est renvoyé et rien n'est créé.

  La fonction avec un static local garantit que la ressource existe
  quand les types s'enregistrent (avant setup()), quel que soit l'ordre
  des fichiers.
*/

#include <Arduino.h>

namespace sak {

  struct Resource {
    const char* name;
    uint8_t     capacity;
    uint8_t     used;

    Resource(const char* name, uint8_t capacity) : name(name), capacity(capacity), used(0) {}

    bool full() const { return used >= capacity; }
  };
}

#endif /* SAK_CORE_RESOURCE_H */
