# SwissArmyKnife
SwissArmyKnife est une Firmware ESP32, c'est une boite à outils pensée pour les étudiants en Arts Numériques de l'ESA stLuc Bruxelles. Il leur permet de développer des projets interactif sans devoir écrire de code C/C++ pour interconnecter des capteurs à leurs ordinateurs et Godot ou Chataigne.

## Install

Le firmware s'installe avec **PlatformIO** (extension VS Code ou ligne de commande). Les bibliothèques nécessaires sont listées dans `platformio.ini` et installées automatiquement à la première compilation.

1. Cloner ce dépôt.
2. Ouvrir le dossier avec PlatformIO.
3. Brancher l'ESP32 et lancer **Upload** (ou `pio run -e esp32dev -t upload`).

Pour vérifier le noyau sans carte : `./test/native/run.sh`.

### Flasher une série de cartes avec un nom unique

`scripts/upload.mjs` (nécessite [zx](https://github.com/google/zx) : `npm i -g zx`) flashe la carte branchée avec le premier nom de `scripts/device_names.txt`. Ce nom devient le point d'accès WiFi, et sa version simplifiée le nom réseau (« Téngkōng » → `tengkong.local`).

```sh
./scripts/upload.mjs                    # depuis n'importe quel dossier
./scripts/upload.mjs --port /dev/cu.usbserial-0001
./scripts/upload.mjs --erase            # efface aussi les réglages gardés en mémoire
```

Le nom n'est retiré de la liste que si l'upload réussit. Il est alors noté dans `scripts/flashed.csv`, avec l'adresse MAC de la carte. Sans le script, la carte s'appelle `SwissArmyKnife` (`knife.local`).

## Default WiFi Configuration

|             |                   |
|-------------|-------------------|
| conType     | ACCESS_POINT(0)   |
| SSID        | SwissArmyKnife    | 
| pwd         |                   |
| local IP    | 192.168.4.1       |
| OSC in Port | 8888              |
| OSC out IP  | 192.168.4.255     |
| OSC out PORT| 9999              |


## WiFi Configuration

Les réglages réseau sont gardés dans la mémoire de l'ESP : ils persistent après un redémarrage et s'appliquent **au prochain démarrage** (`/restart`). Chaque valeur est vérifiée : une valeur acceptée est confirmée par `<adresse>/status`, une valeur refusée renvoie `/error`. Pour revenir aux réglages par défaut, relier la broche 4 au GND pendant l'allumage, ou envoyer `/reset`.

| i/o 	| OSC Address 	    | DATA   	                        | Description                         	|
|-----	|-------------	    |--------	                        |-------------------------------------	|
| ->  	| *           	    | *      	                        | every OSC message blinks LED_BUILTIN 	|
| ->  	| /setup/SSID 	    | String                            | WiFi name, 1 to 32 bytes (default : the board name, see upload.mjs) |
| ->  	| /setup/PWD  	    | String 	                        | WiFi password : empty (open) or 8 to 63 characters (default : empty) |
| ->  	| /setup/hostname  	| String 	                        | network name : letters, digits and - (default : the board name, or knife) |
| ->    | /setup/inPort     | Integer                           | input port 1 to 65535 (default : 8888)         |
| ->    | /setup/outPort    | Integer                           | output port 1 to 65535 (default : 9999)        |
| ->    | /setup/outIP      | Integer Integer Integer Integer   | output IP (default : 192.168.4.255) |
| ->    | /setup/localIP    | Integer Integer Integer Integer   | local IP (default : 192.168.4.1)    |
| ->    | /setup/gateway    | Integer Integer Integer Integer   | gateway IP (default : 192.168.4.1)  |
| ->    | /setup/subnet     | Integer Integer Integer Integer   | subnet mask (default : 255.255.0.0) |
| ->    | /setup/conType    | Integer                           | (0) : Access Point (1) : existing WiFi (2) : USB serial (default : 0) |
| <-    | /setup/(SETTING)/status | the accepted value          | confirms the setting (the password is never sent back : 1) |
| ->    | /setup/wait       | Integer                           | pause 0 to 1000 ms at each loop, immediate |
| ->    | /reset            |                                   | erase ALL settings (network, saved components) and restart |
| ->    | /restart          |                                   | restart the ESP (applies the network settings) |

## Messages communs

| i/o 	| OSC Address 	    | DATA   	                        | Description                         	|
|-----	|-------------	    |--------	                        |-------------------------------------	|
| ->    | /describe         |                                   | liste tout ce que la carte comprend |
| <-    | /describe/command | (ADDRESS) String (ARGS) String (HELP) String | un message par commande système (réglages, /burn…) |
| <-    | /describe/type    | (NAME) String (ARGS) String (MAX) Integer (RESOURCE) String | un message par type de composant ; (RESOURCE) vide si aucune ressource partagée |
| <-    | /describe/resource | (NAME) String (USED) Integer (CAPACITY) Integer | une ressource matérielle partagée entre plusieurs types (ex. "PWM channel" 3 8) |
| <-    | /error            | (MESSAGE) String                  | erreur lisible (mauvais arguments, adresse inconnue, trop de composants…) |
| ->    | /burn             |                                   | sauvegarde les composants déclarés, ils seront recréés au démarrage |
| <-    | /burn/status      | (COUNT) Integer                   | nombre de composants sauvegardés |
| ->    | /clear            |                                   | efface la sauvegarde et redémarre |

Au démarrage, le moniteur série (115200 bauds) affiche la liste complète des adresses comprises, avec leurs arguments : la même information que `/describe`.

Pour tous les composants, un paramètre (`delay`, `active`, `strob`, `brightness`…) envoyé **sans argument** renvoie sa valeur actuelle. Par exemple `/potentiometer/0/delay` répond `/potentiometer/0/delay/status 20`.

## Développer

Pour ajouter un nouveau composant, voir [docs/AJOUTER_UN_COMPOSANT.md](docs/AJOUTER_UN_COMPOSANT.md).

## Hardware Configuration

Tell the ESP32 what's connected to it's GPIO pin

### Button

Button are available on (PIN_NUM) : 4, 5, 12, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33</br>
(ID) will be sequentially attributed from 0 to 16</br>
(VALUE) will depend on Button postion 0 or 1

##### INPUT MODE
 
| i/o 	| OSC Address 	    | DATA   	                 | Description                         	          |
|-----	|-------------	    |--------	                 |-------------------------------------	          |
| ->  	| /setup/input 	    | (PIN_NUM) Integer          | set (PIN_NUM) to be read as a button           |
| <-  	| /input/(ID)/status 	| (ID) Integer               | ESP confirms by reply the (ID) of this button  |
| <-  	| /input/(ID) 	    | (VALUE) Integer            | At every loop ESP send Button state (VALUE)    |
| ->  	| /input/(ID)/delay 	| (DELAY) Integer          | set (DELAY) between 2 reading           |
| <-  	| /input/(ID)/delay/status 	| (DELAY) Integer          | confirm the (DELAY) between 2 reading           |
| ->  	| /input/(ID)/active 	| (ACTIVE) Integer         |  0 : stop reading 1 : read           |
| ->  	| /input/(ID)/strob 	| (STROB) Integer         |  0 : on change data 1 : Continous data           |


##### INPUT_PULLUP MODE
 
| i/o 	| OSC Address 	     | DATA   	                  | Description                         	       |
|-----	|-------------	     |--------	                  |-------------------------------------	       |
| ->  	| /setup/input_pullup| (PIN_NUM) Integer          | set (PIN_NUM) to be read as a button           |
| <-  	| /input_pullup/(ID)/status 	 | (ID) Integer               | ESP confirms by reply the (ID) of this button  |
| <-  	| /input_pullup/(ID) 	     | (VALUE) Integer            | At every loop ESP send Button state (VALUE)    |
| ->  	| /input_pullup/(ID)/delay 	| (DELAY) Integer          | set (DELAY) between 2 reading           |
| <-  	| /input_pullup/(ID)/delay/status 	| (DELAY) Integer          | confirm the (DELAY) between 2 reading           |
| ->  	| /input_pullup/(ID)/strob 	| (STROB) Integer         |  0 : on change data 1 : Continous data           |
| <-  	| /input_pullup/(ID)/strob/status 	| (STROB) Integer      | confirm the (STROB) status           |




### POLYBUTTON

Button are available on (PIN_NUM) : 4, 5, 12, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33</br>
(ID) will be sequentially attributed from 0 to 16</br>
(VALUE) will depend on Button postion 0 or 1
 
| i/o 	| OSC Address 	     | DATA   	                  | Description                         	       |
|-----	|-------------	     |--------	                  |-------------------------------------	       |
| ->  	| /setup/polyButton  |                            | NOTHING |
| <-  	| /polyButton/(ID) 	 | (DATA) String              | DATA are structured by a string of 0 and 1. 0 mean connected 1 is non-connected  |
| <-  	| /polyButton/(ID)/status 	 | (ID) Integer               | ESP confirms by reply the (ID) of this polyButton  |
| ->  	| /polyButton/(ID)/add 	     | (PIN) Integer            | add pin as terminal for a button (max 16, saved by /burn)   |
| <-  	| /polyButton/(ID)/add/status 	     | (PIN) Integer            | confirm the added (PIN)    |
| ->  	| /polyButton/(ID)/delay 	| (DELAY) Integer          | set (DELAY) between 2 reading           |
| <-  	| /polyButton/(ID)/delay/status 	| (DELAY) Integer          | confirm the (DELAY) between 2 reading           |
| ->  	| /polyButton/(ID)/active 	| (ACTIVE) Integer         |  0 : stop reading 1 : read           |
| ->  	| /polyButton/(ID)/strob 	| (STROB) Integer         |  0 : on change data 1 : Continous data           |


### Potentiometer

Potentiometer are available on (PIN_NUM) : 32, 33, 34, 35</br>
(ID) will be sequentially attributed from 0 to 3</br>
(VALUE) will depend on potentiometer postion from 0 to 4095

| i/o 	| OSC Address 	      | DATA   	                   | Description                         	             |
|-----	|-------------	      |--------	                   |-------------------------------------	             |
| ->  	| /setup/potentiometer| (PIN_NUM) Integer          | set (PIN_NUM) to be read as a potentiometer         |
| <-  	| /potentiometer/(ID)/status 	  | (ID) Integer               | ESP confirms by reply the (ID) of this potentiometer|
| <-  	| /potentiometer/(ID) 	      | (VALUE) Integer            | At every loop ESP send potentiometer state (VALUE)  |
| ->  	| /potentiometer/(ID)/delay 	| (DELAY) Integer          | set (DELAY) between 2 reading           |
| <-  	| /potentiometer/(ID)/delay/status 	| (DELAY) Integer          | confirm the (DELAY) between 2 reading           |
| ->  	| /potentiometer/(ID)/active 	| (ACTIVE) Integer         |  0 : stop reading 1 : read           |
| ->  	| /potentiometer/(ID)/strob 	| (STROB) Integer         |  0 : on change data 1 : Continous data           |

### HeartBeat

Capteur de pouls MAX30102 / MAX30105, en I2C (voir la section I2C plus bas) : SDA 21, SCL 22, adresse fixe 0x57, un seul par bus.</br>
(VALUE) : -1 sans doigt, 0 pendant le calcul de la moyenne, puis le pouls moyen des 5 derniers battements (45 à 180). La moyenne repart de zéro quand on retire le doigt.

| i/o 	| OSC Address 	      | DATA   	                   | Description                         	             |
|-----	|-------------	      |--------	                   |-------------------------------------	             |
| ->  	| /setup/heartBeat|           | NOTHING         |
| <-  	| /heartBeat/(ID)/status 	  | (ID) Integer               | ESP confirms by reply the (ID) of this MAX30102|
| <-  	| /heartBeat/(ID) 	      | (VALUE) Integer            | sent when (VALUE) changes  |
| ->  	| /heartBeat/(ID)/delay 	| (DELAY) Integer          | minimum time between 2 messages (default 100)           |
| ->  	| /heartBeat/(ID)/active 	| (ACTIVE) Integer         |  0 : stop reading 1 : read           |
| ->  	| /heartBeat/(ID)/strob 	| (STROB) Integer         |  0 : on change data 1 : Continous data           |

### Rotary Encoder

Rotary Encoder are available on (PIN_NUM) : 4, 5, 12, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33</br>
(ID) will be sequentially attributed from 0 to 4</br>
(VALUE) will depend on encoder postion from int32_t::MIN to int32_t::MAX

| i/o 	| OSC Address 	      | DATA   	                   | Description                         	             |
|-----	|-------------	      |--------	                   |-------------------------------------	             |
| ->  	| /setup/encoder| (DT_PIN_NUM) Integer, (CLK_PIN_NUM) Integer          | set (PIN_NUM) to be read as a Rotary Encoder         |
| <-  	| /encoder/(ID)/status 	  | (ID) Integer               | ESP confirms by reply the (ID) of this encoder |
| <-  	| /encoder/(ID) 	      | (VALUE) Integer            | Send encoder state (VALUE) when rotary has been changed  |
| ->  	| /encoder/(ID)/delay 	| (DELAY) Integer          | set (DELAY) between 2 reading           |
| <-  	| /encoder/(ID)/delay/status 	| (DELAY) Integer          | confirm the (DELAY) between 2 reading           |
| ->  	| /encoder/(ID)/active 	| (ACTIVE) Integer         |  0 : stop reading 1 : read           |
| ->  	| /encoder/(ID)/strob 	| (STROB) Integer         |  0 : on change data 1 : Continous data           |
| ->  	| /encoder/(ID)/reset 	|          |  set encoder position back to 0           |
| <-  	| /encoder/(ID)/reset/status 	| 0 Integer         |  confirm the reset           |


### Touch/Capasitive sensor

Touch sensor are available on (PIN_NUM) : 4, 12, 13, 14, 15, 27, 32, 33</br>
(ID) will be sequentially attributed from 0 to 7</br>
(VALUE) will depend on Touch sensor from 0 to ...

| i/o 	| OSC Address 	      | DATA   	                   | Description                         	             |
|-----	|-------------	      |--------	                   |-------------------------------------	             |
| ->  	| /setup/touch        | (PIN_NUM) Integer          | set (PIN_NUM) to be read as a touch sensor          |
| <-  	| /touch/(ID)/status 	  | (ID) Integer               | ESP confirms by reply the (ID) of this touch sensor |
| <-  	| /touch/(ID) 	      | (VALUE) Integer            | Send touch sensor state (VALUE) when it changes (every 100 ms by default)   |
| ->  	| /touch/(ID)/delay 	| (DELAY) Integer          | set (DELAY) between 2 reading           |
| <-  	| /touch/(ID)/delay/status 	| (DELAY) Integer          | confirm the (DELAY) between 2 reading           |
| ->  	| /touch/(ID)/active 	| (ACTIVE) Integer         |  0 : stop reading 1 : read           |
| ->  	| /touch/(ID)/strob 	| (STROB) Integer         |  0 : on change data 1 : Continous data           |

### RFID

Lecteur RFID 125 kHz série (RDM6300, ID-12LA, ID-20LA…) : seule sa sortie TX est branchée, sur (PIN_NUM) de l'ESP.</br>
RFID and Serial share 8 software serial ports.</br>
Le checksum est vérifié quand le lecteur l'envoie. Une trame incomplète ou fausse est ignorée.

| i/o 	| OSC Address 	     | DATA   	                  | Description                         	             |
|-----	|-------------	     |--------	                  |-------------------------------------	             |
| ->  	| /setup/rfid        | (PIN_NUM) Integer          | set (PIN_NUM) to be read as a rfid sensor |
| <-  	| /rfid/(ID)/status 	     | (ID) Integer               | ESP confirms by reply the (ID) of this rfid sensor   |
| <-  	| /rfid/(ID) 	 | (TAG) String             | sent when a TAG enters the reader (10 characters)                 |
| <-  	| /rfid/(ID) 	 | "" String               | sent when the TAG leaves the reader                  |
| ->  	| /rfid/(ID)/timeout 	| (MS) Integer          | time without reading before the TAG is considered gone (default 500, saved by /burn)          |
| ->  	| /rfid/(ID)/active 	| (ACTIVE) Integer         |  0 : stop reading 1 : read           |

### Serial

Port série logiciel générique, pour tout module qui envoie du texte ligne par ligne (GPS, lecteur de codes-barres, autre carte…).</br>
Serial and RFID share 8 software serial ports.

| i/o 	| OSC Address 	     | DATA   	                  | Description                         	             |
|-----	|-------------	     |--------	                  |-------------------------------------	             |
| ->  	| /setup/serial        | (RX) Integer [(BAUD) Integer [(TX) Integer]] | BAUD default 9600 ; without TX : receive only |
| <-  	| /serial/(ID)/status 	     | (ID) Integer               | ESP confirms by reply the (ID) of this serial port   |
| <-  	| /serial/(ID) 	 | (LINE) String             | each line received (\r ignored, lines over 128 characters are split)                 |
| ->  	| /serial/(ID)/print 	| (TEXT) String          | send TEXT (TX needed)          |
| ->  	| /serial/(ID)/println 	| (TEXT) String          | send TEXT followed by \r\n (TX needed)          |
| ->  	| /serial/(ID)/active 	| (ACTIVE) Integer         |  0 : ignore received data 1 : read           |

### Temperature Humidity

Capteurs DHT11 (défaut), DHT12, DHT21/AM2301 et DHT22, sur (PIN_NUM) : 4, 5, 12, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33</br>
(ID) will be sequentially attributed from 0 to 3</br>
(TEMP) en °C, (HUM) en %. Si le capteur ne répond pas (débranché, mauvais TYPE), l'ESP envoie un seul `/error`, puis plus rien jusqu'à ce qu'il réponde de nouveau.

| i/o 	| OSC Address 	      | DATA   	                            | Description                         	                       |
|-----	|-------------	      |--------	                            |-------------------------------------	                       |
| ->  	| /setup/tempHumidity | (PIN_NUM) Integer [(TYPE) Integer]  | TYPE : 11 (default), 12, 21 or 22            |
| <-  	| /tempHumidity/(ID)/status| (ID) Integer                        | ESP confirms by reply the (ID) of this tempHumidity sensor   |
| <-  	| /tempHumidity/(ID)  | (TEMP) Float (HUM) Float | sent when a value changes |
| ->  	| /tempHumidity/(ID)/delay 	| (DELAY) Integer          | time between 2 readings (default 2000 ; the sensor can't do much faster)           |
| ->  	| /tempHumidity/(ID)/active 	| (ACTIVE) Integer         |  0 : stop reading 1 : read (re-initialises the sensor)          |
| ->  	| /tempHumidity/(ID)/strob 	| (STROB) Integer         |  0 : on change data 1 : Continous data           |

### Ultrasonic/Distance Sensor

Capteur HC-SR04 (ou compatible en mode impulsion). TRIG on : 4, 5, 12, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33 – ECHO on any of these, or 34 to 39</br>
(ID) will be sequentially attributed from 0 to 7</br>
(VALUE) : distance in cm (float), -1 when nothing is detected (no echo, out of range, sensor unplugged). Measuring never blocks the ESP.

> ⚠ Le HC-SR04 est en 5 V : sa broche ECHO renvoie 5 V. Mettre un pont diviseur (ex. 1 kΩ / 2 kΩ) sur ECHO, ou utiliser un module 3,3 V. Deux capteurs tournés vers la même zone peuvent capter l'écho l'un de l'autre.

| i/o 	| OSC Address 	  | DATA   	                              | Description                         	                |
|-----	|-------------	  |--------	                              |-------------------------------------	                |
| ->  	| /setup/dist     | (TRIG_PIN) Integer (ECHO_PIN) Integer | set (TRIG_PIN) & (ECHO_PIN) to be read as a dist sensor |
| <-  	| /dist/(ID)/status 	  | (ID) Integer                          | ESP confirms by reply the (ID) of this dist sensor      |
| <-  	| /dist/(ID) 	  | (VALUE) Float                       | sent when the distance changes    |
| ->  	| /dist/(ID)/delay 	| (DELAY) Integer          | minimum time between 2 messages (default 100) ; one measure every 60 ms at most          |
| ->  	| /dist/(ID)/active 	| (ACTIVE) Integer         |  0 : stop measuring 1 : measure           |
| ->  	| /dist/(ID)/strob 	| (STROB) Integer         |  0 : on change data 1 : Continous data           |

### DigitalOut

DigitalOut are available on (PIN_NUM) : 4, 5, 12, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33</br>
(ID) will be sequentially attributed from 0 to 15</br>
Control this OUTPUT by sending /output/run/(ID) (VALUE)

| i/o 	| OSC Address 	    | DATA   	        | Description                         	                |
|-----	|-------------	    |--------	        |-------------------------------------	                |
| ->  	| /setup/output     | (PIN_NUM) Integer | set (PIN_NUM) to be control as an OUTPUT              |
| <-  	| /output/(ID)/status 	| (ID) Integer      | ESP confirms by reply the (ID) of this OUTPUT         |
| ->  	| /output/(ID)/run 	| (VALUE) Integer   | set (VALUE) to 1 or 0 to turn on/off this OUTPUT      |
| <-  	| /output/(ID)/run/status 	| (VALUE) Integer   | get (VALUE) to confirm      |

> **PWM, servo et DCmotor partagent 8 canaux PWM** au total (l'ESP32 a 16 canaux LEDC regroupés par paires de même fréquence). Par exemple 5 PWM + 3 servos, ou 8 DCmotor. Au-delà, l'ESP répond `/error "/setup/servo : no PWM channel left (8/8 used)"`. Une broche qui ne peut pas faire de PWM (GPIO 34 à 39) renvoie aussi un `/error`.

### PWM

PWM are available on (PIN_NUM) : 4, 5, 12, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33</br>
(ID) will be sequentially attributed from 0 to 7</br>
Control this PWM by sending /PWM/(ID)/run (VALUE)

| i/o 	| OSC Address 	    | DATA   	        | Description                         	             |
|-----	|-------------	    |--------	        |-------------------------------------	             |
| ->  	| /setup/PWM        | (PIN_NUM) Integer | set (PIN_NUM) to be control as a PWM               |
| <-  	| /PWM/(ID)/status 	    | (ID) Integer      | ESP confirms by reply the (ID) of this PWM         |
| ->  	| /PWM/(ID)/run 	| (VALUE) Integer   | set (VALUE) from 0 to 255 to fadeInOut this PWM    |
| <-  	| /PWM/(ID)/run/status	| (VALUE) Integer   | get (VALUE) to confirm      |

### Servo motor

Servo are available on (PIN_NUM) : 4, 5, 12, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33</br>
(ID) will be sequentially attributed from 0 to 7</br>
Control this Servo by sending /servo/(ID)/pos (VALUE)

| i/o 	| OSC Address 	    | DATA   	        | Description                         	          |
|-----	|-------------	    |--------	        |-------------------------------------	          |
| ->  	| /setup/servo      | (PIN_NUM) Integer | set (PIN_NUM) to be control as a servo          |
| <-  	| /servo(ID)/status     | (ID) Integer      | ESP confirms by reply the (ID) of this servo    |
| ->  	| /servo/(ID)/pos 	| (VALUE) Integer   | set (VALUE) from 0 to 180 to move this servo    |
| <-  	| /servo/(ID)/pos/status 	| (VALUE) Integer   | get (VALUE) to confirm      |

### DC motor

DCmotor are available on (PIN_A), (PIN_B), (PIN_SPEED) : 4, 5, 12, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33</br>
(ID) will be sequentially attributed from 0 to 7</br>
Control this DCmotor by sending /DCmotor/(ID)/speed (VALUE)
Control this DCmotor by sending /DCmotor/(ID)/dir (VALUE). The motor starts stopped, speed 0.

| i/o 	| OSC Address 	      | DATA   	                                            | Description                         	                      |
|-----	|-------------	      |--------	                                            |-------------------------------------	                      |
| ->  	| /setup/DCmotor      | (PIN_A) Integer (PIN_B) Integer (PIN_SPEED) Integer | set (PIN_A) (PIN_B) (PIN_SPEED) to be controled as a DCmotor|
| <-  	| /DCmotor/(ID)/status     | (ID) Integer      | ESP confirms by reply the (ID) of this DCmotor                                                |
| ->  	| /DCmotor/(ID)/speed | (VALUE) Integer   | set (VALUE) from 0 to 100 to set DCmotor speed                                                |
| <-  	| /DCmotor/(ID)/speed/status | (VALUE) Integer   | get (VALUE) to confirm      |
| ->  	| /DCmotor/(ID)/dir   | (VALUE) Integer   | set (VALUE) from (-1) : BACKWARD (0) : STOP (1) : FORWARD                                     |
| <-  	| /DCmotor/(ID)/dir/status | (VALUE) Integer   | get (VALUE) to confirm      |

### Stepper

2 PINS : driver STEP/DIR (A4988, DRV8825, TMC…) – 4 PINS : bobines pilotées directement (28BYJ-48 + ULN2003…)</br>
Stepper are available on (PIN_…) : 4, 5, 12, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33</br>
(ID) will be sequentially attributed from 0 to 7, shared by 2 pins and 4 pins steppers</br>
Speed 0 : one step every 20 ms (50 steps/s) – Speed 100 : one step every 3 ms (≈333 steps/s). The motor no longer blocks the ESP while moving.

| i/o 	| OSC Address 	      | DATA   	                        | Description                         	                    |
|-----	|-------------	      |--------	                        |-------------------------------------	                    |
| ->  	| /setup/stepper | (PIN_DIR) Integer (PIN_STEP) Integer | 2 pins : set (PIN_DIR) (PIN_STEP) to be controled as a Stepper|
| ->  	| /setup/stepper | (PIN_A) Integer (PIN_B) Integer (PIN_C) Integer (PIN_D) Integer | 4 pins : set (PIN_A) (PIN_B) (PIN_C) (PIN_D) to be controled as a Stepper|
| <-  	| /stepper/(ID)/status     | (ID) Integer                         | ESP confirms by reply the (ID) of this Stepper       |
| ->  	| /stepper/(ID)/speed | (VALUE) Integer   | set (VALUE) from 0 to 100 (default 50), saved by /burn                  |
| <-  	| /stepper/(ID)/speed/status | (VALUE) Integer   | get (VALUE) to confirm      |
| ->  	| /stepper/(ID)/dist  | (STEPS) Integer   | move (STEPS) steps : negative values : BACKWARD positive values : FORWARD, 0 : stop. Replaces the current move |
| <-  	| /stepper/(ID)/dist/status | (STEPS) Integer   | get (STEPS) to confirm      |
| <-  	| /stepper/(ID)/dist/status | 0 Integer   | sent when the move is finished      |

### Strip (LED WS2812B / NeoPixel)

Ruban de LED adressables (ordre GRB, 800 kHz) sur (PIN_NUM) : 4, 5, 12, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33</br>
(ID) will be sequentially attributed from 0 to 15</br>
Le ruban n'est rafraîchi qu'une fois par tour de boucle, quel que soit le nombre de messages reçus. Pour une animation, `/strip/(ID)/pixels` envoie tout le ruban en un seul message.

> ⚠ Une LED blanche à fond consomme ~60 mA : au-delà de quelques LED, alimenter le ruban à part (5 V) et relier les masses.

| i/o 	| OSC Address 	  | DATA   	                              | Description                         	                |
|-----	|-------------	  |--------	                              |-------------------------------------	                |
| ->  	| /setup/strip     | (PIN_NUM) Integer (COUNT) Integer | COUNT : 1 to 1024 LEDs |
| <-  	| /strip/(ID)/status 	  | (ID) Integer                          | ESP confirms by reply the (ID) of this strip      |
| ->  	| /strip/(ID)/run 	  | (LED) Integer (R) Integer (G) Integer (B) Integer [(LUM) Integer] | set one LED (0-255 per color) ; LUM (0-255) only for this LED |
| ->  	| /strip/(ID)/fill 	  | (R) Integer (G) Integer (B) Integer [(LUM) Integer] | set all LEDs |
| ->  	| /strip/(ID)/clear 	  |  | turn all LEDs off |
| ->  	| /strip/(ID)/pixels 	  | (RGB) Blob | the whole strip : 3 bytes (R, G, B) per LED, from LED 0 |
| <-  	| /strip/(ID)/pixels/status 	  | (COUNT) Integer | number of LEDs received |
| ->  	| /strip/(ID)/brightness 	  | (LUM) Integer | global brightness 0-255 (default 255), saved by /burn |

### I2C : LCD, Oled, MPU9250, Accelerometer, HeartBeat

Tous les modules I2C partagent le même bus : **SDA sur GPIO 21, SCL sur GPIO 22**. On peut les combiner librement tant que leurs adresses sont différentes. Au setup, l'ESP vérifie qu'un module répond bien à l'adresse demandée et qu'elle n'est pas déjà utilisée. Sinon, il répond par exemple `/error "/setup/LCD : no I2C device at 0x27 (check wiring : SDA 21, SCL 22)"` ou `/error "/setup/LCD : I2C address 0x27 already used"`.

| Module | Adresse par défaut | Autres adresses possibles |
|---|---|---|
| LCD | 0x27 (39) | 0x3F (63), 0x20 (32)… selon l'adaptateur |
| Oled | 0x3C (60) | 0x3D (61) |
| MPU9250 | 0x68 (104) | 0x69 (105), broche AD0 à 3,3 V |
| Accelerometer (MMA7660) | 0x4C (76) | aucune : un seul par bus |
| HeartBeat (MAX30102) | 0x57 (87) | aucune : un seul par bus |

> ⚠ **5 V** : la plupart des modules LCD I2C sont alimentés en 5 V et tirent SDA/SCL vers 5 V, alors que l'ESP32 et les autres modules sont en 3,3 V. Retirer les résistances de pull-up du module LCD ou utiliser un convertisseur de niveau.

#### LCD

Écran texte HD44780 avec adaptateur I2C (PCF8574). Chaque commande répond `/LCD/(ID)/<commande>/status 1` si l'écran répond, `0` sinon.

| i/o 	| OSC Address 	      | DATA   	                   | Description                         	             |
|-----	|-------------	      |--------	                   |-------------------------------------	             |
| ->  	| /setup/LCD        | [(ADDRESS) Integer [(COLUMNS) Integer [(ROWS) Integer]]] | defaults : 0x27, 16, 2 |
| <-  	| /LCD/(ID)/status 	  | (ID) Integer               | ESP confirms by reply the (ID) of this LCD|
| ->  	| /LCD/(ID)/clear 	  | [(ROW) Integer]   | clear the whole screen, or only (ROW) |
| ->  	| /LCD/(ID)/home 	  |    | cursor back to the top left corner |
| ->  	| /LCD/(ID)/setCursor 	  | (COLUMN) Integer (ROW) Integer   | move the cursor (outside the screen : /error) |
| ->  	| /LCD/(ID)/print 	  | (TEXT) String   | print (TEXT) at the cursor |
| ->  	| /LCD/(ID)/display 	  | (ON) Integer   | 0 : hide text, 1 : show text |
| ->  	| /LCD/(ID)/backlight 	  | (ON) Integer   | 0 / 1 |
| ->  	| /LCD/(ID)/cursor 	  | (ON) Integer   | underline cursor 0 / 1 |
| ->  	| /LCD/(ID)/blink 	  | (ON) Integer   | blinking cursor 0 / 1 |
| ->  	| /LCD/(ID)/textDir 	  | (DIR) Integer   | 0 : left to right, 1 : right to left |
| ->  	| /LCD/(ID)/autoscroll 	  | (ON) Integer   | 0 / 1 |
| ->  	| /LCD/(ID)/drawProgressBar 	  | (PERCENT) Integer [(ROW) Integer]  | progress bar 0 to 100 (clamped), on row 0 by default |
| ->  	| /LCD/(ID)/isConnected 	  |    | ask if the screen answers |

#### Oled

Écran SSD1306 128 x 64 pixels, monochrome. L'image est envoyée d'un bloc (blob de 1024 octets : 1 bit par pixel, ligne par ligne). L'écran n'est redessiné que quand une nouvelle image arrive.

| i/o 	| OSC Address 	      | DATA   	                   | Description                         	             |
|-----	|-------------	      |--------	                   |-------------------------------------	             |
| ->  	| /setup/display        | [(ADDRESS) Integer] | default : 0x3C |
| <-  	| /display/(ID)/status 	  | (ID) Integer               | ESP confirms by reply the (ID) of this display|
| ->  	| /display/(ID)/run 	  | (PIXELS) Blob   | 1024 bytes image |
| <-  	| /display/(ID)/run/status 	  | (LENGTH) Integer   | number of bytes received |

#### MPU9250

Centrale inertielle (accéléromètre, gyroscope, température). Fonctionne aussi avec MPU6050 / MPU6500. Le magnétomètre n'est pas lu.

| i/o 	| OSC Address 	      | DATA   	                   | Description                         	             |
|-----	|-------------	      |--------	                   |-------------------------------------	             |
| ->  	| /setup/mpu9250        | [(ADDRESS) Integer] | default : 0x68 |
| <-  	| /mpu9250/(ID)/status 	  | (ID) Integer               | ESP confirms by reply the (ID) of this MPU|
| <-  	| /mpu9250/(ID)/temperature 	  | (T) float   | °C |
| <-  	| /mpu9250/(ID)/gyroscope 	  | (X) float (Y) float (Z) float   | °/s (±1000) |
| <-  	| /mpu9250/(ID)/accelerometer 	  | (X) float (Y) float (Z) float   | m/s² (±2 g) |
| ->  	| /mpu9250/(ID)/delay 	| (DELAY) Integer          | set (DELAY) between 2 reading (default 100)           |
| ->  	| /mpu9250/(ID)/active 	| (ACTIVE) Integer         |  0 : stop reading 1 : read (re-initialises the sensor)          |
| ->  	| /mpu9250/(ID)/strob 	| (STROB) Integer         |  0 : on change data 1 : Continous data           |

#### Accelerometer (MMA7660)

| i/o 	| OSC Address 	      | DATA   	                   | Description                         	             |
|-----	|-------------	      |--------	                   |-------------------------------------	             |
| ->  	| /setup/accel        |                            | init accelerometer on the I2C interface             |
| <-  	| /accel/(ID)/status 	  | (ID) Integer               | ESP confirms by reply the (ID) of this accelerometer|
| <-  	| /accel/(ID) 	  | (X) float (Y) float (Z) float | acceleration in g (-1.5 to 1.5), sent when it changes  |
| ->  	| /accel/(ID)/delay 	| (DELAY) Integer          | set (DELAY) between 2 reading (default 33)          |
| <-  	| /accel/(ID)/delay/status 	| (DELAY) Integer          | confirm the (DELAY) between 2 reading           |
| ->  	| /accel/(ID)/active 	| (ACTIVE) Integer         |  0 : stop reading 1 : read (re-initialises the sensor)          |
| ->  	| /accel/(ID)/strob 	| (STROB) Integer         |  0 : on change data 1 : Continous data           |
