# Ajouter un composant

Depuis le nouveau noyau (`src/core`), ajouter un composant au firmware demande **un fichier et une ligne**. On ne touche ni à `main.cpp`, ni à `/burn`. Il reste ensuite à le déclarer au module Chataigne (étape 3), ce que les tests vérifient.

## 1. Créer `src/modules/MonComposant.h`

### Un capteur (valeur lue en continu)

On hérite de `sak::Sensor<T>` et on écrit seulement `read()`. Les paramètres `delay`, `active` et `strob`, l'envoi sur changement et l'adresse `/<nom>/<n>` sont fournis par la classe de base.

```cpp
#ifndef SAK_MODULE_LIGHT_SENSOR_H
#define SAK_MODULE_LIGHT_SENSOR_H

#include "../core/Core.h"

class LightSensor : public sak::Sensor<uint16_t> {
    uint8_t pin;
  public :
    explicit LightSensor(const sak::Message& setup)   // arguments de /setup/light
      : Sensor(20), pin(setup.getInt(0)) {}            // 20 ms entre deux lectures par défaut

    uint16_t read() override { return analogRead(pin); }
};
SAK_REGISTER_DEVICE(LightSensor, "light", "i", 4)
//                  classe       nom OSC  args  maximum

#endif
```

`T` peut être `bool`, `uint16_t`, `int32_t`, `float` ou `String`. Pour envoyer plusieurs valeurs (ex. température + humidité), on surcharge `publish()` :

```cpp
void publish(const Data& v) override {
  send(sak::Message(path()).addFloat(v.temperature).addFloat(v.humidity));
}
```

### Un actionneur (piloté par l'ordinateur)

On hérite de `sak::Device` et on déclare ses commandes dans le constructeur :

```cpp
class Buzzer : public sak::Device {
    uint8_t pin;
  public :
    explicit Buzzer(const sak::Message& setup) : pin(setup.getInt(0)) {
      addCommand("tone", "ii", [this](const sak::Message& m) {   // /buzzer/N/tone [freq, ms]
        tone(pin, m.getInt(0), m.getInt(1));
        reply("tone", m.getInt(0));                                // -> /buzzer/N/tone/status freq
      });
      addCommand("stop", "", [this](const sak::Message&) { noTone(pin); reply("stop", 1); });
    }
};
SAK_REGISTER_DEVICE(Buzzer, "buzzer", "i", 4)
```

Plusieurs commandes peuvent porter le même nom avec des signatures différentes (`clear ""` et `clear "i"`). Le routeur choisit celle qui correspond.

### Signaler une erreur

Dans un composant, `error("...")` envoie `/error "/<nom>/<n> : ..."`. On l'utilise à la place d'un `throw`, qui redémarrerait l'ESP :

```cpp
if (pinCursor == MAX_PIN) { error("too many pins (max 16)"); return; }
```

### Une commande dont l'effet doit survivre au redémarrage

Certaines commandes configurent le composant. C'est le cas de `/polyButton/N/add PIN`, qui ajoute une broche. Il faut passer `true` en dernier argument de `addCommand` : chaque appel **réussi** est alors sauvegardé par `/burn`, puis rejoué dans le même ordre au démarrage. Un appel qui a déclenché `error()` n'est pas sauvegardé.

```cpp
addCommand("add", "i", [this](const sak::Message& m) { ... }, true);
```

On ne l'utilise pas pour les actions ponctuelles (`/output/N/run`, `/LCD/N/print`…), qu'on ne veut pas rejouer au démarrage.

### Un réglage qui doit survivre au redémarrage

Toute variable déclarée avec `addParam()` est réglable en OSC et **sauvegardée automatiquement par `/burn`** :

```cpp
uint32_t threshold = 500;
// dans le constructeur :
addParam("threshold", threshold);   // /light/N/threshold [i]  et  /light/N/threshold (lecture)
```

### Arguments optionnels

Dans une signature, un groupe entre crochets est **optionnel** :

```cpp
SAK_REGISTER_DEVICE(Stepper, "stepper", "ii[ii]", 8)
```

| Signature | Accepte |
|---|---|
| `ii[ii]` | 2 ou 4 entiers (pas 3 : un groupe est tout ou rien) |
| `i[i][i]` | 1, 2 ou 3 entiers (un groupe n'est possible que si le précédent est là) |
| `[i]` | rien, ou 1 entier |

Les groupes ne peuvent être qu'à la fin de la signature. Le constructeur sait ce qu'il a reçu grâce à `setup.size()`, et les commandes grâce à `m.size()` :

```cpp
explicit Stepper(const sak::Message& setup) : fourWires(setup.size() == 4) { ... }
```

### Un composant qui agit dans le temps (moteur, animation…)

On ne fait jamais `delay()` dans un composant : pendant l'attente, l'ESP ne lit plus l'OSC ni les autres capteurs. On fait plutôt **un petit morceau du travail** à chaque `update()`, quand le moment est venu :

```cpp
void update() override {
  if (remaining == 0) return;
  if (millis() - lastStepAt < stepInterval) return;
  lastStepAt = millis();
  step();
  if (--remaining == 0) reply("dist", 0);   // prévenir l'ordinateur que c'est fini
}
```

### Quand la création peut échouer

Une broche peut être incompatible : par exemple, GPIO 34 à 39 ne peuvent pas faire de PWM. Dans ce cas, le constructeur appelle `fail("...")` et s'arrête. Le routeur détruit alors le composant et renvoie `/error "/setup/<nom> : ..."`. Le composant ne consomme ni numéro ni ressource.

```cpp
uint8_t ch = pwmShared::driver().attach(pin);
if (!pwmShared::attached(ch)) { fail("pin " + String(pin) + " can't output PWM"); return; }
```

On n'utilise pas `error()` dans un constructeur, puisque le composant n'a pas encore d'adresse. On n'utilise jamais `throw` non plus, car l'ESP redémarrerait.

### Partager une ressource matérielle entre plusieurs types

Certains composants de types différents se disputent la même ressource limitée. C'est le cas de PWM, servo et DCmotor, qui partagent 8 paires de canaux PWM. On déclare alors la ressource une seule fois, dans un header commun (voir `modules/PwmChannels.h`) :

```cpp
inline sak::Resource& channels() {
  static sak::Resource r("PWM channel", 8);   // static local : existe avant setup()
  return r;
}
```

Puis on l'attache à chaque type avec `SAK_REGISTER_DEVICE_USING` :

```cpp
SAK_REGISTER_DEVICE_USING(ServoMotor, "servo", "i", 8, pwmShared::channels())
```

Le routeur vérifie la place **avant** de construire le composant. Chaque type garde sa propre numérotation (`/PWM/0`, `/servo/0`…), et `/describe` indique l'occupation de la ressource : `/describe/resource "PWM channel" 3 8`.

### Un composant I2C

Tous les composants I2C partagent le bus de `modules/I2CBus.h`. On réserve son adresse avec un `i2cBus::Address` placé en membre :

```cpp
class MonCapteur : public sak::Sensor<float> {
    i2cBus::Address address;
  public :
    explicit MonCapteur(const sak::Message& setup) : Sensor(50) {
      String err = address.claim(setup.size() > 0 ? setup.getInt(0) : 0x40);
      if (err.length()) { fail(err); return; }   // adresse invalide, déjà prise, ou rien ne répond
      // ... initialiser le capteur à address.get()
    }
};
SAK_REGISTER_DEVICE(MonCapteur, "monCapteur", "[i]", 2)
```

Le bus est démarré une seule fois, par `i2cBus::wire()`. Si le composant échoue après la réservation, son adresse est libérée automatiquement.

### Un capteur qui renvoie plusieurs valeurs

On regroupe les valeurs dans une `struct` qui sait se comparer (`operator==`), et on surcharge `publish()` pour choisir les messages envoyés. Voir `MPU9250.h` (3 messages) ou `Accelerometer.h` (1 message, 3 valeurs). Pour réinitialiser le capteur quand on le réactive, on surcharge `onActiveChanged(bool)`.

### Mesurer un temps sans attendre (interruption)

Pour mesurer la durée d'une impulsion (capteur à ultrasons…), on n'utilise pas `pulseIn()`, qui bloque l'ESP pendant la mesure. On attache plutôt une interruption à la broche, qui note l'heure des fronts. `update()` lit le résultat quand il est prêt. Pour une impulsion simple, `drivers/EchoTimer.h` fait tout le travail (voir `UltraSonic.h`) :

```cpp
EchoTimer echoTimer;                 // membre du composant
echoTimer.attach(echoPin);           // dans le constructeur
...
if (echoTimer.ready()) duree = echoTimer.durationUs();   // dans update()
```

⚠ **Une fonction d'interruption (`IRAM_ATTR`) doit être définie dans un `.cpp`**, jamais dans un header de `modules/`. Définie dans un header, elle devient `inline`, et l'édition de liens échoue avec `dangerous relocation: l32r: literal placed after use`. On la met donc dans `src/drivers/` (un `.h` qui déclare, un `.cpp` qui définit). Voir `EchoTimer.cpp`, et pensez à ajouter le `.cpp` à `test/native/run.sh`.

Une interruption doit rester très courte : noter une heure ou lever un drapeau, puis laisser `update()` faire les calculs et les envois OSC.

### Lisser une valeur

`sak::MovingAverage<T, N>` (dans `core/`) fait la moyenne des N dernières valeurs, sans boucle : la somme est tenue à jour à chaque ajout. Voir `HeartBeat.h`.

```cpp
sak::MovingAverage<int32_t, 5> beats;
beats.add(bpm);
if (beats.full()) return beats.average();
```

### Recevoir un blob

Une commande de signature `"b"` reçoit un blob OSC (des octets bruts). On le lit avec `m.getBlob(0)`, qui renvoie un `std::vector<uint8_t>`. Voir `OLED.h`.

## 2. L'ajouter à `src/modules/Modules.h`

```cpp
#include "LightSensor.h"
```

Au démarrage, `/setup/light` existe, `/describe` le liste, et `/burn` sait le sauvegarder.

## 3. Le déclarer au module Chataigne

Le module [chataigne/SwissArmyKnife](../chataigne/SwissArmyKnife/README.md) ne lit pas le firmware : il faut lui présenter le composant. `./test/native/run.sh` échoue tant que ce n'est pas fait, avec un message qui dit ce qui manque.

1. Dans `SwissArmyKnife.js`, ajouter une entrée à la table `TYPES`. Elle doit nommer chaque paramètre et chaque commande du composant, soit comme contrôle du panneau, soit dans `skip`. `delay`, `active` et `strob` sont couverts par `sensor: true`, et `debug` est ajouté d'office.
   ```js
   { type: "light", label: "Light", sensor: true,
     values: [["Value", "int"]],
     controls: [
       { n: "Threshold", k: "param", a: "threshold", min: 0, max: 4095 }
     ] },
   ```
2. Toujours dans le script, ajouter la fonction de setup :
   ```js
   function setupLight(pin) { local.send("/setup/light", I(pin)); }
   ```
3. Dans `module.json`, ajouter la commande `"Setup Light"` (menu `Setup`, callback `setupLight`) et le type à la liste `Add Component > Type`.

Les types de contrôle (`param`, `bool`, `trigger`…) sont expliqués en tête du script.

## Ce que le noyau fait pour vous

| Message reçu | Réponse |
|---|---|
| `/setup/light 34` | `/light/0/status 0` |
| `/setup/light` (argument manquant) | `/error "/setup/light : "i" needed, "" received"` |
| 5e `/setup/light` (max 4) | `/error "/setup/light : too many light (max 4)"` |
| `/light/0/delay 50` | `/light/0/delay/status 50` |
| `/light/0/delay` | `/light/0/delay/status 50` (lecture seule) |
| `/light/last/active 0` | idem sur le dernier `light` créé |
| `/light/7/delay 50` | `/error "... no light #7 ..."` |
| `/describe` | `/describe/type light i 4` (un message par type) |
| `/light/0/debug 1` | `/light/0/debug/status 1`, puis chaque valeur envoyée avec `send()` s'affiche aussi sur le port série |
| `/setup/debug 1` | idem pour tous les composants |

Le paramètre `debug` existe d'office sur chaque composant et n'est pas sauvegardé par `/burn`. Les réponses de `reply()` et les erreurs s'affichent toujours sur le port série. Il n'y a donc jamais besoin d'écrire `Serial.print` dans un composant.

## Ajouter une commande système

Un réglage de la carte (pas un composant) se déclare dans `src/system/SystemCommands.h`, avec une adresse fixe :

```cpp
r->on("/setup/wait", "i", "pause in ms at each loop (0 to 1000), immediate", [r, s, ok, w](const Message& m) {
  int32_t v = m.getInt(0);
  if (v < 0 || v > 1000) { r->error("/setup/wait : 0 to 1000, got " + String((int)v)); return; }
  *w = v;
  s->putUInt("wait", v);          // mémoire persistante (Settings)
  ok("/setup/wait", m);           // -> /setup/wait/status 5
});
```

Le texte d'aide apparaît au démarrage sur le port série et dans `/describe`. Les commandes système sont cherchées avant les composants. Si un composant porte le nom d'un réglage (`/setup/SSID`…), le conflit est signalé au démarrage.

## Tester sans ESP32

```sh
./test/native/run.sh
```

Les tests compilent `src/core` et `src/modules` sur ordinateur, avec un faux Arduino (`test/native/stubs/Arduino.h`). Pour tester un nouveau composant, ajoutez une fonction `test_...()` dans `test/native/test_core.cpp`. Si le composant utilise une fonction Arduino absente du stub, ajoutez-la au stub.

## Règles à respecter

- N'inclure `Modules.h` que depuis `main.cpp`, car chaque inclusion enregistre les types.
- Rester en C++11 : c'est le standard du core Arduino-ESP32 2.x.
- Ne pas faire de `throw` dans un constructeur. Si le matériel ne répond pas, envoyez un message (`send(sak::Message("/error").addString("..."))`) et laissez le composant inactif.
