#ifndef LINALG_SVD_JACOBI_PARAMS_H_
#define LINALG_SVD_JACOBI_PARAMS_H_

typedef struct {
    float *mat;         /* Tile's symmetric matrix, diagonalized in place */
    float *mat_V;       /* Tile's eigenvectors (zero initialized)         */
    float *vec_S;       /* Tile's singular values                         */
    int dim_M;          /* Matrix dimension                               */
#ifdef  CLUSTER
    float local_max[NUM_CORES]; /* Per-core max off-diagonal element      */
    float max_offdiag;          /* Shared by the cores of the tile        */
    int ret;                    /* Non zero on error                      */
#endif  /* CLUSTER */
} linalg_svd_jacobi_params_t;

#endif  /* LINALG_SVD_JACOBI_PARAMS_H_ */
