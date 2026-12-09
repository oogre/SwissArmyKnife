#ifndef SAK_CORE_REGISTRY_H
#define SAK_CORE_REGISTRY_H

/*
  Registre des types de composants.

  Chaque fichier de composant se termine par :

    SAK_REGISTER_DEVICE(Potentiometer, "potentiometer", "i", 4)
                        classe          nom OSC          args  max

  ce qui rend /setup/potentiometer disponible, sans toucher à main.cpp.

  Si le composant consomme une ressource partagée avec d'autres types
  (voir Resource.h) :

    SAK_REGISTER_DEVICE_USING(Servo, "servo", "i", 8, pwmChannels())

  Le registre est une liste chaînée construite pendant l'initialisation
  statique (avant setup()). Tout est dans des headers : ça fonctionne avec
  PlatformIO comme avec un dossier de sketch Arduino IDE.
*/

#include "Device.h"
#include "Resource.h"

namespace sak {

  struct DeviceType {
    typedef Device* (*Factory)(const Message& setup);

    const char* name;
    const char* signature;
    uint8_t     max;
    Factory     create;
    Resource*   resource;   // nullptr si le type ne partage aucune ressource
    uint8_t     count;
    DeviceType* next;

    DeviceType(const char* name, const char* signature, uint8_t max, Factory create, Resource* resource = nullptr)
      : name(name), signature(signature), max(max), create(create), resource(resource), count(0), next(head()) {
      head() = this;
    }

    static DeviceType*& head() {
      static DeviceType* first = nullptr;
      return first;
    }

    static DeviceType* find(const String& name) {
      for (DeviceType* t = head(); t; t = t->next) {
        if (name == t->name) return t;
      }
      return nullptr;
    }
  };

  template <class T>
  Device* makeDevice(const Message& setup) { return new T(setup); }
}

#define SAK_REGISTER_DEVICE(CLASS, NAME, SIGNATURE, MAX) \
  static ::sak::DeviceType sak_device_type_##CLASS(NAME, SIGNATURE, MAX, &::sak::makeDevice<CLASS>);

#define SAK_REGISTER_DEVICE_USING(CLASS, NAME, SIGNATURE, MAX, RESOURCE) \
  static ::sak::DeviceType sak_device_type_##CLASS(NAME, SIGNATURE, MAX, &::sak::makeDevice<CLASS>, &(RESOURCE));

#endif /* SAK_CORE_REGISTRY_H */
