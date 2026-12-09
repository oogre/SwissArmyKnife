#ifndef SAK_MODULE_POTENTIOMETER_H
#define SAK_MODULE_POTENTIOMETER_H

/*
  POTENTIOMETER (entrée analogique)
    -> /setup/potentiometer [PIN]        broches ADC1 : 32, 33, 34, 35, 36, 39
    <- /potentiometer/N/status N
    <- /potentiometer/N VALUE            0..4095, à chaque changement
    -> /potentiometer/N/delay  [ms]      (hérité de Sensor)
    -> /potentiometer/N/active [0|1]     (hérité de Sensor)
    -> /potentiometer/N/strob  [0|1]     (hérité de Sensor)
*/

#include "../core/Core.h"

class Potentiometer : public sak::Sensor<uint16_t> {
    uint8_t pin;
  public :
    explicit Potentiometer(const sak::Message& setup)
      : Sensor(0), pin(setup.getInt(0)) {}

    uint16_t read() override { return analogRead(pin); }
};
SAK_REGISTER_DEVICE(Potentiometer, "potentiometer", "i", 4)

#endif
