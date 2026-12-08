# Ajouter un composant

Depuis le nouveau noyau (`src/core`), ajouter un composant demande **un fichier et une ligne**. On ne touche ni à `main.cpp`, ni à `/burn`.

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

## 2. L'ajouter à `src/modules/Modules.h`

```cpp
#include "LightSensor.h"
```

C'est tout. Au démarrage, `/setup/light` existe, `/describe` le liste, et `/burn` sait le sauvegarder.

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

## Tester sans ESP32

```sh
./test/native/run.sh
```

Les tests compilent `src/core` et `src/modules` sur ordinateur, avec un faux Arduino (`test/native/stubs/Arduino.h`). Pour tester un nouveau composant, ajoutez une fonction `test_...()` dans `test/native/test_core.cpp`. Si le composant utilise une fonction Arduino absente du stub, ajoutez-la au stub.

## Règles à respecter

- N'inclure `Modules.h` que depuis `main.cpp`, car chaque inclusion enregistre les types.
- Rester en C++11 : c'est le standard du core Arduino-ESP32 2.x.
- Ne pas faire de `throw` dans un constructeur. Si le matériel ne répond pas, envoyez un message (`send(sak::Message("/error").addString("..."))`) et laissez le composant inactif.
