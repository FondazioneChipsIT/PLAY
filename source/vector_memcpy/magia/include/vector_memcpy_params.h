#ifndef VECTOR_MEMCPY_PARAMS_H_
#define VECTOR_MEMCPY_PARAMS_H_

typedef struct {
    const float *src;   /* Tile's source shard      */
    float *dst;         /* Tile's destination shard */
    int len;            /* Tile's shard len         */
} vector_memcpy_params_t;

#endif  /* VECTOR_MEMCPY_PARAMS_H_ */
