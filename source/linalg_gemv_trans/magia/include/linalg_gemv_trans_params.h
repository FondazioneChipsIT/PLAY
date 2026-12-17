#ifndef LINALG_GEMV_TRANS_PARAMS_H_
#define LINALG_GEMV_TRANS_PARAMS_H_

typedef struct {
    const float *mat;   /* Tile's matrix columns         */
    const float *vec_x; /* Whole input vector            */
    const float *vec_y; /* Tile's shard of vec_y         */
    float alpha;
    float beta;
    float *dst;         /* Tile's shard of the result    */
    int dim_M;          /* Matrix rows                   */
    int dim_N;          /* Tile's number of matrix columns */
} linalg_gemv_trans_params_t;

#endif  /* LINALG_GEMV_TRANS_PARAMS_H_ */
