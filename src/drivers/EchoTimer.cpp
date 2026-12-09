#include "EchoTimer.h"

// Front montant : début de l'écho. Front descendant : fin.
// Doit rester très court : noter l'heure, rien d'autre.
static void IRAM_ATTR onEchoEdge(void* arg) {
  EchoTimer* timer = static_cast<EchoTimer*>(arg);
  if (digitalRead(timer->pin)) {
    timer->riseUs = micros();
  } else {
    timer->fallUs = micros();
    timer->done = true;
  }
}

void EchoTimer::attach(uint8_t echoPin) {
  pin = echoPin;
  reset();
  attachInterruptArg(pin, onEchoEdge, this, CHANGE);
}

void EchoTimer::detach() {
  if (pin == 255) return;
  detachInterrupt(pin);
  pin = 255;
}
