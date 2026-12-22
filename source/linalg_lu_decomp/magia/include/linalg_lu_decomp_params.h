#ifndef LINALG_LU_DECOMP_PARAMS_H_
#define LINALG_LU_DECOMP_PARAMS_H_

#include "play.h"

typedef struct {
    play_fmt_t *mat;            /* Tile's matrix, decomposed in place           */
    int *perm;                  /* Tile's row permutation                       */
    int dim_M;                  /* Matrix rows                                  */
    int dim_N;                  /* Matrix columns                               */
#ifdef  CLUSTER
    float local_max[NUM_CORES]; /* Pivot candidate of each core: largest |value| */
    float local_val[NUM_CORES]; /* in the column among its rows, value and row  */
    int local_row[NUM_CORES];
    int ret;                    /* Non zero if the matrix is singular           */
#endif  /* CLUSTER */
} linalg_lu_decomp_params_t;

#endif  /* LINALG_LU_DECOMP_PARAMS_H_ */
