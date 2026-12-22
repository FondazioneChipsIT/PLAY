#ifndef LINALG_SVD_LSV_PARAMS_H_
#define LINALG_SVD_LSV_PARAMS_H_

#include "play.h"

typedef struct {
    const play_fmt_t *src;  /* Tile's rows of the source matrix     */
    play_fmt_t *mat_V;      /* Whole right singular vectors         */
    play_fmt_t *vec_S;      /* Whole singular values                */
    play_fmt_t *dst;        /* Tile's rows of the left sing. vectors*/
    int dim_M;              /* Tile's number of rows                */
    int dim_N;              /* Matrix columns                       */
} linalg_svd_lsv_params_t;

#endif  /* LINALG_SVD_LSV_PARAMS_H_ */
