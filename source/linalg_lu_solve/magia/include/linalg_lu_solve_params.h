#ifndef LINALG_LU_SOLVE_PARAMS_H_
#define LINALG_LU_SOLVE_PARAMS_H_

#include "play.h"

typedef struct {
    const play_fmt_t *mat;      /* Tile's LU matrix                                    */
    const play_fmt_t *vec;      /* Tile's right-hand side                              */
    const int *perm;            /* Tile's row permutation                              */
    play_fmt_t *result;         /* Tile's solution                                     */
    play_fmt_t *y;              /* Tile's scratch vector (dim_M)                       */
    int dim_M;                  /* Matrix rows                                         */
    int dim_N;                  /* Matrix columns                                      */
#ifdef  CLUSTER
    float local_sum[NUM_CORES]; /* Per-core partial dot products                       */
#endif  /* CLUSTER */
} linalg_lu_solve_params_t;

#endif  /* LINALG_LU_SOLVE_PARAMS_H_ */
