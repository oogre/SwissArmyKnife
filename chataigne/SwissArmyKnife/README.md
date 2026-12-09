# Module Chataigne SwissArmyKnife

🇫🇷 Français · [🇬🇧 English](README.en.md)

Un module [Chataigne](https://benjamin.kuperberg.fr/chataigne/) pour piloter une carte SwissArmyKnife sans taper d'adresses OSC : réglages réseau, commandes système, création des composants, panneau de contrôle et valeurs des capteurs.

## Installation

Copier le dossier `SwissArmyKnife` (celui qui contient `module.json`) dans l'un de ces dossiers :

- `Documents/Chataigne/modules/` : le module est disponible dans tous les projets ;
- un dossier `modules/` à côté de votre fichier `.noisette` : le module voyage avec le projet.

Relancer Chataigne. Le module apparaît dans **Modules > + > Hardware > SwissArmyKnife**.

## Connexion

Par défaut, le module parle à une carte en point d'accès : se connecter au WiFi de la carte, puis le module envoie à `192.168.4.1:8888` et écoute sur le port `9999`. Si la carte est sur un WiFi existant, mettre son IP dans **OSC Outputs > Remote Host**.

## Ce qu'on y trouve

**Paramètres du module**

- **Network** : SSID, mot de passe, hostname, type de connexion, ports et adresses IP. **Send To Board** les envoie à la carte. Ils s'appliquent au prochain démarrage (**System > Restart**). Un champ texte laissé vide n'est pas envoyé.
- **System** : **Debug All** (valeurs de tous les composants sur le port série de la carte), **Wait**, et les boutons **Refresh Components**, **Burn**, **Restart**, **Clear Saved Components**, **Reset All Settings**.
- **Add Component** : choisir un type, écrire les broches séparées par des espaces (ex. `25 26 27`), puis **Create**. Les arguments de chaque type sont dans le [README du firmware](../../README.md#composants).
- **Components** : un panneau par composant créé sur la carte, avec ses réglages (delay, active, strob, debug, vitesse, fréquence…) et ses boutons (Move, Print, Fill…). Les réglages sont relus sur la carte à la création du panneau.

**Values** : un groupe par composant, avec ce que la carte envoie (valeur du potentiomètre, distance, température et humidité, tag RFID, position de l'encodeur…). C'est là qu'on branche les mappings. **Last Error** garde le dernier `/error` reçu, qui s'affiche aussi dans le log de Chataigne.

**Commandes** (state machine, mappings, séquences) : menus **System**, **Setup**, **Components**, **Sensors**, puis un menu par actionneur (Output, PWM, Servo, DC Motor, Stepper, LED Strip, LCD…). Chaque commande a un champ **ID**, le numéro du composant (0 pour le premier de son type).

## Bon à savoir

- Au chargement, le module envoie `/describe` : la carte répond avec la liste de ses composants (y compris ceux restaurés par `/burn`), et les panneaux se construisent. Après un redémarrage de la carte, **System > Refresh Components** refait la liste.
- Les réglages (réseau, Wait, relecture des paramètres d'un composant) partent un par un. Chacun attend la réponse de la carte avant le suivant, et il est renvoyé après 0,3 s sans réponse, jusqu'à 3 fois : un paquet UDP perdu ne fait donc pas perdre un réglage. Les commandes temps réel (vitesse, position, couleur…) partent directement.
- Un composant qui envoie une valeur apparaît aussi tout seul, même s'il a été créé par un autre logiciel.
- La couleur des commandes LED Strip donne R, G, B. Si son alpha est inférieur à 1, il règle en plus la luminosité de la LED.
- Deux commandes du firmware n'ont pas d'équivalent ici, parce qu'un script Chataigne ne sait pas envoyer de blob : `/display/N/run` (image de l'OLED) et `/strip/N/pixels` (tout le ruban d'un coup).

## Pour les développeurs

- `module.json` décrit les paramètres et les commandes, et `SwissArmyKnife.js` les fait fonctionner.
- La table `TYPES` du script décrit chaque composant : ses contrôles, ses valeurs et les commandes ignorées.
- `./test/native/run.sh` vérifie que chaque composant du firmware, et chacune de ses commandes, est connu du module (voir [docs/AJOUTER_UN_COMPOSANT.md](../../docs/AJOUTER_UN_COMPOSANT.md)).
