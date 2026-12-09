#ifndef SAK_MODULE_DIGITAL_INPUT_H
#define SAK_MODULE_DIGITAL_INPUT_H

/*
  INPUT / INPUT_PULLUP (bouton, interrupteur)
    -> /setup/input [PIN]            |  -> /setup/input_pullup [PIN]
    <- /input/N/status N             |  <- /input_pullup/N/status N
    <- /input/N VALUE (0|1)          |  <- /input_pullup/N VALUE (0|1, 1 = appuyé)
    -> /input/N/delay  [ms]   défaut 100
    -> /input/N/active [0|1]
    -> /input/N/strob  [0|1]  0 : envoi sur changement, 1 : envoi continu
*/

#include "../core/Core.h"

class DigitalInput : public sak::Sensor<bool> {
    uint8_t pin;
    uint8_t mode;
  public :
    DigitalInput(uint8_t pin, uint8_t mode)
      : Sensor(100), pin(pin), mode(mode) {
      pinMode(pin, mode);
    }
    bool read() override {
      bool level = digitalRead(pin);
      return mode == INPUT_PULLUP ? !level : level;
    }
};

class Input : public DigitalInput {
  public :
    explicit Input(const sak::Message& setup) : DigitalInput(setup.getInt(0), INPUT) {}
};
SAK_REGISTER_DEVICE(Input, "input", "i", 17)

class InputPullup : public DigitalInput {
  public :
    explicit InputPullup(const sak::Message& setup) : DigitalInput(setup.getInt(0), INPUT_PULLUP) {}
};
SAK_REGISTER_DEVICE(InputPullup, "input_pullup", "i", 17)

#endif
