#ifndef LINALG_LU_SOLVE_PARAMS_H_
#define LINALG_LU_SOLVE_PARAMS_H_

typedef struct {
    const float *mat;   /* Tile's LU matrix                   */
    const float *vec;   /* Tile's right-hand side             */
    const int *perm;    /* Tile's row permutation             */
    float *result;      /* Tile's solution                    */
    float *y;           /* Tile's scratch vector (dim_M)      */
    int dim_M;          /* Matrix rows                        */
    int dim_N;          /* Matrix columns                     */
#ifdef  CLUSTER
    float sum[NUM_CORES];   /* Per-core partial dot products  */
#endif  /* CLUSTER */
} linalg_lu_solve_params_t;

#endif  /* LINALG_LU_SOLVE_PARAMS_H_ */
