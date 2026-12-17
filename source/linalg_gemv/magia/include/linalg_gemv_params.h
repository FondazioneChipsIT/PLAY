#ifndef LINALG_GEMV_PARAMS_H_
#define LINALG_GEMV_PARAMS_H_

typedef struct {
    const float *mat;   /* Tile's matrix rows            */
    const float *vec_x; /* Whole input vector            */
    const float *vec_y; /* Tile's shard of vec_y         */
    float alpha;
    float beta;
    float *dst;         /* Tile's shard of the result    */
    int dim_M;          /* Tile's number of matrix rows  */
    int dim_N;          /* Matrix columns                */
} linalg_gemv_params_t;

#endif  /* LINALG_GEMV_PARAMS_H_ */
