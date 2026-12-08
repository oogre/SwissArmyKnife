#include <Arduino.h>
#include "Streaming.h"
#include <Preferences.h>
#include "Tools.h"
#include <EasyOsc.h>
#include "core/Core.h"

/*
  Nom de la carte : point d'accès WiFi (SSID) et nom réseau (hostname.local).
  scripts/upload.mjs génère src/DeviceName.h (ignoré par git) avec un nom
  unique pour chaque carte. Sans ce fichier, les valeurs par défaut s'appliquent.
  Ce ne sont que des valeurs par défaut : un SSID ou un hostname réglé par OSC
  et gardé en mémoire reste prioritaire.
*/
#if __has_include("DeviceName.h")
#include "DeviceName.h"
#endif
#ifndef DEVICE_NAME
#define DEVICE_NAME "SwissArmyKnife"
#endif
#ifndef DEVICE_HOSTNAME
#define DEVICE_HOSTNAME "knife"
#endif
#include "modules/Modules.h"   // tous les composants (voir docs/AJOUTER_UN_COMPOSANT.md)

#define OUT Serial<<"<- "<<
#define IN Serial<<"-> "<<

Preferences prefs;
EasyOsc com;
uint32_t wait;

/*
  Seul point de contact entre le noyau (src/core) et EasyOsc.
  Le noyau ne connaît que sak::Message ; on convertit ici dans les deux sens.
*/
struct EasyOscTransport : sak::Transport {
  void send(const sak::Message& m) override {
    EasyOsc::MessageOSC out(m.address);
    for (size_t n = 0; n < m.args.size(); n++) {
      const sak::Value& v = m.args[n];
      switch (v.type) {
        case 'i': out.add((int32_t)v.i); break;
        case 'f': out.add((float)v.f);   break;
        case 's': out.add(v.s);          break;
      }
    }
    out.send(&com);
    // On n'affiche pas les valeurs des capteurs (trop fréquentes), seulement le reste.
    if (m.address.endsWith("/status") || m.address.startsWith("/error") || m.address.startsWith("/describe")) {
      OUT m.toString() + "\n";
    }
  }
};

sak::Message fromOsc(OSCMessage & msg) {
  char buffer[128];
  msg.getAddress(buffer);
  sak::Message m{String(buffer)};
  for (int n = 0; n < msg.size(); n++) {
    switch (msg.getType(n)) {
      case 'i': m.addInt(msg.getInt(n)); break;
      case 'f': m.addFloat(msg.getFloat(n)); break;
      case 's': msg.getString(n, buffer, sizeof(buffer)); m.addString(String(buffer)); break;
      case 'b': {                       // ex. image de l'OLED (1024 octets)
        std::vector<uint8_t> blob(msg.getBlobLength(n));
        if (blob.size()) msg.getBlob(n, blob.data(), blob.size());
        m.addBlob(blob.data(), blob.size());
        break;
      }
      default : m.addValue(sak::Value::Unsupported(msg.getType(n))); break;
    }
  }
  return m;
}

EasyOscTransport transport;
sak::Router router(transport);

void setup() {
  Serial.begin(115200);
  while(!Serial)delay(1);

  prefs.begin("SwissArmyKnife", false);

  OUT "To Reset Pref Timeout : short D4 to GND at startup \n";
  bool shoudResetPref = Tools::startingUp([]() {
    delay(50);
    Serial.print(".");
    pinMode(2, OUTPUT);
    digitalWrite(2, !digitalRead(2));
    pinMode(4, INPUT_PULLUP);
    return !digitalRead(4);
  }, 3000);
  if (shoudResetPref) {
    prefs.clear();
    OUT "ResetPref\n";
  }
  OUT "\nDONE\n";

  EasyOsc::ConnectionConf conf = EasyOsc::ConnectionConf()
                                 .setSSID(prefs.getString("SSID", DEVICE_NAME))
                                 .setPWD(prefs.getString("PWD", ""))
                                 .setHostname(prefs.getString("hostname", DEVICE_HOSTNAME))
                                 .setInPort(prefs.getUInt("inPort", 8888))
                                 .setOutPort(prefs.getUInt("outPort", 9999))
                                 .setOutIP(IPAddress(prefs.getUInt("outIP", (uint32_t)IPAddress(192, 168, 4, 255))))
                                 .setLocalIP(IPAddress(prefs.getUInt("localIP", (uint32_t)IPAddress(192, 168, 4, 1))))
                                 .setGateway(IPAddress(prefs.getUInt("gateway", (uint32_t)IPAddress(192, 168, 4, 1))))
                                 .setSubnet(IPAddress(prefs.getUInt("subnet", (uint32_t)IPAddress(255, 255, 0, 0))))
                                 .setConType((EasyOsc::CONNECTION_TYPE)prefs.getUChar("conType", (uint8_t)EasyOsc::CONNECTION_TYPE::ACCESS_POINT));

  wait = prefs.getUInt("wait", 0);

  com = EasyOsc(conf);
  Serial.println(com.toString());
  com.begin([](){
    Serial.print(".");
    pinMode(2, OUTPUT);
    digitalWrite(2, !digitalRead(2));
    return true;
  }, [](){
    pinMode(2, OUTPUT);
    digitalWrite(2, 0);
    return true;
  });
  
  /* ON RECEIVING VALID OSC MESSAGE BLINK BUILTIN_LED
     + transmet le message au Router (composants du dossier modules/).
     Si le Router ne le connaît pas, EasyOsc le passe ensuite aux handlers ci-dessous. */
  IN com.onMessage("*", {
    [](OSCMessage & msg) {
      pinMode(2, OUTPUT);
      digitalWrite(2, !digitalRead(2));
      router.dispatch(fromOsc(msg));
    }
  });

  { // NETWORK
    /*
        -> /setup/SSID [SSID]
        it will be available at next startup
    */
    IN com.onMessage("/setup/SSID", "s", {
      [](OSCMessage & msg) {
        char buffer[64];
        msg.getString(0, buffer, 64);
        prefs.putString("SSID", String(buffer));
      }
    });

    /*
        -> /setup/PWD [PWD]
        it will be available at next startup
    */
    IN com.onMessage("/setup/PWD", "s", {
      [](OSCMessage & msg) {
        char buffer[64];
        msg.getString(0, buffer, 64);
        prefs.putString("PWD", String(buffer));
      }
    });

    /*
        -> /setup/hostname [hostname]
        it will be available at next startup
    */
    IN com.onMessage("/setup/hostname", "s", {
      [](OSCMessage & msg) {
        char buffer[64];
        msg.getString(0, buffer, 64);
        prefs.putString("hostname", String(buffer));
      }
    });

    /*
        -> /setup/inPort [inPort]
        it will be available at next startup
    */
    IN com.onMessage("/setup/inPort", "i", {
      [](OSCMessage & msg) {
        uint32_t inPort = msg.getInt(0);
        prefs.putUInt("inPort", inPort);
      }
    });

    /*
        -> /setup/outPort [outPort]
        it will be available at next startup
    */
    IN com.onMessage("/setup/outPort", "i", {
      [](OSCMessage & msg) {
        uint32_t outPort = msg.getInt(0);
        prefs.putUInt("outPort", outPort);
      }
    });

    /*
        -> /setup/outIP [byte0 byte2 byte3 byte4]
        it will be available at next startup
    */
    IN com.onMessage("/setup/outIP", "iiii", {
      [](OSCMessage & msg) {
        uint8_t A = msg.getInt(0);
        uint8_t B = msg.getInt(1);
        uint8_t C = msg.getInt(2);
        uint8_t D = msg.getInt(3);
        prefs.putUInt("outIP", (uint32_t)IPAddress(A, B, C, D));
      }
    });

    /*
        -> /setup/localIP [byte0 byte2 byte3 byte4]
        it will be available at next startup
    */
    IN com.onMessage("/setup/localIP", "iiii", {
      [](OSCMessage & msg) {
        uint8_t A = msg.getInt(0);
        uint8_t B = msg.getInt(1);
        uint8_t C = msg.getInt(2);
        uint8_t D = msg.getInt(3);
        prefs.putUInt("localIP", (uint32_t)IPAddress(A, B, C, D));
      }
    });
  
    /*
        -> /setup/gateway [byte0 byte2 byte3 byte4]
        it will be available at next startup
    */
    IN com.onMessage("/setup/gateway", "iiii", {
      [](OSCMessage & msg) {
        uint8_t A = msg.getInt(0);
        uint8_t B = msg.getInt(1);
        uint8_t C = msg.getInt(2);
        uint8_t D = msg.getInt(3);
        prefs.putUInt("gateway", (uint32_t)IPAddress(A, B, C, D));
      }
    });

    /*
        -> /setup/subnet [byte0 byte2 byte3 byte4]
        it will be available at next startup
    */
    IN com.onMessage("/setup/subnet", "iiii", {
      [](OSCMessage & msg) {
        uint8_t A = msg.getInt(0);
        uint8_t B = msg.getInt(1);
        uint8_t C = msg.getInt(2);
        uint8_t D = msg.getInt(3);
        prefs.putUInt("subnet", (uint32_t)IPAddress(A, B, C, D));
      }
    });

    /*
        -> /setup/conType [conType] 0 : ACCESS_POINT, 1 : REGULAR_WIFI, 2 : USB_SERIAL
        it will be available at next startup
    */
    IN com.onMessage("/setup/conType", "i", {
      [](OSCMessage & msg) {
        uint8_t conType = msg.getInt(0);
        prefs.putUChar("conType", conType);
      }
    });
  }
  
  { // TOOLS
    /*
      -> /setup/wait [wait]
    */
    IN com.onMessage("/setup/wait", "i", {
      [](OSCMessage & msg) {
        wait = msg.getInt(0);
        prefs.putUInt("wait", wait);
      }
    });

    /*
        -> /reset
        reset esp connection conf and restart
    */
    IN com.onMessage("/reset", "", {
      [](OSCMessage & msg) {
        prefs.clear();
        ESP.restart();
      }
    });
    
    /*
        -> /setup/restart
        restart the esp32
    */
    IN com.onMessage("/restart", "", {
      [](OSCMessage & msg) {
        ESP.restart();
      }
    });
  }
  
  { // burn
    /*
        -> /burn
        sauvegarde les composants déclarés : une ligne par composant, qui rejoue
        son /setup, ses paramètres et ses commandes persistantes
        (ex. "/setup/potentiometer i:34 delay=20 active=1 strob=0")
    */
    IN com.onMessage("/burn", "", {
      [](OSCMessage & msg) {
        prefs.putString("burn", router.serialize());
      }
    });

    /*
        -> /clear
        efface la sauvegarde et redémarre
    */
    IN com.onMessage("/clear", "", {
      [](OSCMessage & msg) {
        prefs.remove("burn");
        ESP.restart();
      }
    });

    String burned = prefs.getString("burn", "");
    if (burned != "") {
      Serial.println("***************** BURNED ******************");
      Serial.println(burned);
      int lines = Tools::countChar(burned, '\n');
      for (int i = 0; i < lines; i++) {
        String line = Tools::getString(burned, '\n', i);
        // Les sauvegardes de l'ancien firmware (lignes qui commencent par un
        // numéro de type) sont ignorées : refaire le setup puis /burn.
        if (line.startsWith("/")) router.restore(line);
      }
    }
  }

  Serial.println(com.toString());

}

void loop() {
  com.update();
  router.update();

  if(wait>0){
    delay(wait);
  }
}
