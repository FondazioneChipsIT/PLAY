#ifndef LINALG_LU_DECOMP_PARAMS_H_
#define LINALG_LU_DECOMP_PARAMS_H_

typedef struct {
    float *mat;         /* Tile's matrix, decomposed in place */
    int *perm;          /* Tile's row permutation             */
    int dim_M;          /* Matrix rows                        */
    int dim_N;          /* Matrix columns                     */
#ifdef  CLUSTER
    float pivot;        /* Shared by the cores of the tile    */
    float p_inv;
    int ret;            /* Non zero if the matrix is singular */
#endif  /* CLUSTER */
} linalg_lu_decomp_params_t;

#endif  /* LINALG_LU_DECOMP_PARAMS_H_ */
