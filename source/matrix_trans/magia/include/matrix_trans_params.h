#ifndef MATRIX_TRANS_PARAMS_H_
#define MATRIX_TRANS_PARAMS_H_

#include "play.h"

typedef struct {
    const play_fmt_t *src;      /* Tile's rows of the source    */
    play_fmt_t *dst;            /* Tile's columns of the result */
    int dim_M;                  /* Tile's number of source rows */
    int dim_N;                  /* Source columns               */
} matrix_trans_params_t;

#endif  /* MATRIX_TRANS_PARAMS_H_ */
