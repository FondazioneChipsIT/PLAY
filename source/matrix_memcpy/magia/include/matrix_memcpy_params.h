#ifndef MATRIX_MEMCPY_PARAMS_H_
#define MATRIX_MEMCPY_PARAMS_H_

typedef struct {
    const float *src;   /* Tile's source rows           */
    float *dst;         /* Tile's destination rows      */
    int dim_M;          /* Tile's number of rows        */
    int dim_N;          /* Number of columns            */
} matrix_memcpy_params_t;

#endif  /* MATRIX_MEMCPY_PARAMS_H_ */
