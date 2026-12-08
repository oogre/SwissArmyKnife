#ifndef SAK_CORE_MESSAGE_H
#define SAK_CORE_MESSAGE_H

/*
  Message : représentation interne d'un message OSC, indépendante de la
  bibliothèque réseau (EasyOsc / CNMAT OSC).

  Le noyau ne manipule que ce type. La conversion vers / depuis OSCMessage
  est faite une seule fois, dans main.cpp (voir EasyOscTransport).
  Cela permet aussi de compiler et tester le noyau sur ordinateur.
*/

#include <Arduino.h>
#include <vector>

namespace sak {

  struct Value {
    char    type = 'i';   // 'i' int32, 'f' float, 's' string, 'b' blob, '?' type non supporté
    int32_t i = 0;
    float   f = 0;
    String  s;
    std::vector<uint8_t> bytes;   // contenu d'un blob (ex. image de l'OLED)

    static Value Int(int32_t v)        { Value x; x.type = 'i'; x.i = v; x.f = (float)v; return x; }
    static Value Float(float v)        { Value x; x.type = 'f'; x.f = v; x.i = (int32_t)v; return x; }
    static Value Str(const String& v)  { Value x; x.type = 's'; x.s = v; return x; }
    static Value Blob(const uint8_t* data, size_t len) { Value x; x.type = 'b'; x.bytes.assign(data, data + len); return x; }
    static Value Unsupported(char t)   { Value x; x.type = '?'; x.s = String(t); return x; }

    int32_t asInt() const   { return type == 's' ? (int32_t)s.toInt() : i; }
    float   asFloat() const { return type == 's' ? s.toFloat() : f; }
    String  asString() const {
      switch (type) {
        case 'i': return String(i);
        case 'f': return String(f);
        case 'b': return "<" + String((int)bytes.size()) + " bytes>";
        default : return s;
      }
    }
  };

  class Message {
    public :
      String address;
      std::vector<Value> args;

      Message() {}
      explicit Message(const String& address) : address(address) {}

      // Noms explicites (et non add() surchargé) : évite les ambiguïtés
      // bool / uint16_t / int32_t qui varient selon le compilateur ESP32.
      Message& addInt(int32_t v)          { args.push_back(Value::Int(v));   return *this; }
      Message& addFloat(float v)          { args.push_back(Value::Float(v)); return *this; }
      Message& addString(const String& v) { args.push_back(Value::Str(v));   return *this; }
      Message& addBlob(const uint8_t* data, size_t len) { args.push_back(Value::Blob(data, len)); return *this; }
      Message& addValue(const Value& v)   { args.push_back(v);               return *this; }

      size_t  size() const                { return args.size(); }
      int32_t getInt(size_t n) const      { return n < args.size() ? args[n].asInt()   : 0; }
      float   getFloat(size_t n) const    { return n < args.size() ? args[n].asFloat() : 0; }
      String  getString(size_t n) const   { return n < args.size() ? args[n].asString() : String(""); }
      const std::vector<uint8_t>& getBlob(size_t n) const {
        static const std::vector<uint8_t> empty;
        return n < args.size() ? args[n].bytes : empty;
      }

      // "iis" pour (int, int, string)
      String signature() const {
        String sig = "";
        for (size_t n = 0; n < args.size(); n++) sig += String(args[n].type);
        return sig;
      }

      // Signature attendue :
      //   "ii"        exactement deux entiers
      //   "*"         n'importe quoi (même règle qu'EasyOsc)
      //   "ii[ii]"    deux entiers, plus deux optionnels : 2 ou 4 (pas 3)
      //   "i[i][i]"   1, 2 ou 3 entiers
      // Un groupe [...] est tout ou rien, et n'est possible que si le
      // précédent est présent. Les groupes ne peuvent être qu'à la fin.
      bool matches(const String& expected) const {
        if (expected == "*") return true;
        String actual = signature();
        int pos = expected.indexOf('[');
        String candidate = pos < 0 ? expected : expected.substring(0, pos);
        if (actual == candidate) return true;
        while (pos >= 0 && pos < (int)expected.length()) {
          if (expected.charAt(pos) != '[') return false;   // texte après un groupe : signature invalide
          int close = expected.indexOf(']', pos);
          if (close < 0) return false;
          candidate += expected.substring(pos + 1, close);
          if (actual == candidate) return true;
          pos = close + 1;
        }
        return false;
      }

      String toString() const {
        String out = address;
        for (size_t n = 0; n < args.size(); n++) out += " " + args[n].asString();
        return out;
      }
  };

  /* "/potentiometer/0/delay" -> ["potentiometer", "0", "delay"] */
  inline std::vector<String> splitPath(const String& address) {
    std::vector<String> parts;
    int start = 0;
    int len = address.length();
    while (start < len) {
      while (start < len && address.charAt(start) == '/') start++;
      if (start >= len) break;
      int end = address.indexOf('/', start);
      if (end < 0) end = len;
      parts.push_back(address.substring(start, end));
      start = end;
    }
    return parts;
  }

  inline bool isNumber(const String& s) {
    if (s.length() == 0) return false;
    for (unsigned int n = 0; n < s.length(); n++) {
      char c = s.charAt(n);
      if (c < '0' || c > '9') return false;
    }
    return true;
  }
}

#endif /* SAK_CORE_MESSAGE_H */
