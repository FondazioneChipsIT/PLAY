#ifndef LINALG_GEMV_TRANS_PARAMS_H_
#define LINALG_GEMV_TRANS_PARAMS_H_

#include "play.h"

typedef struct {
    const play_fmt_t *mat;      /* Tile's matrix columns            */
    const play_fmt_t *vec_x;    /* Whole input vector               */
    const play_fmt_t *vec_y;    /* Tile's shard of vec_y            */
    play_fmt_t alpha;
    play_fmt_t beta;
    play_fmt_t *dst;            /* Tile's shard of the result       */
    int dim_M;                  /* Matrix rows                      */
    int dim_N;                  /* Tile's number of matrix columns  */
} linalg_gemv_trans_params_t;

#endif  /* LINALG_GEMV_TRANS_PARAMS_H_ */
