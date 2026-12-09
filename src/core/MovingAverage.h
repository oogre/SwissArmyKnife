#ifndef SAK_CORE_MOVING_AVERAGE_H
#define SAK_CORE_MOVING_AVERAGE_H

/*
  Moyenne des N dernières valeurs, en temps constant.

    sak::MovingAverage<int32_t, 5> beats;
    beats.add(72);
    if (beats.full()) send(beats.average());

  On garde la somme à jour : chaque nouvelle valeur remplace la plus
  ancienne dans un tampon circulaire, et la somme gagne la nouvelle et
  perd l'ancienne. Pas de boucle pour recalculer.
*/

#include <stdint.h>
#include <stddef.h>

namespace sak {

  template <class T, size_t N>
  class MovingAverage {
      T      values[N];
      T      sum = 0;
      size_t next = 0;     // case où ira la prochaine valeur
      size_t count = 0;    // nombre de valeurs reçues, plafonné à N
    public :
      MovingAverage() { reset(); }

      void add(T value) {
        if (count == N) sum -= values[next];   // la plus ancienne sort
        else count++;
        values[next] = value;
        sum += value;
        next = (next + 1) % N;
      }

      bool   full() const    { return count == N; }
      size_t size() const    { return count; }
      T      average() const { return count ? sum / (T)count : 0; }

      void reset() {
        for (size_t i = 0; i < N; i++) values[i] = 0;
        sum = 0;
        next = 0;
        count = 0;
      }
  };
}

#endif /* SAK_CORE_MOVING_AVERAGE_H */
