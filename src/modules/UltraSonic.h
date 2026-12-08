#ifndef SAK_MODULE_ULTRASONIC_H
#define SAK_MODULE_ULTRASONIC_H

/*
  ULTRASONIC (capteur de distance HC-SR04, US-100 en mode impulsion…)
    -> /setup/dist [TRIG_PIN, ECHO_PIN]
    <- /dist/N/status N
    <- /dist/N CM                distance en cm (float), -1 si rien n'est détecté
                                 (pas d'écho, hors de portée, capteur débranché)
    -> /dist/N/delay  [ms]       défaut 100   (hérité de Sensor)
    -> /dist/N/active [0|1]      (hérité de Sensor)
    -> /dist/N/strob  [0|1]      (hérité de Sensor)

  Mesure sans blocage : update() envoie l'impulsion TRIG, puis une
  interruption sur ECHO note le début et la fin de l'écho. L'ancien code
  attendait l'écho avec pulseIn(), jusqu'à 1 s si le capteur était débranché.
  Une mesure au plus toutes les 60 ms (recommandation du capteur : en
  dessous, l'écho de la mesure précédente fausse la suivante).

  Le HC-SR04 est en 5 V : son ECHO renvoie 5 V. Mettre un pont diviseur
  (ex. 1 kΩ / 2 kΩ) sur ECHO, ou utiliser un module 3,3 V.
*/

#include "../core/Core.h"

class UltraSonic : public sak::Sensor<float> {
    static const uint32_t PING_INTERVAL_MS = 60;
    static const uint32_t ECHO_TIMEOUT_US = 30000;   // ~5 m aller-retour
    static constexpr float CM_PER_US = 0.0343f / 2;  // vitesse du son, aller-retour

    uint8_t  trig;
    uint8_t  echo;
    float    distance = -1;
    bool     waiting = false;     // impulsion envoyée, écho attendu
    uint32_t pingAt = 0;          // millis() de la dernière impulsion
    uint32_t pingAtUs = 0;

    // Écrits par l'interruption : volatile pour que update() voie leur valeur à jour.
    volatile uint32_t riseUs = 0;
    volatile uint32_t fallUs = 0;
    volatile bool     echoDone = false;

    static void IRAM_ATTR onEcho(void* arg) {
      UltraSonic* self = static_cast<UltraSonic*>(arg);
      if (digitalRead(self->echo)) self->riseUs = micros();
      else { self->fallUs = micros(); self->echoDone = true; }
    }

    void ping() {
      echoDone = false;
      riseUs = fallUs = 0;
      digitalWrite(trig, LOW);
      delayMicroseconds(2);
      digitalWrite(trig, HIGH);
      delayMicroseconds(10);       // 12 µs en tout : négligeable
      digitalWrite(trig, LOW);
      pingAt = millis();
      pingAtUs = micros();
      waiting = true;
    }

    // Fait avancer la mesure, sans jamais attendre.
    void measure() {
      if (waiting) {
        if (echoDone && riseUs) {
          distance = (fallUs - riseUs) * CM_PER_US;
          waiting = false;
        } else if (micros() - pingAtUs > ECHO_TIMEOUT_US) {
          distance = -1;           // pas d'écho : rien devant, ou capteur absent
          waiting = false;
        }
      }
      if (!waiting && millis() - pingAt >= PING_INTERVAL_MS) ping();
    }

  protected :
    float read() override { return distance; }

  public :
    explicit UltraSonic(const sak::Message& setup)
      : Sensor(100), trig(setup.getInt(0)), echo(setup.getInt(1)) {
      if (trig >= 34 && trig <= 39) { fail("pin " + String((int)trig) + " is input only, it can't be TRIG"); return; }
      if (trig == echo) { fail("TRIG and ECHO must be different pins"); return; }
      pinMode(trig, OUTPUT);
      digitalWrite(trig, LOW);
      pinMode(echo, INPUT);
      attachInterruptArg(echo, onEcho, this, CHANGE);
    }

    ~UltraSonic() {
      if (!failed()) detachInterrupt(echo);
    }

    void update() override {
      if (active) measure();
      Sensor::update();            // envoi OSC, limité par delay et sur changement
    }
};
SAK_REGISTER_DEVICE(UltraSonic, "dist", "ii", 8)

#endif
