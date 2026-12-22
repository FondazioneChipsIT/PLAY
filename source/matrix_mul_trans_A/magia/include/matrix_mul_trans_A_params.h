#ifndef MATRIX_MUL_TRANS_A_PARAMS_H_
#define MATRIX_MUL_TRANS_A_PARAMS_H_

#include "play.h"

typedef struct {
    const play_fmt_t *src_a;    /* Tile's columns of matrix A       */
    const play_fmt_t *src_b;    /* Whole matrix B                   */
    play_fmt_t *dst;            /* Tile's rows of the result        */
    int dim_M;                  /* Rows of A and B                  */
    int dim_N;                  /* Tile's number of columns of A    */
    int dim_P;                  /* Columns of B                     */
} matrix_mul_trans_A_params_t;

#endif  /* MATRIX_MUL_TRANS_A_PARAMS_H_ */
