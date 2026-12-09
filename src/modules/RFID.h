#ifndef SAK_MODULE_RFID_H
#define SAK_MODULE_RFID_H

/*
  RFID (lecteur 125 kHz série : RDM6300, ID-12LA, ID-20LA…)
    -> /setup/rfid [RX]
    <- /rfid/N/status N
    <- /rfid/N TAG               10 caractères, quand un tag arrive
    <- /rfid/N ""                quand le tag est retiré
    -> /rfid/N/timeout [ms]      délai sans lecture avant de considérer le tag
                                 retiré, défaut 500, sauvegardé par /burn
    -> /rfid/N/active [0|1]

  Trames acceptées : STX (0x02) ou fin de ligne, 10 caractères de données,
  2 caractères de checksum (vérifiés s'ils sont présents), puis CR, LF ou
  ETX (0x03). Une trame incomplète ou fausse est ignorée.

  Lecture non bloquante : les octets reçus sont traités à chaque update(),
  sans jamais attendre la suite d'une trame.

  Partage les 8 ports série logiciels avec serial (voir SoftSerialPorts.h).
*/

#include "SoftSerialPorts.h"

class RFID : public sak::Device {
    static const uint8_t DATA = 10;     // caractères du tag
    static const uint8_t SUM = 2;       // caractères du checksum
    static const char STX = 0x02, ETX = 0x03;

    SoftwareSerial port;
    String   frame;                     // caractères de la trame en cours
    String   tag;                       // tag présent, "" sinon
    uint32_t lastSeenAt = 0;
    uint32_t timeout = 500;
    bool     active = true;

    static int hexValue(char c) {
      if (c >= '0' && c <= '9') return c - '0';
      if (c >= 'A' && c <= 'F') return c - 'A' + 10;
      if (c >= 'a' && c <= 'f') return c - 'a' + 10;
      return -1;
    }

    static int hexByte(const String& s, uint8_t at) {
      int hi = hexValue(s.charAt(at)), lo = hexValue(s.charAt(at + 1));
      return hi < 0 || lo < 0 ? -1 : hi * 16 + lo;
    }

    // Le checksum est le XOR des 5 octets de données.
    static bool checksumOk(const String& f) {
      int sum = 0;
      for (uint8_t i = 0; i < DATA; i += 2) {
        int b = hexByte(f, i);
        if (b < 0) return false;
        sum ^= b;
      }
      return sum == hexByte(f, DATA);
    }

    // Fin de trame : renvoie le tag s'il est valide, "" sinon.
    String endFrame() {
      String f = frame;
      frame = "";
      if (f.length() == DATA + SUM && checksumOk(f)) return f.substring(0, DATA);
      if (f.length() == DATA) return f;                // lecteur sans checksum
      return "";
    }

    void see(const String& newTag) {
      lastSeenAt = millis();
      if (newTag == tag) return;
      if (tag.length()) send(sak::Message(path()).addString(""));   // l'ancien tag part
      tag = newTag;
      send(sak::Message(path()).addString(tag));
    }

  public :
    explicit RFID(const sak::Message& setup) {
      String err = softSerial::open(port, setup.getInt(0), -1, 9600);
      if (err.length()) { fail(err); return; }
      addParam("timeout", timeout);
      addParam("active", active);
    }

    void update() override {
      while (port.available() > 0) {
        char c = (char)port.read();
        if (!active) continue;
        if (c == STX) { frame = ""; continue; }                     // début de trame
        if (c == ETX || c == '\r' || c == '\n') {                   // fin de trame
          String t = endFrame();
          if (t.length()) see(t);
          continue;
        }
        if (frame.length() < DATA + SUM) frame += c;
        else frame = "";                                            // trop long : trame fausse
      }
      if (tag.length() && millis() - lastSeenAt > timeout) {        // plus lu depuis timeout ms
        tag = "";
        send(sak::Message(path()).addString(""));
      }
    }
};
SAK_REGISTER_DEVICE_USING(RFID, "rfid", "i", 8, softSerial::ports())

#endif
