// Faux heartRate.h : un échantillon impair est un battement.
#ifndef HEART_RATE_STUB_H
#define HEART_RATE_STUB_H
#include <cstdint>
inline bool checkForBeat(int32_t sample) { return sample % 2 == 1; }
#endif
