#ifndef SAK_MODULE_SOFT_SERIAL_PORTS_H
#define SAK_MODULE_SOFT_SERIAL_PORTS_H

/*
  Partagé par SerialLine.h et RFID.h : ports série logiciels (EspSoftwareSerial).

  Chaque port surveille sa broche RX par interruption, ce qui coûte du temps
  processeur à chaque octet reçu. Au plus 8 ports, tous types confondus.
*/

#include "../core/Core.h"
#include <SoftwareSerial.h>

namespace softSerial {

  inline sak::Resource& ports() {
    static sak::Resource r("software serial", 8);
    return r;
  }

  // Ouvre le port. Renvoie "" si tout va bien, sinon la raison (pour fail()).
  // tx = -1 : réception seulement.
  inline String open(SoftwareSerial& port, int8_t rx, int8_t tx, uint32_t baud) {
    port.begin(baud, SWSERIAL_8N1, rx, tx, false);
    if (!port) {
      String pins = "pin " + String((int)rx);
      if (tx >= 0) pins = "pins " + String((int)rx) + ", " + String((int)tx);
      return pins + " can't be used for serial";
    }
    return "";
  }
}

#endif
