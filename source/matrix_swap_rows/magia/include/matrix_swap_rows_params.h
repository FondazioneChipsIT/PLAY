#ifndef MATRIX_SWAP_ROWS_PARAMS_H_
#define MATRIX_SWAP_ROWS_PARAMS_H_

#include "play.h"

typedef struct {
    play_fmt_t *mat;    /* Tile's columns of the matrix */
    int row_a;          /* First row to swap            */
    int row_b;          /* Second row to swap           */
    int dim_N;          /* Tile's number of columns     */
} matrix_swap_rows_params_t;

#endif  /* MATRIX_SWAP_ROWS_PARAMS_H_ */
