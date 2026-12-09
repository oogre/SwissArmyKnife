#ifndef SAK_SYSTEM_SETTINGS_H
#define SAK_SYSTEM_SETTINGS_H

/*
  Mémoire persistante de la carte (réglages réseau, /burn…).

  Sur l'ESP32, main.cpp la branche sur Preferences (NVS). Les tests sur
  ordinateur utilisent une version en mémoire. Les clés et les types
  (String, UInt, UChar) sont ceux de l'ancien firmware : les réglages déjà
  enregistrés sur une carte restent lus correctement.
*/

#include <Arduino.h>

namespace sak {

  class Settings {
    public :
      virtual ~Settings() {}
      virtual String   getString(const char* key, const String& fallback) = 0;
      virtual void     putString(const char* key, const String& value) = 0;
      virtual uint32_t getUInt(const char* key, uint32_t fallback) = 0;
      virtual void     putUInt(const char* key, uint32_t value) = 0;
      virtual uint8_t  getUChar(const char* key, uint8_t fallback) = 0;
      virtual void     putUChar(const char* key, uint8_t value) = 0;
      virtual void     remove(const char* key) = 0;
      virtual void     clear() = 0;
  };
}

#endif /* SAK_SYSTEM_SETTINGS_H */
