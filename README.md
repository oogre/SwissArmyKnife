# SwissArmyKnife

🇫🇷 Français · [🇬🇧 English](README.en.md)

SwissArmyKnife est un firmware pour ESP32 : une boîte à outils pensée pour les étudiant·es en arts numériques de l'ESA Saint-Luc Bruxelles. Il permet de relier des capteurs et des actionneurs à un ordinateur (Godot, Chataigne…) **sans écrire de code C/C++** : tout se pilote en messages OSC.

Le principe : on envoie à la carte `/setup/<composant>` avec les broches utilisées, elle répond avec le numéro du composant créé, puis elle envoie ses valeurs (capteurs) ou obéit aux commandes (actionneurs).

```
-> /setup/potentiometer 34           crée un potentiomètre sur la broche 34
<- /potentiometer/0/status 0         la carte confirme : c'est le potentiomètre n°0
<- /potentiometer/0 2048             puis envoie sa valeur à chaque changement
```

## Sommaire

- [Installation](#installation)
- [Réseau](#réseau)
- [Fonctionnement général](#fonctionnement-général)
- [Composants](#composants)
- [Chataigne](#chataigne)
- [Développer](#développer)

## Installation

Le firmware s'installe avec **PlatformIO** (extension VS Code ou ligne de commande). Les bibliothèques nécessaires sont listées dans `platformio.ini` et installées automatiquement à la première compilation.

1. Cloner ce dépôt.
2. Ouvrir le dossier avec PlatformIO.
3. Brancher l'ESP32 et lancer **Upload** (ou `pio run -e esp32dev -t upload`).

Pour vérifier le noyau sans carte : `./test/native/run.sh`.

### Flasher une série de cartes avec un nom unique

`scripts/upload.mjs` (nécessite [zx](https://github.com/google/zx) : `npm i -g zx`) flashe la carte branchée avec le premier nom de `scripts/device_names.txt`. Ce nom devient le nom du point d'accès WiFi, et sa version simplifiée le nom réseau (« Téngkōng » → `tengkong.local`).

```sh
./scripts/upload.mjs                    # depuis n'importe quel dossier
./scripts/upload.mjs --port /dev/cu.usbserial-0001
./scripts/upload.mjs --erase            # efface aussi les réglages gardés en mémoire
./scripts/upload.mjs --name Brinnig     # reflashe une carte sous ce nom, sans toucher à la liste
```

Le nom n'est retiré de la liste que si l'upload réussit. Il est alors noté dans `scripts/flashed.csv`, avec l'adresse MAC de la carte. Avec `--name`, ni la liste ni `flashed.csv` ne sont modifiés : c'est l'option à utiliser pendant le développement. Sans le script, la carte s'appelle `SwissArmyKnife` (`knife.local`).

## Réseau

### Réglages par défaut

| Réglage | Valeur |
|---|---|
| Type de connexion | point d'accès (0) |
| Nom du WiFi (SSID) | le nom donné par `upload.mjs`, sinon `SwissArmyKnife` |
| Mot de passe | aucun |
| Nom réseau (hostname) | le nom simplifié donné par `upload.mjs`, sinon `knife` |
| IP de la carte | 192.168.4.1 |
| Port OSC d'entrée | 8888 |
| IP de sortie OSC | 192.168.4.255 (tout le réseau) |
| Port OSC de sortie | 9999 |

### Modifier les réglages

Les réglages sont gardés dans la mémoire de la carte : ils persistent après un redémarrage et s'appliquent **au prochain démarrage** (`/restart`). Chaque valeur est vérifiée : une valeur acceptée est confirmée par `<adresse>/status`, une valeur refusée renvoie `/error`.

Pour revenir aux réglages par défaut : relier la broche 4 au GND pendant l'allumage, ou envoyer `/reset`.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/SSID` | Texte | nom du WiFi, 1 à 32 octets |
| -> | `/setup/PWD` | Texte | mot de passe : vide (WiFi ouvert) ou 8 à 63 caractères |
| -> | `/setup/hostname` | Texte | nom réseau : lettres, chiffres et `-` |
| -> | `/setup/inPort` | Entier | port d'entrée, 1 à 65535 |
| -> | `/setup/outPort` | Entier | port de sortie, 1 à 65535 |
| -> | `/setup/outIP` | Entier ×4 | IP de sortie (ex. `192 168 4 255`) |
| -> | `/setup/localIP` | Entier ×4 | IP de la carte |
| -> | `/setup/gateway` | Entier ×4 | IP de la passerelle |
| -> | `/setup/subnet` | Entier ×4 | masque de sous-réseau (défaut `255 255 0 0`) |
| -> | `/setup/conType` | Entier | 0 : point d'accès, 1 : WiFi existant, 2 : USB série |
| <- | `/setup/<réglage>/status` | la valeur acceptée | confirmation (pour le mot de passe : `1`, il n'est jamais renvoyé) |
| -> | `/setup/wait` | Entier | pause de 0 à 1000 ms à chaque tour de boucle (immédiat) |
| -> | `/setup/debug` | Entier | 1 : affiche sur le moniteur série les valeurs envoyées par **tous** les composants, y compris ceux créés ensuite ; 0 : n'en affiche plus aucune (immédiat, non sauvegardé) |
| -> | `/restart` | | redémarre la carte (applique les réglages réseau) |
| -> | `/reset` | | efface **tous** les réglages (réseau et composants sauvegardés) et redémarre |

## Fonctionnement général

### Messages communs

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `*` | | chaque message reçu fait clignoter la LED de la carte |
| -> | `/describe` | | demande la liste de tout ce que la carte comprend |
| <- | `/describe/command` | adresse, arguments, aide | une commande système (réglages, `/burn`…) |
| <- | `/describe/type` | nom, arguments, maximum, ressource | un type de composant (ressource vide s'il n'en partage aucune) |
| <- | `/describe/resource` | nom, utilisé, capacité | une ressource matérielle partagée (ex. `"PWM channel" 3 8`) |
| <- | `/describe/device` | type, numéro | un composant déjà créé (ex. `potentiometer 0`), y compris ceux restaurés par `/burn` |
| <- | `/error` | Texte | erreur lisible : mauvais arguments, adresse inconnue, trop de composants, module absent… |
| -> | `/burn` | | sauvegarde les composants créés : ils seront recréés au démarrage |
| <- | `/burn/status` | Entier | nombre de composants sauvegardés |
| -> | `/clear` | | efface la sauvegarde des composants et redémarre |

`/burn` ne sauvegarde que les composants et leurs paramètres : les réglages réseau ont leur propre mémoire.

Au démarrage, le moniteur série (115200 bauds) affiche la liste complète des adresses comprises (la même information que `/describe`), puis, à chaque création d'un composant, les adresses qu'il écoute.

### Adresses d'un composant

Chaque composant créé reçoit un numéro par type, à partir de 0 : le premier potentiomètre est `/potentiometer/0`, le suivant `/potentiometer/1`.

- `/<type>/<n>/<commande>` : commande ou réglage du composant n°n.
- `/<type>/last/<commande>` : idem, sur le **dernier** composant créé de ce type. Pratique juste après un `/setup`.
- Chaque commande acceptée est confirmée par `/<type>/<n>/<commande>/status` (le plus souvent avec la valeur appliquée).
- Un **paramètre** (`delay`, `active`, `strob`, `brightness`, `speed`, `timeout`) envoyé **sans argument** renvoie sa valeur actuelle : `/potentiometer/0/delay` répond `/potentiometer/0/delay/status 20`. Les paramètres sont sauvegardés par `/burn`, sauf `debug`.
- `/<type>/<n>/debug 1|0` (tous les composants) : affiche ou non sur le moniteur série les valeurs que ce composant envoie. Par défaut, le moniteur n'affiche que les réponses `/status` et les erreurs. `/setup/debug` règle tous les composants d'un coup ; `/<type>/<n>/debug` les règle ensuite un par un.

### Paramètres communs des capteurs

Tous les capteurs (input, input_pullup, polyButton, potentiometer, encoder, touch, dist, tempHumidity, heartBeat, mpu9250, accel) ont ces trois paramètres :

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/<type>/<n>/delay` | Entier | temps minimum entre deux envois, en ms (défaut : voir chaque capteur) |
| -> | `/<type>/<n>/active` | Entier | 0 : le capteur est arrêté, 1 : il fonctionne |
| -> | `/<type>/<n>/strob` | Entier | 0 : envoi seulement quand la valeur change (défaut), 1 : envoi continu |

Dans les tableaux ci-dessous, « (ID) » est le numéro du composant.

## Composants

Broches utilisables en sortie : 4, 5, 12, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33. Les broches 34 à 39 ne fonctionnent qu'en entrée. Les broches 21 et 22 sont celles du bus I2C.

### Boutons : input et input_pullup

`input` lit une broche telle quelle. `input_pullup` active la résistance interne de la carte : on branche simplement le bouton entre la broche et le GND, et la valeur vaut 1 quand le bouton est appuyé. (ID) de 0 à 16. `delay` par défaut : 100 ms.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/input` | broche | bouton lu tel quel |
| -> | `/setup/input_pullup` | broche | bouton entre la broche et le GND |
| <- | `/input/(ID)/status` | Entier | confirme le numéro du bouton (idem pour `input_pullup`) |
| <- | `/input/(ID)` | Entier | 0 ou 1, à chaque changement |

### PolyButton

Plusieurs boutons lus comme une seule valeur : chaque broche ajoutée est lue tour à tour, les autres étant mises à la masse. (ID) de 0 à 1. `delay` par défaut : 100 ms.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/polyButton` | | crée le polyButton (sans broche) |
| <- | `/polyButton/(ID)/status` | Entier | confirme le numéro |
| -> | `/polyButton/(ID)/add` | broche | ajoute une broche (16 au plus), sauvegardé par `/burn` |
| <- | `/polyButton/(ID)/add/status` | Entier | confirme la broche ajoutée |
| <- | `/polyButton/(ID)` | Texte | un caractère par broche, dans l'ordre des `add` : 0 connecté, 1 non connecté |

### Potentiomètre

Entrée analogique, sur les broches 32, 33, 34, 35, 36 et 39. (ID) de 0 à 3. `delay` par défaut : 0.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/potentiometer` | broche | crée le potentiomètre |
| <- | `/potentiometer/(ID)/status` | Entier | confirme le numéro |
| <- | `/potentiometer/(ID)` | Entier | 0 à 4095, à chaque changement |

### Encodeur rotatif

Le comptage est fait par le matériel : aucun cran n'est perdu, même avec un `delay` élevé. (ID) de 0 à 7. `delay` par défaut : 0.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/encoder` | broche DT, broche CLK | crée l'encodeur |
| <- | `/encoder/(ID)/status` | Entier | confirme le numéro |
| <- | `/encoder/(ID)` | Entier | position en crans (peut être négative), à chaque changement |
| -> | `/encoder/(ID)/reset` | | remet la position à 0 |

### Touch (capteur capacitif)

Broches 4, 12, 13, 14, 15, 27, 32 et 33. La valeur baisse quand on touche. (ID) de 0 à 7. `delay` par défaut : 100 ms (la valeur bouge en permanence : un `delay` trop court inonderait le réseau).

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/touch` | broche | crée le capteur |
| <- | `/touch/(ID)/status` | Entier | confirme le numéro |
| <- | `/touch/(ID)` | Entier | valeur du capteur, à chaque changement |

### Distance (ultrasons)

Capteur HC-SR04 ou compatible. La mesure ne bloque jamais la carte, une mesure toutes les 60 ms au plus. (ID) de 0 à 7. `delay` par défaut : 100 ms.

> ⚠ Le HC-SR04 est en 5 V : sa broche ECHO renvoie 5 V. Mettre un pont diviseur (ex. 1 kΩ / 2 kΩ) sur ECHO, ou utiliser un module 3,3 V. Deux capteurs tournés vers la même zone peuvent capter l'écho l'un de l'autre.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/dist` | broche TRIG, broche ECHO | crée le capteur (ECHO peut être sur 34 à 39) |
| <- | `/dist/(ID)/status` | Entier | confirme le numéro |
| <- | `/dist/(ID)` | Flottant | distance en cm, -1 si rien n'est détecté (pas d'écho, hors de portée, capteur débranché) |

### Température et humidité

Capteurs DHT11 (par défaut), DHT12, DHT21/AM2301 et DHT22. (ID) de 0 à 3. `delay` par défaut : 2000 ms (le capteur ne mesure pas plus vite). Si le capteur ne répond pas (débranché, mauvais type), la carte envoie un seul `/error`, puis plus rien jusqu'à ce qu'il réponde de nouveau.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/tempHumidity` | broche [type] | type : 11 (défaut), 12, 21 ou 22 |
| <- | `/tempHumidity/(ID)/status` | Entier | confirme le numéro |
| <- | `/tempHumidity/(ID)` | Flottant, Flottant | température en °C, humidité en %, quand une valeur change |

### RFID

Lecteur 125 kHz série (RDM6300, ID-12LA, ID-20LA…) : seule sa sortie TX est reliée à la carte. Le checksum est vérifié quand le lecteur l'envoie, une trame fausse est ignorée. RFID et Serial se partagent 8 ports série logiciels.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/rfid` | broche | crée le lecteur |
| <- | `/rfid/(ID)/status` | Entier | confirme le numéro |
| <- | `/rfid/(ID)` | Texte | le tag (10 caractères), quand il arrive |
| <- | `/rfid/(ID)` | `""` | quand le tag est retiré |
| -> | `/rfid/(ID)/timeout` | Entier | ms sans lecture avant de considérer le tag retiré (défaut 500) |
| -> | `/rfid/(ID)/active` | Entier | 0 : arrêté, 1 : lit |

### Serial

Port série logiciel générique, pour tout module qui envoie du texte ligne par ligne (GPS, lecteur de codes-barres, autre carte…). Serial et RFID se partagent 8 ports série logiciels.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/serial` | broche RX [vitesse [broche TX]] | vitesse par défaut 9600 ; sans TX : réception seulement |
| <- | `/serial/(ID)/status` | Entier | confirme le numéro |
| <- | `/serial/(ID)` | Texte | chaque ligne reçue (`\r` ignoré, ligne de plus de 128 caractères découpée) |
| -> | `/serial/(ID)/print` | Texte | envoie le texte (TX nécessaire) |
| -> | `/serial/(ID)/println` | Texte | envoie le texte suivi de `\r\n` (TX nécessaire) |
| -> | `/serial/(ID)/active` | Entier | 0 : ignore ce qui arrive, 1 : lit |

### Sortie numérique

LED, relais… (ID) de 0 à 15.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/output` | broche | crée la sortie |
| <- | `/output/(ID)/status` | Entier | confirme le numéro |
| -> | `/output/(ID)/run` | Entier | 0 : éteint, toute autre valeur : allumé |

### Son (tone)

Buzzer passif, petit haut-parleur… (ID) de 0 à 7. Chaque son a sa propre fréquence : plusieurs peuvent jouer en même temps. Un son utilise l'un des **8 canaux PWM partagés** avec PWM, servo et moteur DC (voir ci-dessous). Un buzzer actif, qui sonne dès qu'on l'alimente, ne joue pas de notes : le piloter avec `output`.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/tone` | broche | crée la sortie (pas les broches 34 à 39) |
| <- | `/tone/(ID)/status` | Entier | confirme le numéro |
| -> | `/tone/(ID)/freq` | Entier | 0 : silence, 1 à 20000 : fréquence en Hz (ex. 440 pour le la) |
| <- | `/tone/(ID)/freq/status` | Entier | la fréquence appliquée |

### PWM, servo et moteur DC

> **Ces trois composants, et les sons (tone), se partagent 8 canaux PWM** au total (l'ESP32 a 16 canaux regroupés par paires de même fréquence). Par exemple 5 PWM + 3 servos, ou 8 moteurs DC. Au-delà, la carte répond `/error "/setup/servo : no PWM channel left (8/8 used)"`. Les broches 34 à 39 ne peuvent pas faire de PWM.

**PWM** (LED variable, ventilateur…), 1000 Hz :

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/PWM` | broche | crée la sortie PWM |
| <- | `/PWM/(ID)/status` | Entier | confirme le numéro |
| -> | `/PWM/(ID)/run` | Entier | 0 à 255 |

**Servo**, 50 Hz :

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/servo` | broche | crée le servo |
| <- | `/servo/(ID)/status` | Entier | confirme le numéro |
| -> | `/servo/(ID)/pos` | Entier | position de 0 à 180 degrés |

**Moteur DC**, avec un pont en H. Deux montages possibles, le nombre de broches choisit le mode :
- **3 broches** (L298N, L9110 avec broche ENABLE…) : A et B donnent le sens, la broche vitesse reçoit le PWM ;
- **2 broches** (DRV8833, MX1508…) : le PWM va sur IN1 pour avancer, sur IN2 pour reculer.

Dans les deux cas, le moteur n'utilise qu'un des 8 canaux PWM partagés. Il démarre à l'arrêt, vitesse 0 ; à l'arrêt, il est en roue libre.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/DCmotor` | broche A, broche B, broche vitesse | moteur 3 broches |
| -> | `/setup/DCmotor` | broche IN1, broche IN2 | moteur 2 broches |
| <- | `/DCmotor/(ID)/status` | Entier | confirme le numéro |
| -> | `/DCmotor/(ID)/speed` | Entier | vitesse de 0 à 100 |
| -> | `/DCmotor/(ID)/dir` | Entier | -1 : arrière, 0 : arrêt, 1 : avant (seul le signe compte) |
| -> | `/DCmotor/(ID)/freq` | Entier | fréquence du PWM, 100 à 40000 Hz (défaut 20000, inaudible). Plus bas, le moteur siffle ; un L298N qui chauffe ou démarre mal à basse vitesse peut repasser à 1000. Sauvegardée par `/burn` |

### Moteur pas à pas

Deux montages : 2 broches pour un driver STEP/DIR (A4988, DRV8825, TMC…), ou 4 broches pour des bobines pilotées directement (28BYJ-48 + ULN2003…). Les deux partagent la même numérotation, (ID) de 0 à 7. Le moteur ne bloque pas la carte pendant qu'il tourne.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/stepper` | broche DIR, broche STEP | moteur 2 broches |
| -> | `/setup/stepper` | broche A, B, C, D | moteur 4 broches |
| <- | `/stepper/(ID)/status` | Entier | confirme le numéro |
| -> | `/stepper/(ID)/speed` | Entier | 0 à 100 (défaut 50) : de 50 à environ 333 pas par seconde |
| -> | `/stepper/(ID)/dist` | Entier | nombre de pas : positif en avant, négatif en arrière, 0 arrête. Remplace le déplacement en cours |
| <- | `/stepper/(ID)/dist/status` | Entier | confirme le déplacement, puis `0` quand il est terminé |

### Ruban de LED (WS2812B / NeoPixel)

Ordre des couleurs GRB, 800 kHz. (ID) de 0 à 15. Le ruban n'est rafraîchi qu'une fois par tour de boucle, quel que soit le nombre de messages reçus. Pour une animation, `pixels` envoie tout le ruban en un seul message.

> ⚠ Une LED blanche à fond consomme environ 60 mA : au-delà de quelques LED, alimenter le ruban à part (5 V) et relier les masses.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/strip` | broche, nombre de LED | 1 à 1024 LED |
| <- | `/strip/(ID)/status` | Entier | confirme le numéro |
| -> | `/strip/(ID)/run` | LED, R, V, B [luminosité] | une LED (0 à 255 par couleur), la luminosité ne concerne que cette LED |
| -> | `/strip/(ID)/fill` | R, V, B [luminosité] | toutes les LED |
| -> | `/strip/(ID)/clear` | | tout éteindre |
| -> | `/strip/(ID)/pixels` | Blob | tout le ruban : 3 octets (R, V, B) par LED, à partir de la LED 0 |
| <- | `/strip/(ID)/pixels/status` | Entier | nombre de LED reçues |
| -> | `/strip/(ID)/brightness` | Entier | luminosité globale de 0 à 255 (défaut 255), sauvegardée par `/burn` |

### Modules I2C : LCD, OLED, MPU9250, accéléromètre, pouls

Tous les modules I2C partagent le même bus : **SDA sur la broche 21, SCL sur la broche 22**. On peut les combiner librement tant que leurs adresses sont différentes. À la création, la carte vérifie qu'un module répond bien à l'adresse demandée et qu'elle n'est pas déjà utilisée. Sinon, elle répond par exemple `/error "/setup/LCD : no I2C device at 0x27 (check wiring : SDA 21, SCL 22)"`.

| Module | Adresse par défaut | Autres adresses possibles |
|---|---|---|
| LCD | 0x27 (39) | 0x3F (63), 0x20 (32)… selon l'adaptateur |
| OLED | 0x3C (60) | 0x3D (61) |
| MPU9250 | 0x68 (104) | 0x69 (105), broche AD0 reliée au 3,3 V |
| Accéléromètre MMA7660 | 0x4C (76) | aucune : un seul par bus |
| Pouls MAX30102 | 0x57 (87) | aucune : un seul par bus |

> ⚠ **5 V** : la plupart des modules LCD I2C sont alimentés en 5 V et tirent SDA/SCL vers 5 V, alors que l'ESP32 et les autres modules sont en 3,3 V. Retirer les résistances de pull-up du module LCD ou utiliser un convertisseur de niveau.

#### LCD

Écran texte HD44780 avec adaptateur I2C (PCF8574). (ID) de 0 à 3. Chaque commande répond `/LCD/(ID)/<commande>/status 1` si l'écran répond, `0` sinon.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/LCD` | [adresse [colonnes [lignes]]] | par défaut : 0x27, 16 colonnes, 2 lignes |
| <- | `/LCD/(ID)/status` | Entier | confirme le numéro |
| -> | `/LCD/(ID)/clear` | [ligne] | efface tout l'écran, ou seulement la ligne indiquée |
| -> | `/LCD/(ID)/home` | | curseur en haut à gauche |
| -> | `/LCD/(ID)/setCursor` | colonne, ligne | déplace le curseur (hors de l'écran : `/error`) |
| -> | `/LCD/(ID)/print` | Texte | écrit le texte à la position du curseur |
| -> | `/LCD/(ID)/display` | 0 ou 1 | cache ou affiche le texte |
| -> | `/LCD/(ID)/backlight` | 0 ou 1 | rétroéclairage |
| -> | `/LCD/(ID)/cursor` | 0 ou 1 | curseur souligné |
| -> | `/LCD/(ID)/blink` | 0 ou 1 | curseur clignotant |
| -> | `/LCD/(ID)/textDir` | 0 ou 1 | 0 : de gauche à droite, 1 : de droite à gauche |
| -> | `/LCD/(ID)/autoscroll` | 0 ou 1 | défilement automatique |
| -> | `/LCD/(ID)/drawProgressBar` | pourcentage [ligne] | barre de progression de 0 à 100, ligne 0 par défaut |
| -> | `/LCD/(ID)/isConnected` | | demande si l'écran répond |

#### OLED

Écran SSD1306 de 128 × 64 pixels, monochrome. (ID) de 0 à 1. L'image est envoyée d'un bloc ; l'écran n'est redessiné que quand une nouvelle image arrive.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/display` | [adresse] | par défaut : 0x3C |
| <- | `/display/(ID)/status` | Entier | confirme le numéro |
| -> | `/display/(ID)/run` | Blob | image de 1024 octets : 1 bit par pixel, ligne par ligne |
| <- | `/display/(ID)/run/status` | Entier | nombre d'octets reçus |

#### MPU9250

Centrale inertielle : accéléromètre, gyroscope, température. Fonctionne aussi avec les MPU6050 et MPU6500. Le magnétomètre n'est pas lu. (ID) de 0 à 1. `delay` par défaut : 100 ms. Réactiver le capteur (`active 1`) le réinitialise.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/mpu9250` | [adresse] | par défaut : 0x68 |
| <- | `/mpu9250/(ID)/status` | Entier | confirme le numéro |
| <- | `/mpu9250/(ID)/temperature` | Flottant | °C |
| <- | `/mpu9250/(ID)/gyroscope` | Flottant ×3 | X, Y, Z en °/s (±1000) |
| <- | `/mpu9250/(ID)/accelerometer` | Flottant ×3 | X, Y, Z en m/s² (±2 g) |

#### Accéléromètre MMA7660

Un seul par bus. `delay` par défaut : 33 ms. Réactiver le capteur (`active 1`) le réinitialise.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/accel` | | crée l'accéléromètre |
| <- | `/accel/(ID)/status` | Entier | confirme le numéro |
| <- | `/accel/(ID)` | Flottant ×3 | X, Y, Z en g (-1,5 à 1,5), à chaque changement |

#### Pouls (heartBeat)

Capteur MAX30102 ou MAX30105, un seul par bus. `delay` par défaut : 100 ms.

| | Adresse OSC | Arguments | Description |
|---|---|---|---|
| -> | `/setup/heartBeat` | | crée le capteur |
| <- | `/heartBeat/(ID)/status` | Entier | confirme le numéro |
| <- | `/heartBeat/(ID)` | Entier | -1 sans doigt, 0 pendant le calcul, puis le pouls moyen des 5 derniers battements (45 à 180). La moyenne repart de zéro quand on retire le doigt |

## Chataigne

Le dossier [chataigne/SwissArmyKnife](chataigne/SwissArmyKnife/README.md) contient un module pour [Chataigne](https://benjamin.kuperberg.fr/chataigne/). Il donne accès aux réglages réseau, aux commandes système, à la création des composants, à un panneau de contrôle par composant et aux valeurs des capteurs, sans taper d'adresses OSC. Pour l'installer, copier ce dossier dans `Documents/Chataigne/modules/`.

## Développer

- Ajouter un composant : [docs/AJOUTER_UN_COMPOSANT.md](docs/AJOUTER_UN_COMPOSANT.md).
- Tests du noyau, sans carte : `./test/native/run.sh`.
- La CI (GitHub Actions) lance les tests et compile le firmware à chaque push.
