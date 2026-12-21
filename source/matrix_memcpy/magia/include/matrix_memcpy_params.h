#ifndef MATRIX_MEMCPY_PARAMS_H_
#define MATRIX_MEMCPY_PARAMS_H_

#include "play.h"

typedef struct {
    const play_fmt_t *src;      /* Tile's source rows           */
    play_fmt_t *dst;            /* Tile's destination rows      */
    int dim_M;                  /* Tile's number of rows        */
    int dim_N;                  /* Number of columns            */
} matrix_memcpy_params_t;

#endif  /* MATRIX_MEMCPY_PARAMS_H_ */
