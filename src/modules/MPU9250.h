#ifndef SAK_MODULE_MPU9250_H
#define SAK_MODULE_MPU9250_H

/*
  MPU9250 (centrale inertielle : accéléromètre + gyroscope + température)
  Fonctionne aussi avec MPU6050 / MPU6500.
    -> /setup/mpu9250 [ADDRESS]          défaut 0x68 (104) ; 0x69 (105) si la
                                         broche AD0 est à 3,3 V : 2 MPU possibles
    <- /mpu9250/N/status N
    <- /mpu9250/N/temperature T          °C
    <- /mpu9250/N/gyroscope X Y Z        °/s   (échelle ±1000 °/s)
    <- /mpu9250/N/accelerometer X Y Z    m/s²  (échelle ±2 g)
    -> /mpu9250/N/delay  [ms]            défaut 100   (hérité de Sensor)
    -> /mpu9250/N/active [0|1]           réinitialise le capteur quand on réactive
    -> /mpu9250/N/strob  [0|1]           (hérité de Sensor)

  Le magnétomètre n'est pas lu (il ne l'était pas non plus avant). Son
  initialisation, qui bloquait l'ESP 1 s et occupait l'adresse 0x0C,
  est retirée : on peut désormais brancher 2 MPU.
*/

#include "I2CBus.h"
#include "../devices/dependencies/I2C/I2C.h"

struct Motion {
  float temperature;
  float gx, gy, gz;
  float ax, ay, az;
  bool operator==(const Motion& o) const {
    return temperature == o.temperature && gx == o.gx && gy == o.gy && gz == o.gz
        && ax == o.ax && ay == o.ay && az == o.az;
  }
};

class Mpu9250 : public sak::Sensor<Motion> {
    i2cBus::Address address;
    Motion current = Motion();

    void init() {
      uint8_t a = address.get();
      I2CwriteByte(a, 0x6B, 0x01);   // PWR_MGMT_1 : réveil, horloge auto (nécessaire sur MPU6050)
      I2CwriteByte(a, 27, 0x10);     // GYRO_CONFIG  : ±1000 °/s
      I2CwriteByte(a, 28, 0x00);     // ACCEL_CONFIG : ±2 g
      I2CwriteByte(a, 56, 0x01);     // INT_ENABLE   : signale chaque nouvelle mesure
    }

    bool ready() {
      uint8_t status = 0;
      I2Cread(address.get(), 58, 1, &status);   // INT_STATUS
      return status & 0x01;
    }

  protected :
    Motion read() override {
      if (!ready()) return current;           // pas de nouvelle mesure : on garde la précédente
      uint8_t b[14];
      I2Cread(address.get(), 59, 14, b);      // accéléro (6), température (2), gyro (6)
      const float G = 9.80665f;
      current.ax = (int16_t)(b[0] << 8 | b[1]) * G / 16384;
      current.ay = (int16_t)(b[2] << 8 | b[3]) * G / 16384;
      current.az = (int16_t)(b[4] << 8 | b[5]) * G / 16384;
      current.temperature = ((int16_t)(b[6] << 8 | b[7]) - 21) / 333.87f + 21;
      current.gx = (int16_t)(b[8] << 8 | b[9]) / 32.8f;
      current.gy = (int16_t)(b[10] << 8 | b[11]) / 32.8f;
      current.gz = (int16_t)(b[12] << 8 | b[13]) / 32.8f;
      return current;
    }

    void publish(const Motion& m) override {
      send(sak::Message(path() + "/temperature").addFloat(m.temperature));
      send(sak::Message(path() + "/gyroscope").addFloat(m.gx).addFloat(m.gy).addFloat(m.gz));
      send(sak::Message(path() + "/accelerometer").addFloat(m.ax).addFloat(m.ay).addFloat(m.az));
    }

    void onActiveChanged(bool isActive) override {
      if (isActive) init();
    }

  public :
    explicit Mpu9250(const sak::Message& setup) : Sensor(100) {
      String err = address.claim(setup.size() > 0 ? setup.getInt(0) : 0x68);
      if (err.length()) { fail(err); return; }
      init();
    }
};
SAK_REGISTER_DEVICE(Mpu9250, "mpu9250", "[i]", 2)

#endif
