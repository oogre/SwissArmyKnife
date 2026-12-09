# SwissArmyKnife Chataigne module

[🇫🇷 Français](README.md) · 🇬🇧 English

A [Chataigne](https://benjamin.kuperberg.fr/chataigne/) module to drive a SwissArmyKnife board without typing OSC addresses: network settings, system commands, component creation, control panel and sensor values.

## Installation

Copy the `SwissArmyKnife` folder (the one that contains `module.json`) into one of these folders:

- `Documents/Chataigne/modules/`: the module is available in every project;
- a `modules/` folder next to your `.noisette` file: the module travels with the project.

Restart Chataigne. The module appears in **Modules > + > Hardware > SwissArmyKnife**.

## Connection

By default the module talks to a board in access point mode: join the board's WiFi, then the module sends to `192.168.4.1:8888` and listens on port `9999`. If the board is on an existing WiFi, put its IP in **OSC Outputs > Remote Host**.

## What's inside

**Module parameters**

- **Network**: SSID, password, hostname, connection type, ports and IP addresses. **Send To Board** sends them to the board. They apply at the next startup (**System > Restart**). A text field left empty is not sent.
- **System**: **Debug All** (every component's values on the board's serial port), **Wait**, and the **Refresh Components**, **Burn**, **Restart**, **Clear Saved Components** and **Reset All Settings** buttons.
- **Add Component**: pick a type, type the pins separated by spaces (e.g. `25 26 27`), then **Create**. Each type's arguments are in the [firmware README](../../README.en.md#components).
- **Components**: one panel per component created on the board, with its settings (delay, active, strob, debug, speed, frequency…) and buttons (Move, Print, Fill…). The settings are read back from the board when the panel is created.

**Values**: one group per component, with what the board sends (potentiometer value, distance, temperature and humidity, RFID tag, encoder position…). This is where mappings plug in. **Last Error** holds the last `/error` received, which also shows in Chataigne's log.

**Commands** (state machine, mappings, sequences): **System**, **Setup**, **Components** and **Sensors** menus, then one menu per actuator (Output, PWM, Servo, DC Motor, Stepper, LED Strip, LCD…). Every command has an **ID** field, the component's number (0 for the first of its type).

## Good to know

- On load, the module sends `/describe`: the board answers with its list of components (including those restored by `/burn`), and the panels are built. After the board restarts, **System > Refresh Components** rebuilds the list.
- Settings (network, Wait, reading back a component's parameters) are sent one at a time. Each waits for the board's answer before the next one, and is sent again after 0.3 s without an answer, up to 3 times: a lost UDP packet doesn't lose a setting. Real-time commands (speed, position, color…) are sent directly.
- A component that sends a value also shows up on its own, even if another program created it.
- The LED Strip commands' color gives R, G, B. If its alpha is below 1, it also sets that LED's brightness.
- Two firmware commands have no equivalent here, because a Chataigne script cannot send blobs: `/display/N/run` (OLED image) and `/strip/N/pixels` (the whole strip at once).

## For developers

- `module.json` describes the parameters and commands, and `SwissArmyKnife.js` makes them work.
- The script's `TYPES` table describes each component: its controls, its values and the commands it skips.
- `./test/native/run.sh` checks that every firmware component, and each of its commands, is known to the module (see [docs/AJOUTER_UN_COMPOSANT.md](../../docs/AJOUTER_UN_COMPOSANT.md)).
