#ifndef LINALG_CHOLESKY_DECOMP_PARAMS_H_
#define LINALG_CHOLESKY_DECOMP_PARAMS_H_

typedef struct {
    const float *src;   /* Tile's symmetric positive definite matrix */
    float *dst;         /* Tile's lower triangular factor              */
    int dim;            /* Matrix dimension                            */
#ifdef  CLUSTER
    float sum1[NUM_CORES];  /* Per-core partial sums                   */
    float sum2[NUM_CORES];
#endif  /* CLUSTER */
} linalg_cholesky_decomp_params_t;

#endif  /* LINALG_CHOLESKY_DECOMP_PARAMS_H_ */
