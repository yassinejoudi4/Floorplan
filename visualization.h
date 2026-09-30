#ifndef VISUALIZATION_H
#define VISUALIZATION_H

#include "floorplan.h"

#ifdef FLOORPLAN_GRAPHICS
/* Runs on the main thread; all callback work finishes before returning.
   The callback returns its measured computation time in seconds. */
int visualization_run(const cell_t *cells, int n, const char *method,
                      double (*solve)(void *), void *context);
/* Call inside the best-result critical section, after copying the board. */
void visualization_publish(const char board[SIZE][SIZE], int area,
                           const int footprint[2]);
#else
static inline void visualization_publish(const char board[SIZE][SIZE], int area,
                                         const int footprint[2]) {
  (void)board;
  (void)area;
  (void)footprint;
}
#endif

#endif
