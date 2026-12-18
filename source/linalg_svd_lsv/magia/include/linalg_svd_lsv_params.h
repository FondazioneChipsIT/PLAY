#ifndef LINALG_SVD_LSV_PARAMS_H_
#define LINALG_SVD_LSV_PARAMS_H_

typedef struct {
    const float *src;   /* Tile's rows of the source matrix     */
    float *mat_V;       /* Whole right singular vectors         */
    float *vec_S;       /* Whole singular values                */
    float *dst;         /* Tile's rows of the left sing. vectors*/
    int dim_M;          /* Tile's number of rows                */
    int dim_N;          /* Matrix columns                       */
} linalg_svd_lsv_params_t;

#endif  /* LINALG_SVD_LSV_PARAMS_H_ */
