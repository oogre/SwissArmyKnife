#ifndef SAK_MODULE_TEMP_HUMIDITY_H
#define SAK_MODULE_TEMP_HUMIDITY_H

/*
  TEMPERATURE / HUMIDITY (DHT11, DHT12, DHT21/AM2301, DHT22)
    -> /setup/tempHumidity [PIN [TYPE]]   TYPE : 11 (défaut), 12, 21 ou 22
    <- /tempHumidity/N/status N
    <- /tempHumidity/N TEMP HUM           °C et % (floats), quand une valeur change
    -> /tempHumidity/N/delay  [ms]        défaut 2000 (hérité de Sensor)
    -> /tempHumidity/N/active [0|1]       réinitialise le capteur quand on réactive
    -> /tempHumidity/N/strob  [0|1]       (hérité de Sensor)

  Si le capteur ne répond pas (débranché, mauvais TYPE) : un seul
  /error "/tempHumidity/N : no answer…", puis plus rien jusqu'à ce
  qu'il réponde à nouveau. L'ancien code envoyait "nan nan".

  Le capteur ne fournit pas plus d'une mesure toutes les 2 s (DHT11 : 1 s,
  DHT22 : 2 s) ; la bibliothèque renvoie la dernière valeur entre-temps.
  Une lecture bloque l'ESP quelques ms (~25 ms pour un DHT11, dont 20 ms
  de signal de départ imposés par le capteur).
*/

#include "../core/Core.h"
#include <DHT.h>
#include <math.h>

struct Climate {
  float temperature;
  float humidity;
  bool operator==(const Climate& o) const { return temperature == o.temperature && humidity == o.humidity; }
};

class TempHumidity : public sak::Sensor<Climate> {
    static uint8_t typeOf(const sak::Message& setup) {
      return setup.size() > 1 ? setup.getInt(1) : DHT11;
    }

    DHT     dht;                  // membre direct : son constructeur ne touche pas à la broche
    Climate current = Climate();
    bool    hasValue = false;     // au moins une mesure valide
    bool    answering = true;     // le capteur répondait à la dernière lecture

  protected :
    Climate read() override {
      float t = dht.readTemperature();
      float h = dht.readHumidity();
      bool ok = !isnan(t) && !isnan(h);
      if (ok != answering) {
        answering = ok;
        if (!ok) error("no answer from the sensor (check wiring and TYPE)");
      }
      if (ok) { current.temperature = t; current.humidity = h; hasValue = true; }
      return current;
    }

    void publish(const Climate& c) override {
      if (!hasValue) return;      // rien de valide à envoyer pour l'instant
      send(sak::Message(path()).addFloat(c.temperature).addFloat(c.humidity));
    }

    void onActiveChanged(bool isActive) override {
      if (isActive) dht.begin();
    }

  public :
    explicit TempHumidity(const sak::Message& setup)
      : Sensor(2000), dht(setup.getInt(0), typeOf(setup)) {
      uint8_t type = typeOf(setup);
      if (type != DHT11 && type != DHT12 && type != DHT21 && type != DHT22) {
        fail("unknown TYPE " + String((int)type) + " (11, 12, 21 or 22)");
        return;
      }
      dht.begin();
    }
};
SAK_REGISTER_DEVICE(TempHumidity, "tempHumidity", "i[i]", 4)

#endif
