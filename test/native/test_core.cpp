// Tests du noyau, compilés sur ordinateur (sans ESP32) :
//   ./test/native/run.sh
#include <cstdio>
#include <vector>
#include <map>
#include <deque>
#include <string>
#include <fstream>
#include <sstream>
#include "Arduino.h"
#include "core/Core.h"
#include "modules/Modules.h"
#include "system/SystemCommands.h"

namespace stub {
  uint32_t now = 0;
  int pinModes[64];
  int digitalLevels[64];
  int outputLevels[64];
  int risingEdges[64];
  uint16_t analogLevels[64];
  uint16_t touchLevels[64];
  uint32_t nowUs = 0;
  void (*isr[64])(void*);
  void* isrArg[64];
  bool i2cPresent[128];
  bool ssd1306BeginOk = true;
  // Registres simulés des modules I2C lus via I2Cread / I2CwriteByte (MPU9250)
  std::map<uint8_t, std::map<uint8_t, uint8_t> > i2cRegisters;
  std::map<uint8_t, int> i2cWrites;              // nombre d'écritures par adresse
  // MMA7660
  float mma[3] = {0, 0, 0};
  int mmaInits = 0;
  // MAX30105
  bool maxBeginOk = true;
  uint32_t maxSpeed = 0;
  std::deque<uint32_t> maxSamples;
  // SoftwareSerial
  std::map<int, std::deque<char> > serialIn;
  std::map<int, std::string> serialOut;
  // DHT
  float dhtTemperature = NAN, dhtHumidity = NAN;
  int dhtBegins = 0;
  bool neoPixelMemoryOk = true;
}
TwoWire Wire;

// Liaison des pilotes I2C utilisés par les modules (leur vrai code est dans src/drivers)
void I2CwriteByte(uint8_t address, uint8_t reg, uint8_t data) {
  stub::i2cRegisters[address][reg] = data;
  stub::i2cWrites[address]++;
}
void I2Cread(uint8_t address, uint8_t reg, uint8_t bytes, uint8_t* data) {
  for (uint8_t n = 0; n < bytes; n++) data[n] = stub::i2cRegisters[address][reg + n];
}
void MMA7660::init() { stub::mmaInits++; }
bool MMA7660::getAcceleration(float* ax, float* ay, float* az) {
  *ax = stub::mma[0]; *ay = stub::mma[1]; *az = stub::mma[2];
  return true;
}

/* ---- mini framework ---- */
static int failures = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
  printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { checks++; String _a = (a), _b = (b); if (_a != _b) { failures++; \
  printf("  FAIL %s:%d  %s\n     got      \"%s\"\n     expected \"%s\"\n", __FILE__, __LINE__, #a, _a.c_str(), _b.c_str()); } } while (0)

struct FakeTransport : sak::Transport {
  std::vector<sak::Message> sent;
  std::vector<sak::Message> debugged;
  void send(const sak::Message& m) override { sent.push_back(m); }
  void debug(const sak::Message& m) override { debugged.push_back(m); }
  String last() { return sent.empty() ? String("<rien>") : sent.back().toString(); }
  void clear() { sent.clear(); debugged.clear(); }
};

/* Composant de test : commandes de même nom / signatures différentes, argument texte. */
class Display : public sak::Device {
  public :
    String text;
    int32_t cleared = -1;
    explicit Display(const sak::Message& setup) : text(setup.getString(0)) {
      addCommand("clear", "",  [this](const sak::Message&)   { cleared = 0; reply("clear", 0); });
      addCommand("clear", "i", [this](const sak::Message& m) { cleared = m.getInt(0); reply("clear", cleared); });
    }
};
SAK_REGISTER_DEVICE(Display, "display_test", "s", 2)

static void reset() {
  for (sak::DeviceType* t = sak::DeviceType::head(); t; t = t->next) {
    t->count = 0;
    if (t->resource) t->resource->used = 0;
  }
  pwmShared::driver().reset();
  i2cBus::claimed().clear();
  for (int n = 0; n < 128; n++) stub::i2cPresent[n] = false;
  stub::ssd1306BeginOk = true;
  stub::i2cRegisters.clear();
  stub::i2cWrites.clear();
  stub::mma[0] = stub::mma[1] = stub::mma[2] = 0;
  stub::mmaInits = 0;
  stub::maxBeginOk = true;
  stub::maxSpeed = 0;
  stub::maxSamples.clear();
  stub::serialIn.clear();
  stub::serialOut.clear();
  stub::nowUs = 0;
  stub::dhtTemperature = stub::dhtHumidity = NAN;
  stub::dhtBegins = 0;
  stub::neoPixelMemoryOk = true;
  for (int n = 0; n < 64; n++) { stub::isr[n] = nullptr; stub::isrArg[n] = nullptr; }
  for (int n = 0; n < 64; n++) { stub::pinModes[n] = 0; stub::digitalLevels[n] = 0; stub::outputLevels[n] = 0; stub::risingEdges[n] = 0; stub::analogLevels[n] = 0; stub::touchLevels[n] = 0; }
  stub::now = 1000;
}

static void test_split_path() {
  std::vector<String> p = sak::splitPath("/potentiometer/0/delay");
  CHECK(p.size() == 3);
  CHECK_EQ(p[0], "potentiometer"); CHECK_EQ(p[2], "delay");
  CHECK(sak::splitPath("//a//b/").size() == 2);
  CHECK(sak::isNumber("12")); CHECK(!sak::isNumber("last")); CHECK(!sak::isNumber(""));
}

static void test_setup_and_status() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(r.dispatch(sak::Message("/setup/potentiometer").addInt(34)));
  CHECK_EQ(t.last(), "/potentiometer/0/status 0");
  CHECK(r.dispatch(sak::Message("/setup/potentiometer").addInt(35)));
  CHECK_EQ(t.last(), "/potentiometer/1/status 1");
  // numérotation par type
  CHECK(r.dispatch(sak::Message("/setup/output").addInt(2)));
  CHECK_EQ(t.last(), "/output/0/status 0");
  CHECK(stub::pinModes[2] == OUTPUT);
}

static void test_unknown_types_are_left_to_legacy() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(!r.dispatch(sak::Message("/setup/unknownThing").addInt(4)));
  CHECK(!r.dispatch(sak::Message("/unknownThing/0/run")));
  CHECK(!r.dispatch(sak::Message("/setup/SSID").addString("x")));
  CHECK(!r.dispatch(sak::Message("/restart")));
  CHECK(t.sent.empty());
}

static void test_errors_instead_of_throw() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(r.dispatch(sak::Message("/setup/potentiometer")));            // argument manquant
  CHECK_EQ(t.last(), "/error /setup/potentiometer : \"i\" needed, \"\" received");
  for (int n = 0; n < 4; n++) r.dispatch(sak::Message("/setup/potentiometer").addInt(32 + n));
  t.clear();
  CHECK(r.dispatch(sak::Message("/setup/potentiometer").addInt(36)));  // 5e : max 4
  CHECK_EQ(t.last(), "/error /setup/potentiometer : too many potentiometer (max 4)");
  CHECK(r.size() == 4);
  CHECK(r.dispatch(sak::Message("/output/3/run").addInt(1)));          // composant inexistant
  CHECK(t.last().startsWith("/error /output/3/run : no output #3"));
  CHECK(r.dispatch(sak::Message("/potentiometer/0/foo")));
  CHECK(t.last().startsWith("/error /potentiometer/0/foo : unknown command"));
  CHECK(r.dispatch(sak::Message("/potentiometer/0/delay").addString("x")));
  CHECK_EQ(t.last(), "/error /potentiometer/0/delay : \"i\" or \"\" needed, \"s\" received");
}

static void test_sensor_change_delay_active_strob() {
  reset(); FakeTransport t; sak::Router r(t);
  r.dispatch(sak::Message("/setup/potentiometer").addInt(34));
  t.clear();
  stub::analogLevels[34] = 100;
  r.update();                                   // première lecture : toujours envoyée
  CHECK_EQ(t.last(), "/potentiometer/0 100");
  t.clear(); r.update();                        // inchangé : rien
  CHECK(t.sent.empty());
  stub::analogLevels[34] = 200; stub::now += 1; r.update();
  CHECK_EQ(t.last(), "/potentiometer/0 200");

  // delay
  r.dispatch(sak::Message("/potentiometer/0/delay").addInt(50));
  CHECK_EQ(t.last(), "/potentiometer/0/delay/status 50");
  t.clear();
  stub::analogLevels[34] = 300; stub::now += 10; r.update();
  CHECK(t.sent.empty());                        // trop tôt
  stub::now += 50; r.update();
  CHECK_EQ(t.last(), "/potentiometer/0 300");

  // lecture d'un paramètre sans argument
  r.dispatch(sak::Message("/potentiometer/0/delay"));
  CHECK_EQ(t.last(), "/potentiometer/0/delay/status 50");

  // active
  r.dispatch(sak::Message("/potentiometer/0/active").addInt(0));
  CHECK_EQ(t.last(), "/potentiometer/0/active/status 0");
  t.clear(); stub::analogLevels[34] = 400; stub::now += 100; r.update();
  CHECK(t.sent.empty());

  // strob : envoi continu
  r.dispatch(sak::Message("/potentiometer/0/active").addInt(1));
  r.dispatch(sak::Message("/potentiometer/0/strob").addInt(1));
  r.dispatch(sak::Message("/potentiometer/0/delay").addInt(0));
  t.clear();
  r.update(); stub::now += 1; r.update(); stub::now += 1; r.update();
  CHECK(t.sent.size() == 3);
}

static void test_inputs_and_last() {
  reset(); FakeTransport t; sak::Router r(t);
  stub::digitalLevels[4] = HIGH;                // pullup relâché
  r.dispatch(sak::Message("/setup/input_pullup").addInt(4));
  CHECK(stub::pinModes[4] == INPUT_PULLUP);
  r.dispatch(sak::Message("/setup/input").addInt(5));
  CHECK(stub::pinModes[5] == INPUT);
  t.clear(); r.update();
  CHECK(t.sent.size() == 2);
  CHECK_EQ(t.sent[0].toString(), "/input_pullup/0 0");
  CHECK_EQ(t.sent[1].toString(), "/input/0 0");
  stub::digitalLevels[4] = LOW; stub::now += 200; t.clear(); r.update();
  CHECK_EQ(t.last(), "/input_pullup/0 1");      // appuyé = 1

  // "last" désigne le dernier du type demandé, pas le dernier composant tout court
  r.dispatch(sak::Message("/input_pullup/last/delay").addInt(7));
  CHECK_EQ(t.last(), "/input_pullup/0/delay/status 7");
}

static void test_output() {
  reset(); FakeTransport t; sak::Router r(t);
  r.dispatch(sak::Message("/setup/output").addInt(2));
  r.dispatch(sak::Message("/output/0/run").addInt(5));
  CHECK(stub::outputLevels[2] == HIGH);
  CHECK_EQ(t.last(), "/output/0/run/status 1");
  r.dispatch(sak::Message("/output/0/run").addInt(0));
  CHECK(stub::outputLevels[2] == LOW);
  r.dispatch(sak::Message("/output/0/run"));
  CHECK_EQ(t.last(), "/error /output/0/run : \"i\" needed, \"\" received");
}

static void test_overloaded_commands() {
  reset(); FakeTransport t; sak::Router r(t);
  r.dispatch(sak::Message("/setup/display_test").addString("hello"));
  Display* d = (Display*)r.at(0);
  CHECK_EQ(d->text, "hello");
  r.dispatch(sak::Message("/display_test/0/clear"));
  CHECK(d->cleared == 0);
  r.dispatch(sak::Message("/display_test/0/clear").addInt(3));
  CHECK(d->cleared == 3);
  r.dispatch(sak::Message("/display_test/0/clear").addFloat(1.0f));
  CHECK_EQ(t.last(), "/error /display_test/0/clear : \"\" or \"i\" needed, \"f\" received");
}

static void test_burn_roundtrip() {
  reset(); FakeTransport t; sak::Router r(t);
  r.dispatch(sak::Message("/setup/potentiometer").addInt(34));
  r.dispatch(sak::Message("/potentiometer/0/delay").addInt(20));
  r.dispatch(sak::Message("/setup/input_pullup").addInt(4));
  r.dispatch(sak::Message("/input_pullup/0/strob").addInt(1));
  r.dispatch(sak::Message("/input_pullup/0/active").addInt(0));
  r.dispatch(sak::Message("/setup/output").addInt(2));
  r.dispatch(sak::Message("/setup/display_test").addString("a b%c"));
  String burned = r.serialize();
  CHECK_EQ(burned,
    "/setup/potentiometer i:34 delay=20 active=1 strob=0\n"
    "/setup/input_pullup i:4 delay=100 active=0 strob=1\n"
    "/setup/output i:2\n"
    "/setup/display_test s:a%20b%25c\n");

  // "redémarrage"
  reset(); FakeTransport t2; sak::Router r2(t2);
  int start = 0;
  while (start < (int)burned.length()) {
    int end = burned.indexOf('\n', start);
    CHECK(r2.restore(burned.substring(start, end)));
    start = end + 1;
  }
  CHECK(r2.size() == 4);
  CHECK_EQ(r2.serialize(), burned);
  CHECK_EQ(((Display*)r2.at(3))->text, "a b%c");
  CHECK(stub::pinModes[4] == INPUT_PULLUP);
  CHECK_EQ(t2.sent[0].toString(), "/potentiometer/0/status 0");

  // ligne invalide / type inconnu
  CHECK(!r2.restore(""));
  CHECK(!r2.restore("/setup/unknown i:3"));
  CHECK(!r2.restore("8 34 0 1"));               // ancien format : géré par main.cpp
}

static void test_poly_button() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(r.dispatch(sak::Message("/setup/polyButton")));
  CHECK_EQ(t.last(), "/polyButton/0/status 0");
  r.dispatch(sak::Message("/polyButton/0/add").addInt(4));
  CHECK_EQ(t.last(), "/polyButton/0/add/status 4");
  r.dispatch(sak::Message("/polyButton/0/add").addInt(5));
  r.dispatch(sak::Message("/polyButton/0/add").addInt(6));

  stub::digitalLevels[4] = 1; stub::digitalLevels[5] = 0; stub::digitalLevels[6] = 1;
  t.clear(); r.update();
  CHECK_EQ(t.last(), "/polyButton/0 101");
  CHECK(t.sent.back().args[0].type == 's');      // envoyé comme String OSC
  CHECK(stub::pinModes[6] == INPUT_PULLUP);      // dernière broche lue
  CHECK(stub::pinModes[4] == OUTPUT && stub::outputLevels[4] == LOW); // les autres à la masse

  // 17e broche : erreur, et l'appel raté n'est pas sauvegardé
  for (int p = 7; p < 20; p++) r.dispatch(sak::Message("/polyButton/0/add").addInt(p));
  t.clear();
  r.dispatch(sak::Message("/polyButton/0/add").addInt(30));
  CHECK_EQ(t.last(), "/error /polyButton/0 : too many pins (max 16)");
  String burned = r.serialize();
  CHECK(burned.startsWith("/setup/polyButton delay=100 active=1 strob=0 +add,i:4 +add,i:5 +add,i:6 +add,i:7"));
  CHECK(std::string(burned.c_str()).find("i:30") == std::string::npos);
}

static void test_persisted_commands_roundtrip() {
  reset(); FakeTransport t; sak::Router r(t);
  r.dispatch(sak::Message("/setup/polyButton"));
  r.dispatch(sak::Message("/polyButton/0/add").addInt(4));
  r.dispatch(sak::Message("/polyButton/0/add").addInt(5));
  r.dispatch(sak::Message("/polyButton/0/strob").addInt(1));
  String burned = r.serialize();
  CHECK_EQ(burned, "/setup/polyButton delay=100 active=1 strob=1 +add,i:4 +add,i:5\n");

  reset(); FakeTransport t2; sak::Router r2(t2);
  CHECK(r2.restore(burned.substring(0, burned.length() - 1)));
  CHECK_EQ(r2.serialize(), burned);            // ni perdu, ni rejoué deux fois
  stub::digitalLevels[4] = 1; stub::digitalLevels[5] = 0;
  t2.clear(); r2.update();
  CHECK_EQ(t2.last(), "/polyButton/0 10");

  // Ancien format converti par main.cpp (broches + delay/active)
  reset(); FakeTransport t3; sak::Router r3(t3);
  CHECK(r3.restore("/setup/polyButton delay=50 active=0 +add,i:12 +add,i:13"));
  CHECK_EQ(r3.serialize(), "/setup/polyButton delay=50 active=0 strob=0 +add,i:12 +add,i:13\n");
}

static void test_encoder() {
  reset(); FakeTransport t; sak::Router r(t);
  ESP32Encoder::instances().clear();
  CHECK(r.dispatch(sak::Message("/setup/encoder").addInt(18).addInt(19)));
  CHECK_EQ(t.last(), "/encoder/0/status 0");
  CHECK(ESP32Encoder::instances().size() == 1);
  ESP32Encoder* hw = ESP32Encoder::instances()[0];
  CHECK(hw->dt == 18 && hw->clk == 19);

  t.clear(); r.update();
  CHECK_EQ(t.last(), "/encoder/0 0");
  hw->count = 6; stub::now += 1; r.update();     // 3 crans (2 impulsions par cran)
  CHECK_EQ(t.last(), "/encoder/0 3");
  hw->count = -4; stub::now += 1; r.update();
  CHECK_EQ(t.last(), "/encoder/0 -2");

  r.dispatch(sak::Message("/encoder/0/reset"));
  CHECK_EQ(t.last(), "/encoder/0/reset/status 0");
  CHECK(hw->count == 0);
  stub::now += 1; r.update();
  CHECK_EQ(t.last(), "/encoder/0 0");

  r.dispatch(sak::Message("/encoder/0/delay").addInt(30));
  CHECK_EQ(r.serialize(), "/setup/encoder i:18 i:19 delay=30 active=1 strob=0\n");
  // ancienne sauvegarde "type DT CLK delay active", convertie par main.cpp
  reset(); FakeTransport t2; sak::Router r2(t2);
  CHECK(r2.restore("/setup/encoder i:4 i:5 delay=10 active=0"));
  CHECK_EQ(r2.serialize(), "/setup/encoder i:4 i:5 delay=10 active=0 strob=0\n");
  CHECK(r.dispatch(sak::Message("/setup/encoder").addInt(4)));
  CHECK_EQ(t.last(), "/error /setup/encoder : \"ii\" needed, \"i\" received");
}

static void test_touch() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(r.dispatch(sak::Message("/setup/touch").addInt(4)));
  CHECK_EQ(t.last(), "/touch/0/status 0");
  stub::touchLevels[4] = 60;
  t.clear(); r.update();
  CHECK_EQ(t.last(), "/touch/0 60");
  // valeur bruitée : rien n'est envoyé avant les 100 ms
  stub::touchLevels[4] = 58; stub::now += 50; t.clear(); r.update();
  CHECK(t.sent.empty());
  stub::now += 50; r.update();
  CHECK_EQ(t.last(), "/touch/0 58");
  CHECK_EQ(r.serialize(), "/setup/touch i:4 delay=100 active=1 strob=0\n");
  // ancienne sauvegarde "type pin delay active", convertie par main.cpp
  reset(); FakeTransport t2; sak::Router r2(t2);
  CHECK(r2.restore("/setup/touch i:27 delay=20 active=0"));
  CHECK_EQ(r2.serialize(), "/setup/touch i:27 delay=20 active=0 strob=0\n");
}

static void test_pwm_servo_dcmotor() {
  reset(); FakeTransport t; sak::Router r(t);
  Pwm& hw = pwmShared::driver();

  CHECK(r.dispatch(sak::Message("/setup/PWM").addInt(2)));
  CHECK_EQ(t.last(), "/PWM/0/status 0");
  CHECK(hw.mem[0].pin == 2 && hw.mem[1].pin == 2);   // la paire entière est réservée
  r.dispatch(sak::Message("/PWM/0/run").addInt(300));
  CHECK_EQ(t.last(), "/PWM/0/run/status 255");       // borné à 0..255
  CHECK(hw.duty[2] == 255);

  CHECK(r.dispatch(sak::Message("/setup/servo").addInt(13)));
  CHECK_EQ(t.last(), "/servo/0/status 0");           // numérotation propre à chaque type
  CHECK(hw.mem[2].pin == 13 && hw.mem[3].pin == 13);
  r.dispatch(sak::Message("/servo/0/pos").addInt(90));
  CHECK_EQ(t.last(), "/servo/0/pos/status 90");
  CHECK(hw.servo[13] == 90.0f);

  CHECK(r.dispatch(sak::Message("/setup/DCmotor").addInt(25).addInt(26).addInt(27)));
  CHECK_EQ(t.last(), "/DCmotor/0/status 0");
  CHECK(stub::pinModes[25] == OUTPUT && stub::pinModes[26] == OUTPUT);
  CHECK(stub::outputLevels[25] == LOW && stub::outputLevels[26] == LOW);   // démarre à l'arrêt
  r.dispatch(sak::Message("/DCmotor/0/speed").addInt(50));
  CHECK_EQ(t.last(), "/DCmotor/0/speed/status 50");
  CHECK(hw.duty[27] == 127);
  r.dispatch(sak::Message("/DCmotor/0/dir").addInt(1));
  CHECK_EQ(t.last(), "/DCmotor/0/dir/status 1");
  CHECK(stub::outputLevels[25] == LOW && stub::outputLevels[26] == HIGH);  // avant
  r.dispatch(sak::Message("/DCmotor/0/dir").addInt(-7));
  CHECK_EQ(t.last(), "/DCmotor/0/dir/status -1");
  CHECK(stub::outputLevels[25] == HIGH && stub::outputLevels[26] == LOW);  // arrière
  r.dispatch(sak::Message("/DCmotor/0/dir").addInt(0));
  CHECK(stub::outputLevels[25] == LOW && stub::outputLevels[26] == LOW);   // arrêt

  CHECK(pwmShared::channels().used == 3);
}

static void test_dc_motor_two_pins() {
  reset(); FakeTransport t; sak::Router r(t);
  Pwm& hw = pwmShared::driver();
  CHECK(r.dispatch(sak::Message("/setup/DCmotor").addInt(25).addInt(26)));   // DRV8833 : IN1, IN2
  CHECK_EQ(t.last(), "/DCmotor/0/status 0");
  CHECK(hw.mem[0].pin == 25 && hw.mem[1].pin == 26);    // les 2 canaux d'une même paire
  CHECK(pwmShared::channels().used == 1);                // une seule paire consommée
  CHECK(hw.duty[25] == 0 && hw.duty[26] == 0);          // démarre à l'arrêt

  r.dispatch(sak::Message("/DCmotor/0/speed").addInt(50));
  CHECK(hw.duty[25] == 0 && hw.duty[26] == 0);          // vitesse sans sens : toujours à l'arrêt
  r.dispatch(sak::Message("/DCmotor/0/dir").addInt(1));
  CHECK(hw.duty[25] == 127 && hw.duty[26] == 0);        // avant : PWM sur IN1
  r.dispatch(sak::Message("/DCmotor/0/dir").addInt(-1));
  CHECK(hw.duty[25] == 0 && hw.duty[26] == 127);        // arrière : PWM sur IN2
  r.dispatch(sak::Message("/DCmotor/0/speed").addInt(100));
  CHECK(hw.duty[26] == 255);
  r.dispatch(sak::Message("/DCmotor/0/dir").addInt(0));
  CHECK(hw.duty[25] == 0 && hw.duty[26] == 0);          // arrêt : roue libre

  // mélange avec les autres composants PWM : les paires restent cohérentes
  r.dispatch(sak::Message("/setup/servo").addInt(13));
  CHECK(hw.mem[2].pin == 13 && hw.mem[3].pin == 13);
  CHECK(r.dispatch(sak::Message("/setup/DCmotor").addInt(16).addInt(17).addInt(18)));   // L298N
  CHECK(hw.mem[4].pin == 18 && hw.mem[5].pin == 18);
  CHECK(r.dispatch(sak::Message("/setup/DCmotor").addInt(32).addInt(33)));
  CHECK(hw.mem[6].pin == 32 && hw.mem[7].pin == 33);
  CHECK(pwmShared::channels().used == 4);

  // erreurs : rien n'est attaché
  CHECK(r.dispatch(sak::Message("/setup/DCmotor").addInt(4).addInt(4)));
  CHECK_EQ(t.last(), "/error /setup/DCmotor : IN1 and IN2 must be different pins");
  CHECK(r.dispatch(sak::Message("/setup/DCmotor").addInt(4).addInt(35)));
  CHECK_EQ(t.last(), "/error /setup/DCmotor : pin 35 can't output PWM");
  CHECK(r.dispatch(sak::Message("/setup/DCmotor").addInt(4).addInt(13)));
  CHECK_EQ(t.last(), "/error /setup/DCmotor : pin 13 is already used by another PWM component");
  CHECK(hw.mem[8].pin == 255);
  CHECK(pwmShared::channels().used == 4);
  CHECK(r.dispatch(sak::Message("/setup/DCmotor").addInt(4)));
  CHECK_EQ(t.last(), "/error /setup/DCmotor : \"ii[i]\" needed, \"i\" received");

  CHECK_EQ(r.serialize(), "/setup/DCmotor i:25 i:26 freq=20000\n/setup/servo i:13\n/setup/DCmotor i:16 i:17 i:18 freq=20000\n/setup/DCmotor i:32 i:33 freq=20000\n");
}

static void test_dc_motor_frequency() {
  reset(); FakeTransport t; sak::Router r(t);
  Pwm& hw = pwmShared::driver();
  r.dispatch(sak::Message("/setup/DCmotor").addInt(25).addInt(26).addInt(27));   // L298N
  CHECK(hw.freq[27] == 20000);                           // défaut : inaudible
  r.dispatch(sak::Message("/DCmotor/0/freq"));
  CHECK_EQ(t.last(), "/DCmotor/0/freq/status 20000");
  r.dispatch(sak::Message("/DCmotor/0/speed").addInt(50));
  r.dispatch(sak::Message("/DCmotor/0/freq").addInt(1000));
  CHECK_EQ(t.last(), "/DCmotor/0/freq/status 1000");
  CHECK(hw.freq[27] == 1000 && hw.duty[27] == 127);    // appliquée tout de suite, vitesse gardée
  r.dispatch(sak::Message("/DCmotor/0/freq").addInt(100000));
  CHECK_EQ(t.last(), "/DCmotor/0/freq/status 40000");    // bornée
  r.dispatch(sak::Message("/DCmotor/0/freq").addInt(5));
  CHECK_EQ(t.last(), "/DCmotor/0/freq/status 100");

  r.dispatch(sak::Message("/setup/DCmotor").addInt(32).addInt(33));               // DRV8833
  r.dispatch(sak::Message("/DCmotor/1/freq").addInt(25000));
  CHECK(hw.freq[32] == 25000 && hw.freq[33] == 25000);  // les deux broches de la paire

  // /burn garde la fréquence
  r.dispatch(sak::Message("/DCmotor/0/freq").addInt(1500));
  String saved = r.serialize();
  CHECK_EQ(saved, "/setup/DCmotor i:25 i:26 i:27 freq=1500\n/setup/DCmotor i:32 i:33 freq=25000\n");
  reset(); FakeTransport t2; sak::Router r2(t2);
  CHECK(r2.restore("/setup/DCmotor i:25 i:26 i:27 freq=1500"));
  CHECK(pwmShared::driver().freq[27] == 1500);
}

static void test_tone() {
  reset(); FakeTransport t; sak::Router r(t);
  Pwm& hw = pwmShared::driver();
  CHECK(r.dispatch(sak::Message("/setup/tone").addInt(25)));
  CHECK_EQ(t.last(), "/tone/0/status 0");
  CHECK(hw.mem[0].pin == 25 && hw.mem[1].pin == 25);     // paire réservée
  CHECK(pwmShared::channels().used == 1);
  CHECK(hw.duty[25] == 0);                               // démarre en silence

  r.dispatch(sak::Message("/tone/0/freq").addInt(440));
  CHECK_EQ(t.last(), "/tone/0/freq/status 440");
  CHECK(hw.freq[25] == 440 && hw.duty[25] == 128);      // carré à 50 %
  r.dispatch(sak::Message("/tone/0/freq").addInt(0));
  CHECK_EQ(t.last(), "/tone/0/freq/status 0");
  CHECK(hw.duty[25] == 0);                               // silence
  r.dispatch(sak::Message("/tone/0/freq").addInt(50000));
  CHECK_EQ(t.last(), "/tone/0/freq/status 20000");       // bornée
  r.dispatch(sak::Message("/tone/0/freq").addInt(-3));
  CHECK_EQ(t.last(), "/tone/0/freq/status 0");

  // deux sons en même temps, chacun sa fréquence, et le PWM n'est pas touché
  r.dispatch(sak::Message("/setup/PWM").addInt(2));
  r.dispatch(sak::Message("/setup/tone").addInt(26));
  r.dispatch(sak::Message("/tone/0/freq").addInt(440));
  r.dispatch(sak::Message("/tone/1/freq").addInt(660));
  CHECK(hw.freq[25] == 440 && hw.freq[26] == 660);
  CHECK(hw.mem[2].pin == 2 && hw.mem[3].pin == 2);
  CHECK(pwmShared::channels().used == 3);

  CHECK(r.dispatch(sak::Message("/setup/tone").addInt(35)));
  CHECK_EQ(t.last(), "/error /setup/tone : pin 35 can't output PWM");
  CHECK(pwmShared::channels().used == 3);
  CHECK_EQ(r.serialize(), "/setup/tone i:25\n/setup/PWM i:2\n/setup/tone i:26\n");
}

static void test_shared_resource_limit() {
  reset(); FakeTransport t; sak::Router r(t);
  // 5 PWM + 3 servos = 8 paires : tout est pris
  for (int n = 0; n < 5; n++) r.dispatch(sak::Message("/setup/PWM").addInt(2 + n));
  for (int n = 0; n < 3; n++) r.dispatch(sak::Message("/setup/servo").addInt(12 + n));
  CHECK(pwmShared::channels().used == 8);
  CHECK(r.size() == 8);

  t.clear();
  CHECK(r.dispatch(sak::Message("/setup/DCmotor").addInt(25).addInt(26).addInt(27)));
  CHECK_EQ(t.last(), "/error /setup/DCmotor : no PWM channel left (8/8 used)");
  CHECK(r.size() == 8);
  CHECK(stub::pinModes[25] == 0);                // rien n'a été construit
  r.dispatch(sak::Message("/setup/servo").addInt(15));
  CHECK_EQ(t.last(), "/error /setup/servo : no PWM channel left (8/8 used)");
}

static void test_setup_failure() {
  reset(); FakeTransport t; sak::Router r(t);
  // GPIO 34..39 sont des entrées seules : le composant refuse de se créer
  CHECK(r.dispatch(sak::Message("/setup/servo").addInt(35)));
  CHECK_EQ(t.last(), "/error /setup/servo : pin 35 can't output PWM");
  CHECK(r.size() == 0);
  CHECK(pwmShared::channels().used == 0);        // ni ressource consommée…
  r.dispatch(sak::Message("/setup/servo").addInt(13));
  CHECK_EQ(t.last(), "/servo/0/status 0");       // …ni numéro
}

static void test_pwm_burn_roundtrip() {
  reset(); FakeTransport t; sak::Router r(t);
  r.dispatch(sak::Message("/setup/PWM").addInt(2));
  r.dispatch(sak::Message("/setup/servo").addInt(13));
  r.dispatch(sak::Message("/setup/DCmotor").addInt(25).addInt(26).addInt(27));
  String burned = r.serialize();
  CHECK_EQ(burned, "/setup/PWM i:2\n/setup/servo i:13\n/setup/DCmotor i:25 i:26 i:27 freq=20000\n");
  reset(); FakeTransport t2; sak::Router r2(t2);
  int start = 0;
  while (start < (int)burned.length()) {
    int end = burned.indexOf('\n', start);
    CHECK(r2.restore(burned.substring(start, end)));
    start = end + 1;
  }
  CHECK_EQ(r2.serialize(), burned);
  CHECK(pwmShared::channels().used == 3);
}

static void test_optional_arguments() {
  sak::Message zero("/x");
  sak::Message one("/x");   one.addInt(1);
  sak::Message two("/x");   two.addInt(1).addInt(2);
  sak::Message three("/x"); three.addInt(1).addInt(2).addInt(3);
  sak::Message four("/x");  four.addInt(1).addInt(2).addInt(3).addInt(4);
  CHECK(two.matches("ii[ii]"));
  CHECK(four.matches("ii[ii]"));
  CHECK(!three.matches("ii[ii]"));               // groupe tout ou rien
  CHECK(!one.matches("ii[ii]"));
  CHECK(one.matches("i[i][i]") && two.matches("i[i][i]") && three.matches("i[i][i]"));
  CHECK(!four.matches("i[i][i]"));
  CHECK(zero.matches("[i]") && one.matches("[i]") && !two.matches("[i]"));
  CHECK(sak::Message("/x").addInt(1).addFloat(2).matches("i[f]"));
  CHECK(!sak::Message("/x").addInt(1).addInt(2).matches("i[f]"));
  CHECK(zero.matches("") && !one.matches(""));
  CHECK(sak::Message("/x").addFloat(1).matches("*"));
  // signatures mal formées : jamais acceptées au-delà de la partie obligatoire
  CHECK(!two.matches("i[i"));
  CHECK(!three.matches("i[i]i"));
}

static void test_stepper_setup() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(r.dispatch(sak::Message("/setup/stepper").addInt(18).addInt(19)));
  CHECK_EQ(t.last(), "/stepper/0/status 0");
  CHECK(r.dispatch(sak::Message("/setup/stepper").addInt(25).addInt(26).addInt(27).addInt(14)));
  CHECK_EQ(t.last(), "/stepper/1/status 1");          // numérotation commune 2 et 4 fils
  CHECK(stub::pinModes[14] == OUTPUT);
  CHECK(r.dispatch(sak::Message("/setup/stepper").addInt(1).addInt(2).addInt(3)));
  CHECK_EQ(t.last(), "/error /setup/stepper : \"ii[ii]\" needed, \"iii\" received");
  CHECK(r.size() == 2);
  // les anciennes adresses ne sont plus reconnues : laissées aux handlers historiques
  CHECK(!r.dispatch(sak::Message("/setup/stepper/2pin").addInt(18).addInt(19)));
}

static void test_stepper_2pin() {
  reset(); FakeTransport t; sak::Router r(t);
  r.dispatch(sak::Message("/setup/stepper").addInt(18).addInt(19));   // DIR, STEP
  r.dispatch(sak::Message("/stepper/0/speed").addInt(100));
  CHECK_EQ(t.last(), "/stepper/0/speed/status 100");
  r.dispatch(sak::Message("/stepper/0/dist").addInt(3));
  CHECK_EQ(t.last(), "/stepper/0/dist/status 3");
  t.clear();
  r.update();                                            // 1er pas immédiat
  CHECK(stub::risingEdges[19] == 1);
  CHECK(stub::outputLevels[19] == LOW);                  // impulsion terminée
  CHECK(stub::outputLevels[18] == HIGH);                 // sens horaire
  stub::now += 1; r.update();
  CHECK(stub::risingEdges[19] == 1);                     // trop tôt (3 ms à vitesse 100)
  stub::now += 2; r.update();
  CHECK(stub::risingEdges[19] == 2);
  CHECK(t.sent.empty());
  stub::now += 3; r.update();
  CHECK(stub::risingEdges[19] == 3);
  CHECK_EQ(t.last(), "/stepper/0/dist/status 0");        // arrivé
  stub::now += 100; r.update();
  CHECK(stub::risingEdges[19] == 3);                     // plus rien

  r.dispatch(sak::Message("/stepper/0/dist").addInt(-2));
  stub::now += 100; r.update();
  CHECK(stub::outputLevels[18] == LOW);                  // anti-horaire
  // dist 0 : arrêt immédiat
  r.dispatch(sak::Message("/stepper/0/dist").addInt(0));
  stub::now += 100; r.update();
  CHECK(stub::risingEdges[19] == 4);
}

static void test_stepper_4pin() {
  reset(); FakeTransport t; sak::Router r(t);
  r.dispatch(sak::Message("/setup/stepper").addInt(25).addInt(26).addInt(27).addInt(14));
  r.dispatch(sak::Message("/stepper/0/speed").addInt(0));   // 20 ms par pas
  r.dispatch(sak::Message("/stepper/0/dist").addInt(5));
  const int A = 25, B = 26, C = 27, D = 14;
  r.update();
  CHECK(stub::outputLevels[A] == HIGH && stub::outputLevels[B] == LOW);
  stub::now += 19; r.update();
  CHECK(stub::outputLevels[A] == HIGH);                     // pas encore
  stub::now += 1; r.update();
  CHECK(stub::outputLevels[B] == HIGH && stub::outputLevels[A] == LOW);
  stub::now += 20; r.update();
  CHECK(stub::outputLevels[C] == HIGH);
  stub::now += 20; r.update();
  CHECK(stub::outputLevels[D] == HIGH && stub::outputLevels[C] == LOW);
  stub::now += 20; r.update();
  CHECK(stub::outputLevels[A] == HIGH && stub::outputLevels[D] == LOW);  // boucle

  r.dispatch(sak::Message("/stepper/0/dist").addInt(-2));   // demi-tour sans saut de phase
  stub::now += 20; r.update();
  CHECK(stub::outputLevels[D] == HIGH && stub::outputLevels[A] == LOW);
  stub::now += 20; r.update();
  CHECK(stub::outputLevels[C] == HIGH);

  // la vitesse est bornée et sauvegardée, pas la distance
  r.dispatch(sak::Message("/stepper/0/speed").addInt(150));
  CHECK_EQ(t.last(), "/stepper/0/speed/status 100");
  CHECK_EQ(r.serialize(), "/setup/stepper i:25 i:26 i:27 i:14 speed=100\n");
}

static void test_stepper_burn_roundtrip() {
  reset(); FakeTransport t; sak::Router r(t);
  r.dispatch(sak::Message("/setup/stepper").addInt(18).addInt(19));
  r.dispatch(sak::Message("/stepper/0/speed").addInt(80));
  r.dispatch(sak::Message("/setup/stepper").addInt(25).addInt(26).addInt(27).addInt(14));
  String burned = r.serialize();
  CHECK_EQ(burned, "/setup/stepper i:18 i:19 speed=80\n/setup/stepper i:25 i:26 i:27 i:14 speed=50\n");
  reset(); FakeTransport t2; sak::Router r2(t2);
  int start = 0;
  while (start < (int)burned.length()) {
    int end = burned.indexOf('\n', start);
    CHECK(r2.restore(burned.substring(start, end)));
    start = end + 1;
  }
  CHECK_EQ(r2.serialize(), burned);
  CHECK_EQ(t2.sent[1].toString(), "/stepper/1/status 1");
}

static void test_blob() {
  uint8_t data[3] = {1, 2, 255};
  sak::Message m("/x");
  m.addBlob(data, 3);
  CHECK_EQ(m.signature(), "b");
  CHECK(m.getBlob(0).size() == 3 && m.getBlob(0)[2] == 255);
  CHECK_EQ(m.toString(), "/x <3 bytes>");
  CHECK(m.getBlob(5).empty());
}

static void test_i2c_bus() {
  reset(); FakeTransport t; sak::Router r(t);
  // rien de branché
  CHECK(r.dispatch(sak::Message("/setup/LCD")));
  CHECK_EQ(t.last(), "/error /setup/LCD : no I2C device at 0x27 (check wiring : SDA 21, SCL 22)");
  CHECK(r.size() == 0);
  // branché
  stub::i2cPresent[0x27] = true;
  CHECK(r.dispatch(sak::Message("/setup/LCD")));
  CHECK_EQ(t.last(), "/LCD/0/status 0");
  CHECK(Wire.timeout == 20);
  // même adresse
  CHECK(r.dispatch(sak::Message("/setup/LCD").addInt(0x27)));
  CHECK_EQ(t.last(), "/error /setup/LCD : I2C address 0x27 already used");
  // adresse invalide
  CHECK(r.dispatch(sak::Message("/setup/LCD").addInt(200)));
  CHECK_EQ(t.last(), "/error /setup/LCD : invalid I2C address 0xC8 (0x08 to 0x77)");
  // l'adresse est libérée quand la création échoue après la réservation
  stub::i2cPresent[0x3C] = true;
  stub::ssd1306BeginOk = false;
  CHECK(r.dispatch(sak::Message("/setup/display")));
  CHECK_EQ(t.last(), "/error /setup/display : not enough memory for the screen buffer");
  stub::ssd1306BeginOk = true;
  CHECK(r.dispatch(sak::Message("/setup/display")));
  CHECK_EQ(t.last(), "/display/0/status 0");
  CHECK(i2cBus::claimed().size() == 2);
}

static void test_lcd() {
  reset(); FakeTransport t; sak::Router r(t);
  stub::i2cPresent[0x3F] = true;
  CHECK(r.dispatch(sak::Message("/setup/LCD").addInt(0x3F).addInt(20).addInt(4)));
  DIYables_LCD_I2C* lcd = DIYables_LCD_I2C::last();
  CHECK(lcd->addr == 0x3F && lcd->cols == 20 && lcd->rows == 4);
  CHECK(lcd->log == "init;backlight;setCursor0,0;");
  lcd->log.clear();

  r.dispatch(sak::Message("/LCD/0/clear"));
  CHECK_EQ(t.last(), "/LCD/0/clear/status 1");
  r.dispatch(sak::Message("/LCD/0/clear").addInt(3));                 // les 2 formes de clear marchent
  r.dispatch(sak::Message("/LCD/0/clear").addInt(4));
  CHECK_EQ(t.last(), "/error /LCD/0 : row 4 out of range (0 to 3)");
  r.dispatch(sak::Message("/LCD/0/setCursor").addInt(2).addInt(1));
  r.dispatch(sak::Message("/LCD/0/print").addString("hello world"));
  r.dispatch(sak::Message("/LCD/0/drawProgressBar").addInt(50));
  r.dispatch(sak::Message("/LCD/0/drawProgressBar").addInt(75).addInt(2));
  r.dispatch(sak::Message("/LCD/0/textDir").addInt(1));
  r.dispatch(sak::Message("/LCD/0/textDir").addInt(0));
  r.dispatch(sak::Message("/LCD/0/backlight").addInt(0));
  r.dispatch(sak::Message("/LCD/0/blink").addInt(1));
  CHECK_EQ(String(lcd->log.c_str()),
    "clear;clearRow3;setCursor2,1;print:hello world;bar0,50;bar2,75;rightToLeft;leftToRight;noBacklight;blink;");
  CHECK_EQ(t.last(), "/LCD/0/blink/status 1");

  // vérifications de position, avec la taille donnée au setup (20 x 4)
  lcd->log.clear();
  r.dispatch(sak::Message("/LCD/0/setCursor").addInt(19).addInt(3));
  CHECK_EQ(t.last(), "/LCD/0/setCursor/status 1");
  r.dispatch(sak::Message("/LCD/0/setCursor").addInt(20).addInt(0));
  CHECK_EQ(t.last(), "/error /LCD/0 : position 20,0 out of screen (20 x 4)");
  r.dispatch(sak::Message("/LCD/0/setCursor").addInt(0).addInt(-1));
  CHECK_EQ(t.last(), "/error /LCD/0 : position 0,-1 out of screen (20 x 4)");
  r.dispatch(sak::Message("/LCD/0/drawProgressBar").addInt(50).addInt(4));
  CHECK_EQ(t.last(), "/error /LCD/0 : row 4 out of range (0 to 3)");
  r.dispatch(sak::Message("/LCD/0/drawProgressBar").addInt(250));
  r.dispatch(sak::Message("/LCD/0/drawProgressBar").addInt(-5).addInt(3));
  CHECK_EQ(String(lcd->log.c_str()), "setCursor19,3;bar0,100;bar3,0;");   // refusés : rien n'a été envoyé à l'écran

  stub::i2cPresent[0x3F] = false;                                         // écran débranché
  r.dispatch(sak::Message("/LCD/0/isConnected"));
  CHECK_EQ(t.last(), "/LCD/0/isConnected/status 0");
  CHECK_EQ(r.serialize(), "/setup/LCD i:63 i:20 i:4\n");
}

static void test_lcd_defaults() {
  reset(); FakeTransport t; sak::Router r(t);
  stub::i2cPresent[0x27] = true;
  r.dispatch(sak::Message("/setup/LCD"));
  DIYables_LCD_I2C* lcd = DIYables_LCD_I2C::last();
  CHECK(lcd->addr == 0x27 && lcd->cols == 16 && lcd->rows == 2);
  r.dispatch(sak::Message("/LCD/0/setCursor").addInt(15).addInt(2));
  CHECK_EQ(t.last(), "/error /LCD/0 : position 15,2 out of screen (16 x 2)");
}

static void test_oled() {
  reset(); FakeTransport t; sak::Router r(t);
  stub::i2cPresent[0x3D] = true;
  CHECK(r.dispatch(sak::Message("/setup/display").addInt(0x3D)));
  Adafruit_SSD1306* screen = Adafruit_SSD1306::last();
  CHECK(screen->addr == 0x3D);
  int initial = screen->displays;
  r.update(); r.update();
  CHECK(screen->displays == initial);                    // rien de neuf : pas de rafraîchissement

  std::vector<uint8_t> frame(1024, 0);
  frame[0] = 0x80; frame[1023] = 0x01;
  r.dispatch(sak::Message("/display/0/run").addBlob(frame.data(), frame.size()));
  CHECK_EQ(t.last(), "/display/0/run/status 1024");
  CHECK(screen->displays == initial);                    // dessiné au prochain update()
  r.update();
  CHECK(screen->displays == initial + 1);
  CHECK(screen->shown.size() == 1024 && screen->shown[0] == 0x80 && screen->shown[1023] == 0x01);
  r.update();
  CHECK(screen->displays == initial + 1);                // une seule fois

  uint8_t small[2] = {0xFF, 0xFF};
  r.dispatch(sak::Message("/display/0/run").addBlob(small, 2));
  CHECK_EQ(t.last(), "/display/0/run/status 2");
  r.update();
  CHECK(screen->shown[0] == 0xFF && screen->shown[1023] == 0x01);   // le reste de l'image est gardé
  r.dispatch(sak::Message("/display/0/run").addInt(3));
  CHECK_EQ(t.last(), "/error /display/0/run : \"b\" needed, \"i\" received");
}

static void setMpuRegister16(uint8_t address, uint8_t reg, int16_t value) {
  stub::i2cRegisters[address][reg] = (uint8_t)((uint16_t)value >> 8);
  stub::i2cRegisters[address][reg + 1] = (uint8_t)(value & 0xFF);
}

static void test_mpu9250() {
  reset(); FakeTransport t; sak::Router r(t);
  stub::i2cPresent[0x68] = true;
  stub::i2cPresent[0x69] = true;
  CHECK(r.dispatch(sak::Message("/setup/mpu9250")));
  CHECK_EQ(t.last(), "/mpu9250/0/status 0");
  CHECK(stub::i2cRegisters[0x68][0x6B] == 0x01 && stub::i2cRegisters[0x68][27] == 0x10);
  CHECK(r.dispatch(sak::Message("/setup/mpu9250").addInt(0x69)));      // 2e MPU, AD0 à 3,3 V
  CHECK_EQ(t.last(), "/mpu9250/1/status 1");
  CHECK(stub::i2cWrites.count(0x0C) == 0);                              // plus de magnétomètre

  stub::i2cRegisters[0x68][58] = 0x01;                                  // nouvelle mesure prête
  setMpuRegister16(0x68, 59, 16384);                                    // ax = 1 g
  setMpuRegister16(0x68, 63, -16384);                                   // az = -1 g
  setMpuRegister16(0x68, 65, 21);                                       // 21 °C
  setMpuRegister16(0x68, 67, 328);                                      // gx = 10 °/s
  t.clear(); r.update();
  CHECK(t.sent.size() == 6);                             // 3 messages par MPU
  CHECK_EQ(t.sent[0].toString(), "/mpu9250/0/temperature 21.00");
  CHECK_EQ(t.sent[1].toString(), "/mpu9250/0/gyroscope 10.00 0.00 0.00");
  CHECK_EQ(t.sent[2].toString(), "/mpu9250/0/accelerometer 9.81 0.00 -9.81");
  CHECK_EQ(t.sent[2].signature(), "fff");

  // réactivation : le capteur est réinitialisé
  int before = stub::i2cWrites[0x68];
  r.dispatch(sak::Message("/mpu9250/0/active").addInt(0));
  CHECK(stub::i2cWrites[0x68] == before);
  r.dispatch(sak::Message("/mpu9250/0/active").addInt(1));
  CHECK(stub::i2cWrites[0x68] == before + 4);
  r.dispatch(sak::Message("/mpu9250/0/active").addInt(1));              // déjà actif : rien
  CHECK(stub::i2cWrites[0x68] == before + 4);

  CHECK_EQ(r.serialize(), "/setup/mpu9250 delay=100 active=1 strob=0\n/setup/mpu9250 i:105 delay=100 active=1 strob=0\n");
}

static void test_accelerometer() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(r.dispatch(sak::Message("/setup/accel")));
  CHECK_EQ(t.last(), "/error /setup/accel : no I2C device at 0x4C (check wiring : SDA 21, SCL 22)");
  stub::i2cPresent[0x4C] = true;
  CHECK(r.dispatch(sak::Message("/setup/accel")));
  CHECK_EQ(t.last(), "/accel/0/status 0");
  CHECK(stub::mmaInits == 1);
  stub::mma[0] = 0.5f; stub::mma[2] = -1.0f;
  t.clear(); r.update();
  CHECK_EQ(t.last(), "/accel/0 0.50 0.00 -1.00");
  stub::now += 10; t.clear(); r.update();
  CHECK(t.sent.empty());                                  // délai de 33 ms
  stub::now += 30; r.update();
  CHECK(t.sent.empty());                                  // valeur inchangée
  r.dispatch(sak::Message("/accel/0/active").addInt(0));
  r.dispatch(sak::Message("/accel/0/active").addInt(1));
  CHECK(stub::mmaInits == 2);
  CHECK(r.dispatch(sak::Message("/setup/accel")));
  CHECK_EQ(t.last(), "/error /setup/accel : too many accel (max 1)");
}

static void test_i2c_burn_roundtrip() {
  reset(); FakeTransport t; sak::Router r(t);
  stub::i2cPresent[0x27] = stub::i2cPresent[0x3C] = stub::i2cPresent[0x68] = stub::i2cPresent[0x4C] = true;
  r.dispatch(sak::Message("/setup/LCD"));
  r.dispatch(sak::Message("/setup/display"));
  r.dispatch(sak::Message("/setup/mpu9250"));
  r.dispatch(sak::Message("/mpu9250/0/delay").addInt(20));
  r.dispatch(sak::Message("/setup/accel"));
  String burned = r.serialize();
  CHECK_EQ(burned, "/setup/LCD\n/setup/display\n/setup/mpu9250 delay=20 active=1 strob=0\n/setup/accel delay=33 active=1 strob=0\n");

  i2cBus::claimed().clear();                              // "redémarrage"
  for (sak::DeviceType* ty = sak::DeviceType::head(); ty; ty = ty->next) ty->count = 0;
  FakeTransport t2; sak::Router r2(t2);
  int start = 0;
  while (start < (int)burned.length()) {
    int end = burned.indexOf('\n', start);
    CHECK(r2.restore(burned.substring(start, end)));
    start = end + 1;
  }
  CHECK_EQ(r2.serialize(), burned);
  // ancien LCD restauré sans module branché : erreur claire, rien de créé
  reset(); FakeTransport t3; sak::Router r3(t3);
  CHECK(!r3.restore("/setup/LCD"));
  CHECK(t3.last().startsWith("/error /setup/LCD : no I2C device"));
}

static void test_moving_average() {
  sak::MovingAverage<int32_t, 3> avg;
  CHECK(!avg.full() && avg.average() == 0);
  avg.add(60); avg.add(90);
  CHECK(!avg.full() && avg.size() == 2 && avg.average() == 75);
  avg.add(120);
  CHECK(avg.full() && avg.average() == 90);
  avg.add(30);                                   // 60 sort : (90 + 120 + 30) / 3
  CHECK(avg.average() == 80);
  avg.add(30); avg.add(30);
  CHECK(avg.average() == 30);
  avg.reset();
  CHECK(avg.size() == 0 && avg.average() == 0);
  sak::MovingAverage<float, 2> f;
  f.add(1.0f); f.add(2.0f);
  CHECK(f.average() == 1.5f);
}

static void test_heartbeat() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(r.dispatch(sak::Message("/setup/heartBeat")));
  CHECK_EQ(t.last(), "/error /setup/heartBeat : no I2C device at 0x57 (check wiring : SDA 21, SCL 22)");
  stub::i2cPresent[0x57] = true;
  stub::maxBeginOk = false;
  CHECK(r.dispatch(sak::Message("/setup/heartBeat")));
  CHECK_EQ(t.last(), "/error /setup/heartBeat : device at 0x57 is not a MAX3010x");
  stub::maxBeginOk = true;
  CHECK(r.dispatch(sak::Message("/setup/heartBeat")));
  CHECK_EQ(t.last(), "/heartBeat/0/status 0");        // plus de "/" final
  CHECK(stub::maxSpeed == 100000);                     // le bus reste à 100 kHz

  t.clear(); r.update();
  CHECK_EQ(t.last(), "/heartBeat/0 -1");               // pas de doigt
  // doigt posé : un battement (échantillon impair) toutes les secondes = 60 BPM
  for (int beat = 0; beat < 6; beat++) {
    stub::now += 1000;
    stub::maxSamples.push_back(80000);
    stub::maxSamples.push_back(80001);
    r.update();
    if (beat == 0) CHECK_EQ(t.last(), "/heartBeat/0 0");  // moyenne en cours
  }
  CHECK_EQ(t.last(), "/heartBeat/0 60");
  int sent = t.sent.size();
  stub::now += 50; stub::maxSamples.push_back(80000); r.update();
  CHECK((int)t.sent.size() == sent);                   // inchangé : rien d'envoyé

  // un faux battement trop rapproché (300 BPM) est ignoré
  stub::now += 200; stub::maxSamples.push_back(80001); r.update();
  stub::now += 200; r.update();
  CHECK_EQ(t.last(), "/heartBeat/0 60");

  // doigt retiré puis reposé : on repart de zéro
  stub::now += 200; stub::maxSamples.push_back(1000); r.update();
  CHECK_EQ(t.last(), "/heartBeat/0 -1");
  stub::now += 200; stub::maxSamples.push_back(80000); r.update();
  CHECK_EQ(t.last(), "/heartBeat/0 0");

  CHECK(r.dispatch(sak::Message("/setup/heartBeat")));
  CHECK_EQ(t.last(), "/error /setup/heartBeat : too many heartBeat (max 1)");
  CHECK_EQ(r.serialize(), "/setup/heartBeat delay=100 active=1 strob=0\n");
}

static void feed(int rx, const std::string& bytes) {
  for (size_t n = 0; n < bytes.size(); n++) stub::serialIn[rx].push_back(bytes[n]);
}

static void test_serial_line() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(r.dispatch(sak::Message("/setup/serial").addInt(16)));
  CHECK_EQ(t.last(), "/serial/0/status 0");
  feed(16, "$GPGGA,123\r\nhel");
  t.clear(); r.update();
  CHECK(t.sent.size() == 1);
  CHECK_EQ(t.last(), "/serial/0 $GPGGA,123");           // \r retiré
  feed(16, "lo\n");
  r.update();
  CHECK_EQ(t.last(), "/serial/0 hello");                 // ligne reçue en deux fois
  CHECK_EQ(t.sent.back().signature(), "s");

  std::string longLine(130, 'x');
  feed(16, longLine + "\n");
  t.clear(); r.update();
  CHECK(t.sent.size() == 2);                              // 128 + 2
  CHECK(t.sent[0].getString(0).length() == 128 && t.sent[1].getString(0).length() == 2);

  r.dispatch(sak::Message("/serial/0/println").addString("hi"));
  CHECK_EQ(t.last(), "/error /serial/0 : no TX pin : /setup/serial RX BAUD TX");

  CHECK(r.dispatch(sak::Message("/setup/serial").addInt(17).addInt(115200).addInt(18)));
  r.dispatch(sak::Message("/serial/1/print").addString("AT"));
  r.dispatch(sak::Message("/serial/1/println").addString("+OK"));
  CHECK(stub::serialOut[18] == "AT+OK\r\n");
  CHECK_EQ(t.last(), "/serial/1/println/status 1");

  r.dispatch(sak::Message("/serial/0/active").addInt(0));
  feed(16, "ignored\n");
  t.clear(); r.update();
  CHECK(t.sent.empty());

  CHECK(r.dispatch(sak::Message("/setup/serial").addInt(8)));     // broche de la flash
  CHECK_EQ(t.last(), "/error /setup/serial : pin 8 can't be used for serial");
  CHECK(r.dispatch(sak::Message("/setup/serial").addInt(16).addInt(9600).addInt(35)));
  CHECK_EQ(t.last(), "/error /setup/serial : pins 16, 35 can't be used for serial");
  CHECK_EQ(r.serialize(), "/setup/serial i:16 active=0\n/setup/serial i:17 i:115200 i:18 active=1\n");
}

// Trame RDM6300 / ID-12 : STX + 10 caractères + checksum (XOR des 5 octets) + fin
static std::string frame(const std::string& data, const std::string& end = "\x03") {
  int sum = 0;
  for (size_t i = 0; i < 10; i += 2) sum ^= std::stoi(data.substr(i, 2), nullptr, 16);
  char cs[3]; snprintf(cs, sizeof cs, "%02X", sum);
  return std::string("\x02") + data + cs + end;
}

static void test_rfid() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(r.dispatch(sak::Message("/setup/rfid").addInt(4)));
  CHECK_EQ(t.last(), "/rfid/0/status 0");

  feed(4, frame("0F00A3B4C1"));                          // format RDM6300 (fin ETX)
  t.clear(); r.update();
  CHECK(t.sent.size() == 1);
  CHECK_EQ(t.last(), "/rfid/0 0F00A3B4C1");
  stub::now += 100; feed(4, frame("0F00A3B4C1")); r.update();
  CHECK(t.sent.size() == 1);                              // même tag encore présent : rien
  stub::now += 400; r.update();
  CHECK(t.sent.size() == 1);                              // 400 ms < timeout
  stub::now += 101; r.update();
  CHECK_EQ(t.last(), "/rfid/0 ");                        // retiré après 500 ms sans lecture
  CHECK(t.sent.size() == 2);

  // format ID-12 : STX + données + checksum + CR LF ETX, reçu en morceaux
  std::string id12 = frame("4500B8D3A1", "\r\n\x03");
  feed(4, id12.substr(0, 5)); t.clear(); r.update();
  CHECK(t.sent.empty());                                  // trame incomplète : on n'attend pas
  feed(4, id12.substr(5)); r.update();
  CHECK_EQ(t.last(), "/rfid/0 4500B8D3A1");

  // un autre tag remplace le premier : sortie puis entrée
  stub::now += 10; feed(4, frame("1234567890")); t.clear(); r.update();
  CHECK(t.sent.size() == 2);
  CHECK_EQ(t.sent[0].toString(), "/rfid/0 ");
  CHECK_EQ(t.sent[1].toString(), "/rfid/0 1234567890");

  // checksum faux, trame trop courte, parasites : ignorés
  stub::now += 10;
  std::string bad = frame("1111111111"); bad[11] = (bad[11] == '0' ? '1' : '0');
  feed(4, bad + "\x02" "12345\x03" "\x02" "ZZZZZZZZZZZZZZZZZZZZ\x03");
  t.clear(); r.update();
  CHECK(t.sent.empty());

  // lecteur sans checksum, ancien format (LF puis 10 caractères puis CR)
  stub::now += 1000; r.update();                         // le tag précédent sort
  feed(4, "\nABCDEF1234\r");
  t.clear(); r.update();
  CHECK_EQ(t.last(), "/rfid/0 ABCDEF1234");

  r.dispatch(sak::Message("/rfid/0/timeout").addInt(2000));
  CHECK_EQ(r.serialize(), "/setup/rfid i:4 timeout=2000 active=1\n");
}

static void test_soft_serial_shared_limit() {
  reset(); FakeTransport t; sak::Router r(t);
  for (int n = 0; n < 5; n++) r.dispatch(sak::Message("/setup/rfid").addInt(12 + n));
  for (int n = 0; n < 3; n++) r.dispatch(sak::Message("/setup/serial").addInt(25 + n));
  CHECK(r.size() == 8);
  CHECK(r.dispatch(sak::Message("/setup/rfid").addInt(32)));
  CHECK_EQ(t.last(), "/error /setup/rfid : no software serial left (8/8 used)");
}

// Simule le front montant puis descendant de l'écho, comme le ferait le capteur.
static void echo(int pin, uint32_t startUs, uint32_t lengthUs) {
  stub::nowUs = startUs;
  stub::digitalLevels[pin] = HIGH; stub::isr[pin](stub::isrArg[pin]);
  stub::nowUs = startUs + lengthUs;
  stub::digitalLevels[pin] = LOW;  stub::isr[pin](stub::isrArg[pin]);
}

static void test_ultrasonic() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(r.dispatch(sak::Message("/setup/dist").addInt(5).addInt(18)));
  CHECK_EQ(t.last(), "/dist/0/status 0");
  CHECK(stub::pinModes[5] == OUTPUT && stub::pinModes[18] == INPUT);
  CHECK(stub::isr[18] != nullptr);                       // interruption sur ECHO

  stub::nowUs = 1000000;
  t.clear(); r.update();                                 // 1re impulsion
  CHECK(stub::risingEdges[5] == 1 && stub::outputLevels[5] == LOW);
  CHECK(t.sent.empty() || t.last() == "/dist/0 -1.00");  // pas encore de mesure
  echo(18, 1000100, 583);                                // 583 µs aller-retour = 10 cm
  stub::now += 30; r.update();
  CHECK(stub::risingEdges[5] == 1);                      // pas de nouvelle impulsion avant 60 ms
  CHECK(t.sent.size() <= 1);                             // mesure prête, mais envoi limité par delay
  stub::now += 70; r.update();
  CHECK_EQ(t.last(), "/dist/0 10.00");
  CHECK(stub::risingEdges[5] == 2);                      // 2e impulsion (100 ms écoulées)
  stub::now += 100; stub::nowUs += 31000; r.update();    // aucun écho en 30 ms
  CHECK_EQ(t.last(), "/dist/0 -1.00");                   // rien devant / débranché : sans bloquer

  // inactif : plus d'impulsions
  r.dispatch(sak::Message("/dist/0/active").addInt(0));
  int pulses = stub::risingEdges[5];
  stub::now += 500; stub::nowUs += 500000; r.update();
  CHECK(stub::risingEdges[5] == pulses);

  CHECK(r.dispatch(sak::Message("/setup/dist").addInt(35).addInt(18)));
  CHECK_EQ(t.last(), "/error /setup/dist : pin 35 is input only, it can't be TRIG");
  CHECK(r.dispatch(sak::Message("/setup/dist").addInt(4).addInt(4)));
  CHECK_EQ(t.last(), "/error /setup/dist : TRIG and ECHO must be different pins");
  CHECK(r.size() == 1);
  CHECK_EQ(r.serialize(), "/setup/dist i:5 i:18 delay=100 active=0 strob=0\n");
}

static void test_temp_humidity() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(r.dispatch(sak::Message("/setup/tempHumidity").addInt(15)));
  CHECK_EQ(t.last(), "/tempHumidity/0/status 0");
  CHECK(stub::dhtBegins == 1);

  // capteur absent : une seule erreur, et jamais "nan nan"
  t.clear(); r.update();
  CHECK(t.sent.size() == 1);
  CHECK_EQ(t.last(), "/error /tempHumidity/0 : no answer from the sensor (check wiring and TYPE)");
  stub::now += 2000; r.update();
  CHECK(t.sent.size() == 1);

  // le capteur répond
  stub::dhtTemperature = 21.5f; stub::dhtHumidity = 40.0f;
  stub::now += 2000; t.clear(); r.update();
  CHECK_EQ(t.last(), "/tempHumidity/0 21.50 40.00");
  CHECK_EQ(t.sent.back().signature(), "ff");
  stub::now += 500; stub::dhtTemperature = 22.0f; r.update();
  CHECK(t.sent.size() == 1);                             // délai de 2000 ms
  stub::now += 1500; r.update();
  CHECK_EQ(t.last(), "/tempHumidity/0 22.00 40.00");
  stub::now += 2000; t.clear(); r.update();
  CHECK(t.sent.empty());                                 // inchangé

  // débranché puis rebranché : une erreur, puis les valeurs reprennent
  stub::dhtTemperature = NAN;
  stub::now += 2000; r.update(); stub::now += 2000; r.update();
  CHECK(t.sent.size() == 1);
  CHECK(t.last().startsWith("/error /tempHumidity/0 : no answer"));
  stub::dhtTemperature = 23.0f;
  stub::now += 2000; r.update();
  CHECK_EQ(t.last(), "/tempHumidity/0 23.00 40.00");

  r.dispatch(sak::Message("/tempHumidity/0/active").addInt(0));
  r.dispatch(sak::Message("/tempHumidity/0/active").addInt(1));
  CHECK(stub::dhtBegins == 2);                           // réinitialisé à la réactivation

  // type
  CHECK(r.dispatch(sak::Message("/setup/tempHumidity").addInt(16).addInt(22)));
  CHECK_EQ(t.last(), "/tempHumidity/1/status 1");
  CHECK(r.dispatch(sak::Message("/setup/tempHumidity").addInt(17).addInt(33)));
  CHECK_EQ(t.last(), "/error /setup/tempHumidity : unknown TYPE 33 (11, 12, 21 or 22)");
  CHECK_EQ(r.serialize(),
    "/setup/tempHumidity i:15 delay=2000 active=1 strob=0\n/setup/tempHumidity i:16 i:22 delay=2000 active=1 strob=0\n");
}

static uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) { return Adafruit_NeoPixel::Color(r, g, b); }

static void test_strip() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(r.dispatch(sak::Message("/setup/strip").addInt(4).addInt(300)));
  CHECK_EQ(t.last(), "/strip/0/status 0");
  Adafruit_NeoPixel* leds = Adafruit_NeoPixel::last();
  CHECK(leds->numPixels() == 300 && leds->pin == 4 && leds->begun);   // 300 LED : plus de limite à 255
  r.update();
  CHECK(leds->shows == 1);                               // éteint au démarrage

  // plusieurs messages, un seul rafraîchissement
  r.dispatch(sak::Message("/strip/0/run").addInt(0).addInt(255).addInt(0).addInt(0));
  CHECK_EQ(t.last(), "/strip/0/run/status 1");
  r.dispatch(sak::Message("/strip/0/run").addInt(1).addInt(0).addInt(255).addInt(0).addInt(128));  // LUM de cette LED seulement
  r.dispatch(sak::Message("/strip/0/run").addInt(299).addInt(0).addInt(0).addInt(255));
  CHECK(leds->shows == 1);
  r.update();
  CHECK(leds->shows == 2);
  CHECK(leds->shown[0] == rgb(255, 0, 0) && leds->shown[1] == rgb(0, 128, 0) && leds->shown[299] == rgb(0, 0, 255));
  r.update();
  CHECK(leds->shows == 2);                               // rien de neuf

  r.dispatch(sak::Message("/strip/0/run").addInt(300).addInt(1).addInt(1).addInt(1));
  CHECK_EQ(t.last(), "/error /strip/0 : LED 300 out of range (0 to 299)");

  // luminosité globale, sans perte : on revient exactement aux couleurs d'origine
  r.dispatch(sak::Message("/strip/0/brightness").addInt(10));
  CHECK_EQ(t.last(), "/strip/0/brightness/status 10");
  r.update();
  CHECK(leds->shown[0] == rgb(10, 0, 0));
  r.dispatch(sak::Message("/strip/0/brightness").addInt(255));
  r.update();
  CHECK(leds->shown[0] == rgb(255, 0, 0));

  r.dispatch(sak::Message("/strip/0/fill").addInt(10).addInt(20).addInt(30));
  r.update();
  CHECK(leds->shown[0] == rgb(10, 20, 30) && leds->shown[299] == rgb(10, 20, 30));
  r.dispatch(sak::Message("/strip/0/clear"));
  r.update();
  CHECK(leds->shown[150] == 0);

  // tout le ruban d'un coup
  std::vector<uint8_t> frame(3 * 2, 0);
  frame[0] = 255; frame[4] = 200;                        // LED 0 rouge, LED 1 vert
  r.dispatch(sak::Message("/strip/0/pixels").addBlob(frame.data(), frame.size()));
  CHECK_EQ(t.last(), "/strip/0/pixels/status 2");
  r.update();
  CHECK(leds->shown[0] == rgb(255, 0, 0) && leds->shown[1] == rgb(0, 200, 0) && leds->shown[2] == 0);

  CHECK_EQ(r.serialize(), "/setup/strip i:4 i:300 brightness=255\n");

  CHECK(r.dispatch(sak::Message("/setup/strip").addInt(35).addInt(10)));
  CHECK_EQ(t.last(), "/error /setup/strip : pin 35 can't be an output");
  CHECK(r.dispatch(sak::Message("/setup/strip").addInt(5).addInt(0)));
  CHECK_EQ(t.last(), "/error /setup/strip : COUNT must be between 1 and 1024");
  stub::neoPixelMemoryOk = false;
  CHECK(r.dispatch(sak::Message("/setup/strip").addInt(5).addInt(1000)));
  CHECK_EQ(t.last(), "/error /setup/strip : not enough memory for 1000 LEDs");
}

// Mémoire persistante en RAM, pour tester les commandes système.
struct FakeSettings : sak::Settings {
  std::map<std::string, std::string> strings;
  std::map<std::string, uint32_t> uints;
  std::map<std::string, uint8_t> uchars;
  String getString(const char* k, const String& d) override { return strings.count(k) ? String(strings[k].c_str()) : d; }
  void putString(const char* k, const String& v) override { strings[k] = v.c_str(); }
  uint32_t getUInt(const char* k, uint32_t d) override { return uints.count(k) ? uints[k] : d; }
  void putUInt(const char* k, uint32_t v) override { uints[k] = v; }
  uint8_t getUChar(const char* k, uint8_t d) override { return uchars.count(k) ? uchars[k] : d; }
  void putUChar(const char* k, uint8_t v) override { uchars[k] = v; }
  void remove(const char* k) override { strings.erase(k); uints.erase(k); uchars.erase(k); }
  void clear() override { strings.clear(); uints.clear(); uchars.clear(); }
};

static void test_system_commands() {
  reset(); FakeTransport t; sak::Router r(t); FakeSettings s;
  int restarts = 0; uint32_t wait = 0;
  sak::installSystemCommands(r, s, [&restarts]() { restarts++; }, wait);
  CHECK(r.conflicts().empty());

  CHECK(r.dispatch(sak::Message("/setup/SSID").addString("Brinnig")));
  CHECK_EQ(t.last(), "/setup/SSID/status Brinnig");
  CHECK(s.strings["SSID"] == "Brinnig");
  r.dispatch(sak::Message("/setup/SSID").addString("United States Marine Raider stiletto"));
  CHECK_EQ(t.last(), "/error /setup/SSID : 1 to 32 bytes, got 36");
  CHECK(s.strings["SSID"] == "Brinnig");                 // inchangé
  r.dispatch(sak::Message("/setup/SSID").addInt(3));
  CHECK_EQ(t.last(), "/error /setup/SSID : \"s\" needed, \"i\" received");   // avant : ignoré sans rien dire

  r.dispatch(sak::Message("/setup/PWD").addString("1234"));
  CHECK_EQ(t.last(), "/error /setup/PWD : empty or 8 to 63 characters, got 4");
  r.dispatch(sak::Message("/setup/PWD").addString("secret-atelier"));
  CHECK_EQ(t.last(), "/setup/PWD/status 1");             // le mot de passe n'est pas renvoyé
  r.dispatch(sak::Message("/setup/PWD").addString(""));
  CHECK(s.strings["PWD"] == "");                         // vide : point d'accès ouvert

  r.dispatch(sak::Message("/setup/hostname").addString("knife 2"));
  CHECK(t.last().startsWith("/error /setup/hostname"));
  r.dispatch(sak::Message("/setup/hostname").addString("-knife"));
  CHECK(t.last().startsWith("/error /setup/hostname"));
  r.dispatch(sak::Message("/setup/hostname").addString("knife-2"));
  CHECK_EQ(t.last(), "/setup/hostname/status knife-2");

  r.dispatch(sak::Message("/setup/inPort").addInt(9000));
  CHECK(s.uints["inPort"] == 9000);
  r.dispatch(sak::Message("/setup/outPort").addInt(70000));
  CHECK_EQ(t.last(), "/error /setup/outPort : 1 to 65535, got 70000");

  r.dispatch(sak::Message("/setup/outIP").addInt(192).addInt(168).addInt(1).addInt(20));
  CHECK_EQ(t.last(), "/setup/outIP/status 192 168 1 20");
  CHECK(s.uints["outIP"] == 0x1401A8C0u);                // = (uint32_t)IPAddress(192, 168, 1, 20) sur ESP32
  r.dispatch(sak::Message("/setup/subnet").addInt(255).addInt(255).addInt(300).addInt(0));
  CHECK_EQ(t.last(), "/error /setup/subnet : each number 0 to 255");
  CHECK(!s.uints.count("subnet"));

  r.dispatch(sak::Message("/setup/conType").addInt(1));
  CHECK(s.uchars["conType"] == 1);                       // même type qu'avant (UChar)
  r.dispatch(sak::Message("/setup/conType").addInt(3));
  CHECK_EQ(t.last(), "/error /setup/conType : 0, 1 or 2, got 3");

  r.dispatch(sak::Message("/setup/wait").addInt(5));
  CHECK(wait == 5 && s.uints["wait"] == 5);              // immédiat

  // /burn, /clear, /reset, /restart
  stub::i2cPresent[0x27] = true;
  r.dispatch(sak::Message("/setup/potentiometer").addInt(34));
  r.dispatch(sak::Message("/burn"));
  CHECK_EQ(t.last(), "/burn/status 1");
  CHECK(s.strings["burn"] == "/setup/potentiometer i:34 delay=0 active=1 strob=0\n");
  r.dispatch(sak::Message("/clear"));
  CHECK(!s.strings.count("burn") && s.strings.count("SSID") && restarts == 1);
  r.dispatch(sak::Message("/reset"));
  CHECK(s.strings.empty() && s.uints.empty() && restarts == 2);
  r.dispatch(sak::Message("/restart"));
  CHECK(restarts == 3);

  // les composants marchent toujours, et le reste est inconnu
  CHECK(r.dispatch(sak::Message("/potentiometer/0/delay").addInt(10)));
  CHECK(!r.dispatch(sak::Message("/foo")));
  CHECK(!r.dispatch(sak::Message("/setup/foo").addInt(1)));
}

static void test_help_and_describe_commands() {
  reset(); FakeTransport t; sak::Router r(t); FakeSettings s;
  int restarts = 0; uint32_t wait = 0;
  sak::installSystemCommands(r, s, [&restarts]() { restarts++; }, wait);
  std::vector<String> system = r.helpSystem();
  CHECK_EQ(system[0], "/setup/SSID \"s\"  WiFi name (1 to 32 bytes), next startup");
  CHECK(system.back().startsWith("/describe "));
  CHECK(system.size() == 17);                            // 16 commandes + /describe

  std::vector<String> lines = r.helpModules();
  bool potentiometer = false, stepper = false;
  size_t potAt = 0, stripAt = 0;
  for (size_t n = 0; n < lines.size(); n++) {
    CHECK(lines[n].startsWith("/setup/"));               // que des composants
    if (lines[n] == "/setup/potentiometer \"i\"") { potentiometer = true; potAt = n; }
    if (lines[n] == "/setup/stepper \"ii[ii]\"") stepper = true;
    if (lines[n] == "/setup/strip \"ii\"") stripAt = n;
  }
  CHECK(potentiometer && stepper);
  CHECK(lines[0] == "/setup/potentiometer \"i\"");      // premier de Modules.h
  CHECK(potAt < stripAt);                                // dans l'ordre de Modules.h

  t.clear();
  r.dispatch(sak::Message("/describe"));
  int commands = 0;
  for (size_t n = 0; n < t.sent.size(); n++) if (t.sent[n].address == "/describe/command") commands++;
  CHECK(commands == 16);   // SSID PWD hostname inPort outPort outIP localIP gateway subnet conType wait debug burn clear reset restart

  // un composant qui porterait le nom d'un réglage est signalé au démarrage
  r.on("/setup/stepper", "", "test", [](const sak::Message&) {});
  CHECK(r.conflicts().size() == 1);
}

static void test_debug() {
  reset(); FakeTransport t; sak::Router r(t); FakeSettings s;
  uint32_t wait = 0;
  sak::installSystemCommands(r, s, []() {}, wait);
  r.dispatch(sak::Message("/setup/potentiometer").addInt(34));
  r.dispatch(sak::Message("/setup/potentiometer").addInt(35));

  // par défaut : valeurs envoyées en OSC, rien sur le port série
  t.clear(); stub::analogLevels[34] = 100; stub::now += 100; r.update();
  CHECK(!t.sent.empty());
  CHECK(t.debugged.empty());

  // un seul composant en debug
  r.dispatch(sak::Message("/potentiometer/0/debug").addInt(1));
  CHECK_EQ(t.last(), "/potentiometer/0/debug/status 1");
  t.clear(); stub::analogLevels[34] = 200; stub::analogLevels[35] = 300; stub::now += 100; r.update();
  CHECK(t.debugged.size() == 1);
  CHECK_EQ(t.debugged[0].address, "/potentiometer/0");

  // les réponses /status ne passent pas par debug (main.cpp les affiche déjà)
  t.clear(); r.dispatch(sak::Message("/potentiometer/0/delay").addInt(20));
  CHECK(t.debugged.empty());

  // /setup/debug 1 : tout le monde, y compris les composants créés ensuite
  r.dispatch(sak::Message("/setup/debug").addInt(1));
  CHECK_EQ(t.last(), "/setup/debug/status 1");
  r.dispatch(sak::Message("/setup/potentiometer").addInt(36));
  CHECK(r.at(1)->debugging() && r.at(2)->debugging());
  t.clear(); stub::analogLevels[34] = 1; stub::analogLevels[35] = 2; stub::analogLevels[36] = 3; stub::now += 100; r.update();
  CHECK(t.debugged.size() == 3);

  // /setup/debug 0 : plus personne, même celui réglé à la main
  r.dispatch(sak::Message("/setup/debug").addInt(0));
  t.clear(); stub::analogLevels[34] = 4; stub::analogLevels[35] = 5; stub::analogLevels[36] = 6; stub::now += 100; r.update();
  CHECK(t.sent.size() == 3);
  CHECK(t.debugged.empty());

  // valeur refusée
  r.dispatch(sak::Message("/setup/debug").addInt(2));
  CHECK(t.last().startsWith("/error"));

  // /burn ne sauvegarde pas le debug
  r.dispatch(sak::Message("/potentiometer/0/debug").addInt(1));
  CHECK(strstr(r.serialize().c_str(), "debug") == nullptr);
}

static void test_addresses_logged_on_creation() {
  reset(); FakeTransport t; sak::Router r(t);
  std::vector<String> logged;
  r.onAddresses([&logged](const String& line) { logged.push_back(line); });

  r.dispatch(sak::Message("/setup/potentiometer").addInt(34));
  CHECK(logged.size() == 4);
  CHECK_EQ(logged[0], "/potentiometer/0/delay \"[i]\"");
  CHECK_EQ(logged[2], "/potentiometer/0/strob \"[i]\"");
  CHECK_EQ(logged[3], "/potentiometer/0/debug \"[i]\"");     // ajouté à tous

  logged.clear();
  stub::i2cPresent[0x27] = true;
  r.dispatch(sak::Message("/setup/LCD"));
  bool clear = false, setCursor = false;
  for (size_t n = 0; n < logged.size(); n++) {
    if (logged[n] == "/LCD/0/clear \"[i]\"") clear = true;
    if (logged[n] == "/LCD/0/setCursor \"ii\"") setCursor = true;
  }
  CHECK(clear && setCursor);

  logged.clear();                                       // restauration de /burn : affiché aussi
  CHECK(r.restore("/setup/output i:2"));
  CHECK(logged.size() == 2);
  CHECK_EQ(logged[0], "/output/0/debug \"[i]\"");
  CHECK_EQ(logged[1], "/output/0/run \"i\"");

  logged.clear();                                       // échec : rien d'affiché
  r.dispatch(sak::Message("/setup/potentiometer"));
  CHECK(logged.empty());
}

static void test_describe() {
  reset(); FakeTransport t; sak::Router r(t);
  CHECK(r.dispatch(sak::Message("/describe")));
  bool found = false;
  for (size_t n = 0; n < t.sent.size(); n++) {
    if (t.sent[n].toString() == "/describe/type potentiometer i 4 ") found = true;
  }
  CHECK(found);
  int types = 0, resources = 0;
  for (size_t n = 0; n < t.sent.size(); n++) {
    if (t.sent[n].address == "/describe/type") types++;
    if (t.sent[n].address == "/describe/resource") {
      resources++;
      String line = t.sent[n].toString();
      CHECK(line == "/describe/resource PWM channel 0 8" || line == "/describe/resource software serial 0 8");
    }
  }
  // potentiometer, input, input_pullup, output, polyButton, encoder, touch,
  // PWM, servo, DCmotor, stepper, LCD, display, mpu9250, accel, heartBeat,
  // serial, rfid, dist, tempHumidity, strip, tone, display_test
  CHECK(types == 23);
  CHECK(resources == 2);                         // PWM channel, software serial : chacune une seule fois
  bool servoLine = false;
  for (size_t n = 0; n < t.sent.size(); n++) {
    if (t.sent[n].toString() == "/describe/type servo i 8 PWM channel") servoLine = true;
  }
  CHECK(servoLine);

  // les composants créés sont listés à la fin
  r.dispatch(sak::Message("/setup/potentiometer").addInt(34));
  r.dispatch(sak::Message("/setup/potentiometer").addInt(35));
  t.clear();
  r.dispatch(sak::Message("/describe"));
  CHECK_EQ(t.sent[t.sent.size() - 2].toString(), "/describe/device potentiometer 0");
  CHECK_EQ(t.last(), "/describe/device potentiometer 1");
}

/*
  Le module Chataigne (chataigne/SwissArmyKnife) doit connaître chaque
  composant du firmware et chacune de ses commandes. Ce test échoue quand
  on ajoute un composant ou une commande sans mettre le module à jour.
*/
static std::string readRepoFile(const char* relative) {
  std::string here = __FILE__;
  std::string root = here.substr(0, here.rfind("test/native/"));
  std::ifstream in((root + relative).c_str());
  std::stringstream ss; ss << in.rdbuf();
  return ss.str();
}

// Un composant de chaque type, avec des arguments valides pour les stubs.
static void createOneOfEach(sak::Router& r) {
  stub::i2cPresent[0x27] = stub::i2cPresent[0x3C] = stub::i2cPresent[0x68] = true;
  stub::i2cPresent[0x4C] = stub::i2cPresent[0x57] = true;
  r.dispatch(sak::Message("/setup/potentiometer").addInt(34));
  r.dispatch(sak::Message("/setup/input").addInt(4));
  r.dispatch(sak::Message("/setup/input_pullup").addInt(5));
  r.dispatch(sak::Message("/setup/output").addInt(2));
  r.dispatch(sak::Message("/setup/polyButton"));
  r.dispatch(sak::Message("/setup/encoder").addInt(18).addInt(19));
  r.dispatch(sak::Message("/setup/touch").addInt(27));
  r.dispatch(sak::Message("/setup/dist").addInt(12).addInt(13));
  r.dispatch(sak::Message("/setup/tempHumidity").addInt(14));
  r.dispatch(sak::Message("/setup/rfid").addInt(16));
  r.dispatch(sak::Message("/setup/serial").addInt(17));
  r.dispatch(sak::Message("/setup/PWM").addInt(21));
  r.dispatch(sak::Message("/setup/servo").addInt(22));
  r.dispatch(sak::Message("/setup/DCmotor").addInt(23).addInt(25).addInt(26));
  r.dispatch(sak::Message("/setup/tone").addInt(32));
  r.dispatch(sak::Message("/setup/stepper").addInt(10).addInt(11));
  r.dispatch(sak::Message("/setup/strip").addInt(15).addInt(10));
  r.dispatch(sak::Message("/setup/LCD"));
  r.dispatch(sak::Message("/setup/display"));
  r.dispatch(sak::Message("/setup/mpu9250"));
  r.dispatch(sak::Message("/setup/accel"));
  r.dispatch(sak::Message("/setup/heartBeat"));
}

static void test_chataigne_module() {
  reset(); FakeTransport t; sak::Router r(t);
  std::string js = readRepoFile("chataigne/SwissArmyKnife/SwissArmyKnife.js");
  std::string json = readRepoFile("chataigne/SwissArmyKnife/module.json");
  CHECK(js.size() > 0 && json.size() > 0);
  size_t begin = js.find("// TYPES-BEGIN"), end = js.find("// TYPES-END");
  CHECK(begin != std::string::npos && end != std::string::npos);
  std::string table = js.substr(begin, end - begin);

  createOneOfEach(r);
  int types = 0;
  for (sak::DeviceType* type = sak::DeviceType::head(); type; type = type->next) {
    std::string name = type->name;
    if (name == "display_test") continue;                    // type de ce fichier de test
    types++;
    sak::Device* device = r.find(type, 0);
    if (!device) { printf("  FAIL no %s created by createOneOfEach()\n", name.c_str()); failures++; continue; }

    // Une entrée dans TYPES (jusqu'à l'entrée suivante)
    size_t at = table.find("{ type: \"" + name + "\"");
    if (at == std::string::npos) { printf("  FAIL Chataigne : \"%s\" missing from TYPES\n", name.c_str()); failures++; continue; }
    size_t next = table.find("\n  { type: ", at + 1);
    std::string block = table.substr(at, next == std::string::npos ? std::string::npos : next - at);
    bool sensor = block.find("sensor: true") != std::string::npos;

    // Chaque paramètre et chaque commande
    std::vector<std::string> names;
    for (size_t n = 0; n < device->params().size(); n++) names.push_back(device->params()[n].name.c_str());
    for (size_t n = 0; n < device->commands().size(); n++) names.push_back(device->commands()[n].name.c_str());
    for (size_t n = 0; n < names.size(); n++) {
      const std::string& c = names[n];
      if (c == "debug") continue;                              // ajouté à tous par le module
      if (sensor && (c == "delay" || c == "active" || c == "strob")) continue;
      if (block.find("\"" + c + "\"") == std::string::npos) {
        printf("  FAIL Chataigne : %s/%s missing from TYPES (controls, or skip)\n", name.c_str(), c.c_str());
        failures++;
      }
      checks++;
    }
    // Une commande de setup, et le type dans la liste « Add Component »
    CHECK(js.find("\"/setup/" + name + "\"") != std::string::npos);
    CHECK(json.find("\"" + name + "\"") != std::string::npos);
  }
  CHECK(types == 22);
}

int main() {
  test_split_path();
  test_setup_and_status();
  test_unknown_types_are_left_to_legacy();
  test_errors_instead_of_throw();
  test_sensor_change_delay_active_strob();
  test_inputs_and_last();
  test_output();
  test_overloaded_commands();
  test_burn_roundtrip();
  test_poly_button();
  test_persisted_commands_roundtrip();
  test_encoder();
  test_touch();
  test_pwm_servo_dcmotor();
  test_dc_motor_two_pins();
  test_dc_motor_frequency();
  test_tone();
  test_shared_resource_limit();
  test_setup_failure();
  test_pwm_burn_roundtrip();
  test_optional_arguments();
  test_stepper_setup();
  test_stepper_2pin();
  test_stepper_4pin();
  test_stepper_burn_roundtrip();
  test_blob();
  test_i2c_bus();
  test_lcd();
  test_lcd_defaults();
  test_oled();
  test_mpu9250();
  test_accelerometer();
  test_i2c_burn_roundtrip();
  test_moving_average();
  test_heartbeat();
  test_serial_line();
  test_rfid();
  test_soft_serial_shared_limit();
  test_ultrasonic();
  test_temp_humidity();
  test_strip();
  test_system_commands();
  test_help_and_describe_commands();
  test_debug();
  test_addresses_logged_on_creation();
  test_describe();
  test_chataigne_module();
  printf("%d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
