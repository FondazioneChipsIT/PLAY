#ifndef VECTOR_OFFSET_PARAMS_H_
#define VECTOR_OFFSET_PARAMS_H_

typedef struct {
    const float *src;   /* Tile's source shard          */
    float offset;       /* Scalar added to src          */
    float *dst;         /* Tile's computed result shard */
    int len;            /* Tile's shard len             */
} vector_offset_params_t;

#endif  /* VECTOR_OFFSET_PARAMS_H_ */
