#ifndef SAK_MODULE_HEARTBEAT_H
#define SAK_MODULE_HEARTBEAT_H

/*
  HEARTBEAT I2C (capteur de pouls MAX30102 / MAX30105)
    -> /setup/heartBeat
    <- /heartBeat/N/status N
    <- /heartBeat/N BPM         -1 : pas de doigt
                                 0 : doigt posé, moyenne en cours de calcul
                                45 à 180 : pouls moyen sur les 5 derniers battements
                                (remis à zéro quand on retire le doigt)
                                envoyé seulement quand la valeur change
    -> /heartBeat/N/delay  [ms]  défaut 100   (hérité de Sensor)
    -> /heartBeat/N/active [0|1] (hérité de Sensor)
    -> /heartBeat/N/strob  [0|1] (hérité de Sensor)

  Adresse fixe 0x57 : un seul capteur par bus.

  Tous les échantillons du capteur (~100 par seconde) sont analysés à chaque
  update(), sans attendre : la détection de battement en a besoin. Seul
  l'envoi OSC est limité par delay. Le bus reste à 100 kHz (l'ancien code
  le passait à 400 kHz, hors spécification pour le LCD).
*/

#include "I2CBus.h"
// MAX30105.h redéfinit I2C_BUFFER_LENGTH (32) par-dessus celui de Wire.h (128),
// sans vérifier s'il existe déjà : avertissement "redefined", et la valeur 32
// resterait pour tout ce que main.cpp inclut ensuite. On met de côté la valeur
// de Wire.h le temps de l'include, puis on la remet.
#pragma push_macro("I2C_BUFFER_LENGTH")
#undef I2C_BUFFER_LENGTH
#include <MAX30105.h>
#pragma pop_macro("I2C_BUFFER_LENGTH")
#include <heartRate.h>

class HeartBeat : public sak::Sensor<int32_t> {
    static const int32_t  MIN_BPM = 45;
    static const int32_t  MAX_BPM = 180;
    static const uint32_t FINGER_THRESHOLD = 50000;   // IR en dessous : pas de doigt

    i2cBus::Address address;
    MAX30105 sensor;
    sak::MovingAverage<int32_t, 5> beats;   // pouls moyen sur les 5 derniers battements
    uint32_t lastBeat = 0;
    uint32_t lastIR = 0;

    void restart() {
      beats.reset();
      lastBeat = 0;
      lastIR = 0;
      sensor.clearFIFO();
    }

    // Un échantillon infrarouge. Si c'est un battement, on garde le pouls
    // instantané s'il est plausible (un faux battement donne une valeur folle).
    void analyse(uint32_t ir) {
      lastIR = ir;
      if (ir < FINGER_THRESHOLD) {      // doigt retiré : la prochaine moyenne repart de zéro
        beats.reset();
        lastBeat = 0;
        return;
      }
      if (!checkForBeat(ir)) return;
      uint32_t now = millis();
      uint32_t interval = now - lastBeat;
      lastBeat = now;
      if (interval == 0) return;
      int32_t bpm = 60000 / interval;
      if (bpm >= MIN_BPM && bpm <= MAX_BPM) beats.add(bpm);
    }

  protected :
    int32_t read() override {
      if (lastIR < FINGER_THRESHOLD) return -1;     // pas de doigt
      if (!beats.full()) return 0;                  // moyenne pas encore fiable
      return beats.average();
    }

    void onActiveChanged(bool isActive) override {
      if (isActive) restart();
    }

  public :
    explicit HeartBeat(const sak::Message& setup) : Sensor(100) {
      String err = address.claim(MAX30105_ADDRESS);
      if (err.length()) { fail(err); return; }
      if (!sensor.begin(i2cBus::wire(), I2C_SPEED_STANDARD, MAX30105_ADDRESS)) {
        fail("device at 0x57 is not a MAX3010x");
        return;
      }
      sensor.setup();                   // réglages par défaut : 400 Hz, moyenne de 4
      sensor.setPulseAmplitudeRed(0);   // LED rouge éteinte : l'infrarouge suffit
    }

    void update() override {
      if (active) {
        sensor.check();                 // récupère les nouveaux échantillons, sans attendre
        while (sensor.available()) {
          analyse(sensor.getFIFOIR());
          sensor.nextSample();
        }
      }
      Sensor::update();                 // envoi OSC, limité par delay et sur changement
    }
};
SAK_REGISTER_DEVICE(HeartBeat, "heartBeat", "", 1)

#endif
