#ifndef SAK_MODULE_LCD_H
#define SAK_MODULE_LCD_H

/*
  LCD I2C (écran texte HD44780 + adaptateur PCF8574)
    -> /setup/LCD [ADDRESS [COLUMNS [ROWS]]]   défaut 0x27 (39), 16, 2
                                               autres adresses : 0x3F, 0x20…
    <- /LCD/N/status N
    Chaque commande répond /LCD/N/<commande>/status 1 si l'écran répond, 0 sinon.
    -> /LCD/N/clear                efface tout
    -> /LCD/N/clear [ROW]          efface une ligne
    -> /LCD/N/home                 curseur en haut à gauche
    -> /LCD/N/setCursor [COL, ROW]  hors de l'écran : /error
    -> /LCD/N/print [TEXT]
    -> /LCD/N/display [0|1]        éteint / allume l'affichage
    -> /LCD/N/backlight [0|1]
    -> /LCD/N/cursor [0|1]         curseur souligné
    -> /LCD/N/blink [0|1]          curseur clignotant
    -> /LCD/N/textDir [0|1]        0 : gauche -> droite, 1 : droite -> gauche
    -> /LCD/N/autoscroll [0|1]
    -> /LCD/N/drawProgressBar [PERCENT]        sur la ligne 0, PERCENT borné à 0..100
    -> /LCD/N/drawProgressBar [PERCENT, ROW]
    -> /LCD/N/isConnected

  ⚠ La plupart de ces modules sont en 5 V : voir I2CBus.h.
*/

#include "I2CBus.h"
#include <DIYables_LCD_I2C.h>

class LcdDisplay : public sak::Device {
    // Argument optionnel du setup : /setup/LCD [ADDRESS [COLUMNS [ROWS]]]
    static uint8_t arg(const sak::Message& setup, size_t n, uint8_t fallback) {
      return setup.size() > n ? setup.getInt(n) : fallback;
    }

    i2cBus::Address  address;
    DIYables_LCD_I2C lcd;     // membre direct : son constructeur ne touche pas au bus

    void ack(const char* command) {
      reply(command, lcd.isConnected() ? 1 : 0);
    }

    // Les commandes "0|1" se ressemblent toutes : on et off.
    void addSwitch(const char* name, void (DIYables_LCD_I2C::*on)(), void (DIYables_LCD_I2C::*off)()) {
      addCommand(name, "i", [this, name, on, off](const sak::Message& m) {
        (lcd.*(m.getInt(0) == 1 ? on : off))();
        ack(name);
      });
    }

  public :
    explicit LcdDisplay(const sak::Message& setup)
      : lcd(arg(setup, 0, 0x27), arg(setup, 1, 16), arg(setup, 2, 2), Wire) {
      // Utilisés seulement par les commandes : capturés par valeur dans les
      // lambdas plutôt que gardés en membres (jamais par référence : ces
      // variables locales disparaissent à la fin du constructeur).
      const int32_t columns = arg(setup, 1, 16);
      const int32_t rows    = arg(setup, 2, 2);

      String err = address.claim(arg(setup, 0, 0x27));
      if (err.length()) { fail(err); return; }
      lcd.init();             // premier dialogue avec l'écran, après la vérification
      lcd.backlight();
      lcd.setCursor(0, 0);

      addCommand("clear", "[i]", [this, rows](const sak::Message& m) {
        if (m.size() == 0) lcd.clear();
        else if (m.getInt(0) >= 0 && m.getInt(0) < rows) lcd.clearRow(m.getInt(0));
        else { error("row " + String((int)m.getInt(0)) + " out of range (0 to " + String((int)rows - 1) + ")"); return; }
        ack("clear");
      });
      addCommand("home", "", [this](const sak::Message&) { lcd.home(); ack("home"); });
      addCommand("setCursor", "ii", [this, columns, rows](const sak::Message& m) {
        int32_t col = m.getInt(0), row = m.getInt(1);
        if (col < 0 || col >= columns || row < 0 || row >= rows) {
          error("position " + String((int)col) + "," + String((int)row) + " out of screen ("
                + String((int)columns) + " x " + String((int)rows) + ")");
          return;
        }
        lcd.setCursor(col, row);
        ack("setCursor");
      });
      addCommand("print", "s", [this](const sak::Message& m) { lcd.print(m.getString(0)); ack("print"); });
      addSwitch("display",    &DIYables_LCD_I2C::display,     &DIYables_LCD_I2C::noDisplay);
      addSwitch("backlight",  &DIYables_LCD_I2C::backlight,   &DIYables_LCD_I2C::noBacklight);
      addSwitch("cursor",     &DIYables_LCD_I2C::cursor,      &DIYables_LCD_I2C::noCursor);
      addSwitch("blink",      &DIYables_LCD_I2C::blink,       &DIYables_LCD_I2C::noBlink);
      addSwitch("textDir",    &DIYables_LCD_I2C::rightToLeft, &DIYables_LCD_I2C::leftToRight);
      addSwitch("autoscroll", &DIYables_LCD_I2C::autoscroll,  &DIYables_LCD_I2C::noAutoscroll);
      addCommand("drawProgressBar", "i[i]", [this, rows](const sak::Message& m) {
        int32_t row = m.size() > 1 ? m.getInt(1) : 0;
        if (row < 0 || row >= rows) {
          error("row " + String((int)row) + " out of range (0 to " + String((int)rows - 1) + ")");
          return;
        }
        int32_t percent = m.getInt(0) < 0 ? 0 : (m.getInt(0) > 100 ? 100 : m.getInt(0));
        lcd.drawProgressBar(row, percent);
        ack("drawProgressBar");
      });
      addCommand("isConnected", "", [this](const sak::Message&) { ack("isConnected"); });
    }
};
SAK_REGISTER_DEVICE(LcdDisplay, "LCD", "[i][i][i]", 4)

#endif
