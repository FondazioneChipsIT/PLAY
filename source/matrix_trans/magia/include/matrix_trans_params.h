#ifndef MATRIX_TRANS_PARAMS_H_
#define MATRIX_TRANS_PARAMS_H_

typedef struct {
    const float *src;   /* Tile's rows of the source    */
    float *dst;         /* Tile's columns of the result */
    int dim_M;          /* Tile's number of source rows */
    int dim_N;          /* Source columns               */
} matrix_trans_params_t;

#endif  /* MATRIX_TRANS_PARAMS_H_ */
