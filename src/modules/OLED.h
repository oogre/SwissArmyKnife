#ifndef SAK_MODULE_OLED_H
#define SAK_MODULE_OLED_H

/*
  OLED I2C (SSD1306, 128 x 64 pixels, monochrome)
    -> /setup/display [ADDRESS]    défaut 0x3C (60), l'autre adresse possible est 0x3D
    <- /display/N/status N
    -> /display/N/run [PIXELS]     blob de 1024 octets : 1 bit par pixel, ligne par
                                   ligne, de gauche à droite (format drawBitmap)
    <- /display/N/run/status LENGTH   nombre d'octets reçus

  L'écran n'est redessiné que quand une nouvelle image arrive : un envoi
  complet occupe le bus I2C ~25 ms (à 400 kHz), pendant lesquels rien
  d'autre ne tourne. L'ancien code redessinait à chaque tour de loop().
*/

#define SSD1306_NO_SPLASH
#include "I2CBus.h"
#include <Adafruit_SSD1306.h>
#include <string.h>

class OledDisplay : public sak::Device {
    static const uint8_t WIDTH = 128;
    static const uint8_t HEIGHT = 64;

    i2cBus::Address address;
    Adafruit_SSD1306 screen;
    std::vector<uint8_t> frame;
    bool dirty = false;

  public :
    explicit OledDisplay(const sak::Message& setup)
      : screen(WIDTH, HEIGHT, &Wire) {
      uint8_t addr = setup.size() > 0 ? setup.getInt(0) : 0x3C;
      String err = address.claim(addr);
      if (err.length()) { fail(err); return; }
      if (!screen.begin(SSD1306_SWITCHCAPVCC, addr)) {
        fail("not enough memory for the screen buffer");
        return;
      }
      frame.assign(WIDTH * HEIGHT / 8, 0);
      screen.clearDisplay();
      screen.display();

      addCommand("run", "b", [this](const sak::Message& m) {
        const std::vector<uint8_t>& pixels = m.getBlob(0);
        size_t n = pixels.size() < frame.size() ? pixels.size() : frame.size();
        if (n) memcpy(frame.data(), pixels.data(), n);
        dirty = true;
        reply("run", (int32_t)pixels.size());
      });
    }

    void update() override {
      if (!dirty) return;
      dirty = false;
      screen.clearDisplay();
      screen.drawBitmap(0, 0, frame.data(), WIDTH, HEIGHT, SSD1306_WHITE);
      screen.display();
    }
};
SAK_REGISTER_DEVICE(OledDisplay, "display", "[i]", 2)

#endif
