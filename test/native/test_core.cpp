// Tests du noyau, compilés sur ordinateur (sans ESP32) :
//   ./test/native/run.sh
#include <cstdio>
#include <vector>
#include "Arduino.h"
#include "core/Core.h"
#include "modules/Modules.h"

namespace stub {
  uint32_t now = 0;
  int pinModes[64];
  int digitalLevels[64];
  int outputLevels[64];
  int risingEdges[64];
  uint16_t analogLevels[64];
  uint16_t touchLevels[64];
}

/* ---- mini framework ---- */
static int failures = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
  printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { checks++; String _a = (a), _b = (b); if (_a != _b) { failures++; \
  printf("  FAIL %s:%d  %s\n     got      \"%s\"\n     expected \"%s\"\n", __FILE__, __LINE__, #a, _a.c_str(), _b.c_str()); } } while (0)

struct FakeTransport : sak::Transport {
  std::vector<sak::Message> sent;
  void send(const sak::Message& m) override { sent.push_back(m); }
  String last() { return sent.empty() ? String("<rien>") : sent.back().toString(); }
  void clear() { sent.clear(); }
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
  CHECK(!r.dispatch(sak::Message("/setup/LCD")));
  CHECK(!r.dispatch(sak::Message("/LCD/0/clear")));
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
  CHECK_EQ(burned, "/setup/PWM i:2\n/setup/servo i:13\n/setup/DCmotor i:25 i:26 i:27\n");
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
      CHECK_EQ(t.sent[n].toString(), "/describe/resource PWM channel 0 8");
    }
  }
  // potentiometer, input, input_pullup, output, polyButton, encoder, touch,
  // PWM, servo, DCmotor, stepper, display_test
  CHECK(types == 12);
  CHECK(resources == 1);                         // partagée par 3 types : listée une seule fois
  bool servoLine = false;
  for (size_t n = 0; n < t.sent.size(); n++) {
    if (t.sent[n].toString() == "/describe/type servo i 8 PWM channel") servoLine = true;
  }
  CHECK(servoLine);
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
  test_shared_resource_limit();
  test_setup_failure();
  test_pwm_burn_roundtrip();
  test_optional_arguments();
  test_stepper_setup();
  test_stepper_2pin();
  test_stepper_4pin();
  test_stepper_burn_roundtrip();
  test_describe();
  printf("%d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
