#ifndef MATRIX_MUL_TRANS_B_PARAMS_H_
#define MATRIX_MUL_TRANS_B_PARAMS_H_

#include "play.h"

typedef struct {
    const play_fmt_t *src_a;    /* Tile's rows of matrix A      */
    const play_fmt_t *src_b;    /* Whole matrix B               */
    play_fmt_t *dst;            /* Tile's rows of the result    */
    int dim_M;                  /* Tile's number of rows of A   */
    int dim_N;                  /* Columns of A and of B        */
    int dim_P;                  /* Rows of B                    */
} matrix_mul_trans_B_params_t;

#endif  /* MATRIX_MUL_TRANS_B_PARAMS_H_ */
