#ifndef LCD_I2C_h
#define LCD_I2C_h

#include <DIYables_LCD_I2C.h>
#include <Arduino.h>
#include "Base.h"

namespace Devices {

    class LCD_I2C : public Base {
        const static uint8_t MAX = 1;
        static uint8_t COUNT;
        /*
        0x27 	Very Common 	Default for most I2C LCD modules
        0x3F 	Common 	Alternative address
        0x20 	Less Common 	Some PCF8574 modules
        0x26 	Rare 	Adjustable via jumpers on some modules
        0x38 	Rare 	Some older modules
        */
        DIYables_LCD_I2C * lcd;// I2C address 0x27, 16 columns, 2 rows
    public :
        enum TEXT_DIRECTION {
            LEFT_RIGHT, RIGHT_LEFT
        };
        LCD_I2C(uint8_t lcd_addr=0x27, uint8_t columns = 16, uint8_t rows=2, TwoWire &wire = Wire)
        : lcd(new DIYables_LCD_I2C(lcd_addr, columns, rows, wire)),
            Base(Base::TYPE::DIGITAL_OUT)
        {
            n = LCD_I2C::COUNT++;
            if (LCD_I2C::COUNT > LCD_I2C::MAX) {
                throw "TO MUCH LCD_I2C DEVICE";
            }
            lcd->init();
            lcd->backlight();
            lcd->setCursor(0, 0);
        }
        virtual ~LCD_I2C() override {}
        void clear(int row = -1) { // Clear the display
            if(row == -1){
                this->lcd->clear();
            }else if(row < 2){
                this->lcd->clearRow(row);
            }
        }
        void home() { // Move cursor to home position
            this->lcd->home();
        }
        void display(bool on=true) { // Turn on/off the display
            this->lcd->display();
            on ? this->lcd->display() : this->lcd->noDisplay();
        }
        void backlight(bool on=true) { // Turn on/off the backlight
            on ? this->lcd->backlight() : this->lcd->noBacklight();
        }
        void setCursor(uint8_t column, uint8_t row) { // Set cursor position
            this->lcd->setCursor(column, row);
        }
        void cursor(bool on=true) { // Show/hide underline cursor
            on ? this->lcd->cursor() : this->lcd->noCursor();
        }
        void blink(bool on=true) { // Blink on/off cursor
            on ? this->lcd->blink() : this->lcd->noBlink();
        }
        void print(String s){ // Print text
            this->lcd->print(s);
        }
        void write(char c){ // Print text
            this->lcd->write(c);
        }
        void textDir(TEXT_DIRECTION dir){ // Text flows left to right of right to left
            if(dir == LEFT_RIGHT){
                this->lcd->leftToRight();
            }else if(dir == RIGHT_LEFT){
                this->lcd->rightToLeft();
            }
        }
        void autoscroll(bool on=true) { // Autoscroll on/off
            on ? this->lcd->autoscroll() : this->lcd->noAutoscroll();
        }
        void drawProgressBar(uint8_t percent, uint8_t row = 0) { // Draw a progress bar (0-100%)
            this->lcd->drawProgressBar(row, percent);
        }
        bool isConnected() { // Check if LCD is responding
            return this->lcd->isConnected();
        }

        virtual String toString() override {
            return Base::toString();
        }
    };
    uint8_t LCD_I2C::COUNT = 0;
}
#endif /* LCD_I2C_h */