#ifndef SAK_MODULE_STRIP_H
#define SAK_MODULE_STRIP_H

/*
  STRIP (ruban de LED adressables WS2812B / NeoPixel, ordre GRB, 800 kHz)
    -> /setup/strip [PIN, COUNT]           COUNT : 1 à 1024 LED
    <- /strip/N/status N
    -> /strip/N/run [LED, R, G, B]         une LED (0 à 255 par couleur)
    -> /strip/N/run [LED, R, G, B, LUM]    idem, LUM (0-255) ne concerne que cette LED
    <- /strip/N/run/status 1
    -> /strip/N/fill [R, G, B [, LUM]]     toutes les LED
    -> /strip/N/clear                      tout éteindre
    -> /strip/N/pixels [BLOB]              tout le ruban d'un coup : 3 octets (R, G, B)
                                           par LED, à partir de la LED 0
    <- /strip/N/pixels/status COUNT        nombre de LED reçues
    -> /strip/N/brightness [0-255]         luminosité globale, défaut 255, sauvegardée par /burn

  Le ruban n'est rafraîchi qu'une fois par tour de loop(), quel que soit le
  nombre de messages reçus. L'ancien code le rafraîchissait à chaque /run.
  Pour une animation, /pixels envoie tout le ruban en un seul message.

  Alimentation : une LED blanche à fond consomme ~60 mA. Au-delà de
  quelques LED, alimenter le ruban à part, et relier les masses.
*/

#include "../core/Core.h"
#include <Adafruit_NeoPixel.h>
#include <vector>

class Strip : public sak::Device {
    static const uint16_t MAX_PIXELS = 1024;

    static uint16_t countOf(const sak::Message& setup) {
      int32_t n = setup.getInt(1);
      return n < 1 || n > MAX_PIXELS ? 0 : n;
    }
    static uint8_t clamp8(int32_t v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }

    // Couleur d'un message (R, G, B à partir de first, puis LUM optionnelle).
    static uint32_t colorOf(const sak::Message& m, size_t first) {
      uint16_t lum = m.size() > first + 3 ? clamp8(m.getInt(first + 3)) : 255;
      return Adafruit_NeoPixel::Color(clamp8(m.getInt(first))     * lum / 255,
                                      clamp8(m.getInt(first + 1)) * lum / 255,
                                      clamp8(m.getInt(first + 2)) * lum / 255);
    }

    Adafruit_NeoPixel     leds;     // membre direct : son constructeur ne touche pas à la broche
    std::vector<uint32_t> colors;   // couleurs demandées, avant la luminosité globale
    int32_t               brightness = 255;
    bool                  dirty = false;

  public :
    explicit Strip(const sak::Message& setup)
      : leds(countOf(setup), setup.getInt(0), NEO_GRB + NEO_KHZ800) {
      int32_t pin = setup.getInt(0);
      if (pin < 0 || pin >= 34) { fail("pin " + String((int)pin) + " can't be an output"); return; }
      if (countOf(setup) == 0) { fail("COUNT must be between 1 and " + String((int)MAX_PIXELS)); return; }
      if (leds.numPixels() == 0) { fail("not enough memory for " + String((int)countOf(setup)) + " LEDs"); return; }
      colors.assign(countOf(setup), 0);
      leds.begin();
      dirty = true;                 // éteint tout au premier update()

      addParam("brightness",
               [this]() { return brightness; },
               [this](int32_t v) { brightness = clamp8(v); dirty = true; });

      addCommand("run", "iiii[i]", [this](const sak::Message& m) {
        int32_t led = m.getInt(0);
        if (led < 0 || led >= (int32_t)colors.size()) {
          error("LED " + String((int)led) + " out of range (0 to " + String((int)colors.size() - 1) + ")");
          return;
        }
        colors[led] = colorOf(m, 1);
        dirty = true;
        reply("run", 1);
      });
      addCommand("fill", "iii[i]", [this](const sak::Message& m) {
        uint32_t c = colorOf(m, 0);
        for (size_t i = 0; i < colors.size(); i++) colors[i] = c;
        dirty = true;
        reply("fill", 1);
      });
      addCommand("clear", "", [this](const sak::Message&) {
        for (size_t i = 0; i < colors.size(); i++) colors[i] = 0;
        dirty = true;
        reply("clear", 1);
      });
      addCommand("pixels", "b", [this](const sak::Message& m) {
        const std::vector<uint8_t>& rgb = m.getBlob(0);
        size_t n = rgb.size() / 3 < colors.size() ? rgb.size() / 3 : colors.size();
        for (size_t i = 0; i < n; i++) colors[i] = Adafruit_NeoPixel::Color(rgb[3 * i], rgb[3 * i + 1], rgb[3 * i + 2]);
        dirty = true;
        reply("pixels", (int32_t)n);
      });
    }

    void update() override {
      if (!dirty) return;
      dirty = false;
      // La luminosité est réappliquée à partir des couleurs d'origine à chaque
      // rafraîchissement : pas de perte de précision quand on la change.
      leds.setBrightness(brightness);
      for (size_t i = 0; i < colors.size(); i++) leds.setPixelColor(i, colors[i]);
      leds.show();
    }
};
SAK_REGISTER_DEVICE(Strip, "strip", "ii", 16)

#endif
