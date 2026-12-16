#ifndef VECTOR_SCALE_PARAMS_H_
#define VECTOR_SCALE_PARAMS_H_

typedef struct {
    const float *src;   /* Tile's source shard          */
    float val;          /* Scalar multiplying src       */
    float *dst;         /* Tile's computed result shard */
    int len;            /* Tile's shard len             */
} vector_scale_params_t;

#endif  /* VECTOR_SCALE_PARAMS_H_ */
