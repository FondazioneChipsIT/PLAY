#ifndef LINALG_SVD_JACOBI_PARAMS_H_
#define LINALG_SVD_JACOBI_PARAMS_H_

#include "play.h"

typedef struct {
    play_fmt_t *mat;                /* Tile's symmetric matrix, diagonalized in place       */
    play_fmt_t *mat_V;              /* Tile's eigenvectors (zero initialized)               */
    play_fmt_t *vec_S;              /* Tile's singular values                               */
    int dim_M;                      /* Matrix dimension                                     */
#ifdef  CLUSTER
    float *rot;                     /* Tile's rotations of a round: cos, sin, i, j per pair */
    float local_max[2][NUM_CORES];  /* Per-core max off-diagonal element, by round parity   */
    int ret;                        /* Non zero on error                                    */
#endif  /* CLUSTER */
} linalg_svd_jacobi_params_t;

#endif  /* LINALG_SVD_JACOBI_PARAMS_H_ */
