#ifndef SAK_MODULE_SERIAL_LINE_H
#define SAK_MODULE_SERIAL_LINE_H

/*
  SERIAL (port série logiciel générique : GPS, lecteur de codes-barres,
  autre carte… tout ce qui envoie du texte ligne par ligne)
    -> /setup/serial [RX [BAUD [TX]]]    BAUD défaut 9600 ; sans TX : réception seulement
    <- /serial/N/status N
    <- /serial/N LINE                    chaque ligne reçue (fin : \n, le \r est ignoré)
                                         une ligne trop longue (> 128) est envoyée par morceaux
    -> /serial/N/print [TEXT]            envoie TEXT tel quel (TX nécessaire)
    -> /serial/N/println [TEXT]          envoie TEXT suivi de \r\n (TX nécessaire)
    -> /serial/N/active [0|1]

  Partage les 8 ports série logiciels avec RFID (voir SoftSerialPorts.h).
*/

#include "SoftSerialPorts.h"

class SerialLine : public sak::Device {
    static const size_t MAX_LINE = 128;

    SoftwareSerial port;
    String line;
    bool   active = true;

    void flush() {
      send(sak::Message(path()).addString(line));
      line = "";
    }

  public :
    explicit SerialLine(const sak::Message& setup) {
      int8_t   rx   = setup.getInt(0);
      uint32_t baud = setup.size() > 1 ? setup.getInt(1) : 9600;
      int8_t   tx   = setup.size() > 2 ? setup.getInt(2) : -1;
      String err = softSerial::open(port, rx, tx, baud);
      if (err.length()) { fail(err); return; }

      addParam("active", active);
      // Envoi : capture de tx par valeur, il ne sert qu'ici.
      addCommand("print", "s", [this, tx](const sak::Message& m) {
        if (tx < 0) { error("no TX pin : /setup/serial RX BAUD TX"); return; }
        port.print(m.getString(0));
        reply("print", 1);
      });
      addCommand("println", "s", [this, tx](const sak::Message& m) {
        if (tx < 0) { error("no TX pin : /setup/serial RX BAUD TX"); return; }
        port.print(m.getString(0));
        port.print("\r\n");
        reply("println", 1);
      });
    }

    void update() override {
      while (port.available() > 0) {
        char c = (char)port.read();
        if (!active || c == '\r') continue;
        if (c == '\n') { flush(); continue; }
        line += c;
        if (line.length() >= MAX_LINE) flush();
      }
    }
};
SAK_REGISTER_DEVICE_USING(SerialLine, "serial", "i[i][i]", 8, softSerial::ports())

#endif
