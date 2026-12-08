#ifndef SAK_MODULE_ACCELEROMETER_H
#define SAK_MODULE_ACCELEROMETER_H

/*
  ACCELEROMETER I2C (MMA7660, ex. module Grove 3-Axis Digital Accelerometer ±1.5g)
    -> /setup/accel
    <- /accel/N/status N
    <- /accel/N X Y Z              en g, à chaque changement
    -> /accel/N/delay  [ms]        défaut 33   (hérité de Sensor)
    -> /accel/N/active [0|1]       réinitialise le capteur quand on réactive
    -> /accel/N/strob  [0|1]       (hérité de Sensor)

  Adresse fixe 0x4C : un seul MMA7660 par bus.
*/

#include "I2CBus.h"
#include "../devices/dependencies/MMA7660/MMA7660.h"

struct Acceleration {
  float x, y, z;
  bool operator==(const Acceleration& o) const { return x == o.x && y == o.y && z == o.z; }
};

class Accelerometer : public sak::Sensor<Acceleration> {
    static const uint8_t ADDRESS = 0x4C;
    i2cBus::Address address;
    MMA7660 chip;

  protected :
    Acceleration read() override {
      Acceleration a = Acceleration();
      chip.getAcceleration(&a.x, &a.y, &a.z);
      return a;
    }

    void publish(const Acceleration& a) override {
      send(sak::Message(path()).addFloat(a.x).addFloat(a.y).addFloat(a.z));
    }

    void onActiveChanged(bool isActive) override {
      if (isActive) chip.init();
    }

  public :
    explicit Accelerometer(const sak::Message& setup) : Sensor(33) {
      String err = address.claim(ADDRESS);
      if (err.length()) { fail(err); return; }
      chip.init();
    }
};
SAK_REGISTER_DEVICE(Accelerometer, "accel", "", 1)

#endif
