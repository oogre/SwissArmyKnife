#ifndef SAK_MODULE_I2C_BUS_H
#define SAK_MODULE_I2C_BUS_H

/*
  Partagé par tous les composants I2C (LCD, OLED, MPU9250, accéléromètre…).

  Un seul bus (Wire), sur GPIO 21 (SDA) et 22 (SCL) pour un ESP32 classique.
  Chaque composant réserve son adresse avec un i2cBus::Address :

    i2cBus::Address address;                 // membre du composant
    ...
    String err = address.claim(0x27);        // dans le constructeur
    if (err.length()) { fail(err); return; }

  claim() vérifie, AVANT de créer le composant :
    - que l'adresse est valide (0x08 à 0x77) ;
    - qu'aucun autre composant ne l'utilise déjà ;
    - qu'un module répond bien à cette adresse (câblage, alimentation).
  L'adresse est libérée automatiquement si le composant est détruit
  (c'est le cas quand fail() est appelé après claim()).

  ⚠ Électrique : beaucoup de modules LCD I2C sont alimentés en 5 V et tirent
  SDA/SCL vers 5 V. L'ESP32 et la plupart des capteurs sont en 3,3 V.
  Retirer les pull-ups du module 5 V ou utiliser un convertisseur de niveau.
*/

#include "../core/Core.h"
#include <Wire.h>
#include <vector>

namespace i2cBus {

  // Délai max d'une transaction I2C. Un module absent répond tout de suite
  // (NACK) ; le délai ne joue que si le bus est bloqué (pull-ups absents,
  // court-circuit…). 50 ms par défaut : on réduit pour que l'ESP rame moins.
  // Doit rester > ~12 ms : temps d'envoi d'un bloc de 128 octets à 100 kHz.
  static const uint16_t TIMEOUT_MS = 20;

  // Démarre le bus une seule fois, au premier composant I2C.
  inline TwoWire& wire() {
    static bool started = false;
    if (!started) {
      Wire.begin();
      Wire.setTimeOut(TIMEOUT_MS);
      started = true;
    }
    return Wire;
  }

  inline std::vector<uint8_t>& claimed() {
    static std::vector<uint8_t> addresses;
    return addresses;
  }

  inline bool isClaimed(uint8_t address) {
    for (size_t n = 0; n < claimed().size(); n++) {
      if (claimed()[n] == address) return true;
    }
    return false;
  }

  // Un module répond-il (ACK) à cette adresse ?
  inline bool present(uint8_t address) {
    wire().beginTransmission(address);
    return wire().endTransmission() == 0;
  }

  // 0x27 -> "0x27"
  inline String hex(uint8_t address) {
    const char* digits = "0123456789ABCDEF";
    return String("0x") + String(digits[address >> 4]) + String(digits[address & 0x0F]);
  }

  class Address {
      uint8_t value = 0;
      bool    held = false;
      Address(const Address&);              // non copiable : une seule
      Address& operator=(const Address&);   // réservation par composant
    public :
      Address() {}

      // Renvoie "" si l'adresse est réservée, sinon la raison de l'échec.
      String claim(uint8_t address) {
        if (address < 0x08 || address > 0x77) return "invalid I2C address " + hex(address) + " (0x08 to 0x77)";
        if (isClaimed(address)) return "I2C address " + hex(address) + " already used";
        if (!present(address)) return "no I2C device at " + hex(address) + " (check wiring : SDA 21, SCL 22)";
        claimed().push_back(address);
        value = address;
        held = true;
        return "";
      }

      uint8_t get() const { return value; }

      ~Address() {
        if (!held) return;
        std::vector<uint8_t>& all = claimed();
        for (size_t n = 0; n < all.size(); n++) {
          if (all[n] == value) { all.erase(all.begin() + n); break; }
        }
      }
  };
}

#endif
