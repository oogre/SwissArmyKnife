#ifndef SAK_CORE_SENSOR_H
#define SAK_CORE_SENSOR_H

/*
  Sensor<T> : tout ce qui se lit périodiquement et envoie sa valeur.

  Le composant n'implémente que read(). Sensor s'occupe de :
    - la cadence de lecture       (param "delay", en ms)
    - l'activation                (param "active", 0/1)
    - l'envoi continu ou sur changement (param "strob", 0/1)
    - l'envoi de /<type>/<n> VALUE   (T : bool, uint16_t, int32_t, float ou String)

  Pour une valeur composée (ex. température + humidité), surcharger publish().
*/

#include "Device.h"

namespace sak {

  inline void appendValue(Message& m, bool v)     { m.addInt(v ? 1 : 0); }
  inline void appendValue(Message& m, uint16_t v) { m.addInt(v); }
  inline void appendValue(Message& m, int32_t v)  { m.addInt(v); }
  inline void appendValue(Message& m, float v)    { m.addFloat(v); }
  inline void appendValue(Message& m, const String& v) { m.addString(v); }
  // Type composé (struct) : le composant doit surcharger publish() pour
  // choisir ce qu'il envoie (voir MPU9250.h). Ce repli n'est là que pour
  // que la version par défaut de publish() compile.
  template <class U>
  inline void appendValue(Message& m, const U&) { m.addString("override publish()"); }
  
  template <class T>
  class Sensor : public Device {
    protected :
      uint32_t readDelay;
      bool     active = true;
      bool     strob = false;

      virtual T read() = 0;

      // Appelé quand /<type>/<n>/active change. Par exemple pour réinitialiser
      // un capteur I2C qui a pu être débranché pendant qu'il était inactif.
      virtual void onActiveChanged(bool isActive) {}

      virtual void publish(const T& value) {
        Message m(path());
        appendValue(m, value);
        send(m);
      }

    public :
      explicit Sensor(uint32_t defaultDelay = 0) : readDelay(defaultDelay) {
        addParam("delay",  readDelay);
        addParam("active",
                 [this]() { return (int32_t)(active ? 1 : 0); },
                 [this](int32_t v) {
                   bool next = v == 1;
                   if (next == active) return;
                   active = next;
                   onActiveChanged(active);
                 });
        addParam("strob",  strob);
      }

      void update() override {
        if (!active) return;
        uint32_t now = millis();
        if (hasLast && now - lastReadAt < readDelay) return;
        T value = read();
        if (strob || !hasLast || !(value == last)) publish(value);
        last = value;
        hasLast = true;
        lastReadAt = now;
      }

    private :
      T        last = T();
      bool     hasLast = false;
      uint32_t lastReadAt = 0;
  };
}

#endif /* SAK_CORE_SENSOR_H */
