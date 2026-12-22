#ifndef LINALG_CHOLESKY_DECOMP_PARAMS_H_
#define LINALG_CHOLESKY_DECOMP_PARAMS_H_

#include "play.h"

typedef struct {
    const play_fmt_t *src;  /* Tile's symmetric positive definite matrix */
    play_fmt_t *dst;        /* Tile's lower triangular factor            */
    int dim;                /* Matrix dimension                          */
} linalg_cholesky_decomp_params_t;

#endif  /* LINALG_CHOLESKY_DECOMP_PARAMS_H_ */
