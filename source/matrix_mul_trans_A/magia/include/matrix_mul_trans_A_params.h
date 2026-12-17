#ifndef MATRIX_MUL_TRANS_A_PARAMS_H_
#define MATRIX_MUL_TRANS_A_PARAMS_H_

typedef struct {
    const float *src_a; /* Tile's columns of matrix A   */
    const float *src_b; /* Whole matrix B               */
    float *dst;         /* Tile's rows of the result    */
    int dim_M;          /* Rows of A and B              */
    int dim_N;          /* Tile's number of columns of A */
    int dim_P;          /* Columns of B                 */
} matrix_mul_trans_A_params_t;

#endif  /* MATRIX_MUL_TRANS_A_PARAMS_H_ */
