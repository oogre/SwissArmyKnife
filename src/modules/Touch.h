#ifndef SAK_MODULE_TOUCH_H
#define SAK_MODULE_TOUCH_H

/*
  TOUCH (entrée capteur capacitif)
    -> /setup/touch [PIN]        broches 4, 12, 13, 14, 15, 27, 32, 33
    <- /touch/N/status N
    <- /touch/N VALUE            0... (plus petit quand on touche), à chaque changement
    -> /touch/N/delay  [ms]      défaut 100   (hérité de Sensor)
    -> /touch/N/active [0|1]     (hérité de Sensor)
    -> /touch/N/strob  [0|1]     (hérité de Sensor)
*/

#include "../core/Core.h"

class Touch : public sak::Sensor<uint16_t> {
    uint8_t pin;
  public :
    // Délai de 100 ms par défaut : la valeur d'un capteur capacitif varie
    // sans arrêt de quelques unités. À 0 ms, on enverrait un message à
    // chaque tour de loop() et on saturerait le WiFi.
    explicit Touch(const sak::Message& setup)
      : Sensor(100), pin(setup.getInt(0)) {}

    uint16_t read() override { return touchRead(pin); }
};
SAK_REGISTER_DEVICE(Touch, "touch", "i", 8)

#endif
