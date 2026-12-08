#ifndef SAK_MODULE_POLYBUTTON_H
#define SAK_MODULE_POLYBUTTON_H

/*
  POLYBUTTON (plusieurs contacts lus comme une seule valeur)
    -> /setup/polyButton
    <- /polyButton/N/status N
    -> /polyButton/N/add [PIN]         ajoute une broche (max 16), sauvegardé par /burn
    <- /polyButton/N/add/status PIN
    <- /polyButton/N VALUE             String de 0 et 1, une lettre par broche,
                                       dans l'ordre des /add. 0 = connecté, 1 = non connecté
    -> /polyButton/N/delay  [ms]       défaut 100   (hérité de Sensor)
    -> /polyButton/N/active [0|1]                   (hérité de Sensor)
    -> /polyButton/N/strob  [0|1]      0 : envoi sur changement, 1 : envoi continu
*/

#include "../core/Core.h"

class PolyButton : public sak::Sensor<String> {
    static const uint8_t MAX_PIN = 16;
    uint8_t pins[MAX_PIN];
    uint8_t pinCursor = 0;

    void makeItGround(uint8_t pin) {
      pinMode(pin, OUTPUT);
      digitalWrite(pin, LOW);
    }

    // Toutes les broches à la masse, sauf celle qu'on lit (en pull-up).
    uint8_t readPin(uint8_t pin) {
      for (uint8_t i = 0; i < pinCursor; i++) {
        makeItGround(pins[i]);
      }
      pinMode(pin, INPUT_PULLUP);
      return digitalRead(pin);
    }

  public :
    explicit PolyButton(const sak::Message& setup)
      : Sensor(100) {
      for (uint8_t i = 0; i < MAX_PIN; i++) {
        pins[i] = 0;
      }
      // persist = true : /burn mémorise chaque /add réussi et le rejoue au démarrage.
      addCommand("add", "i", [this](const sak::Message& m) {
        if (pinCursor == MAX_PIN) {
          error("too many pins (max " + String((int)MAX_PIN) + ")");
          return;
        }
        uint8_t pin = m.getInt(0);
        pins[pinCursor++] = pin;
        reply("add", pin);
      }, true);
    }

    String read() override {
      String result = "";
      for (uint8_t i = 0; i < pinCursor; i++) {
        result += String(readPin(pins[i]));
      }
      return result;
    }
};
SAK_REGISTER_DEVICE(PolyButton, "polyButton", "", 2)

#endif
