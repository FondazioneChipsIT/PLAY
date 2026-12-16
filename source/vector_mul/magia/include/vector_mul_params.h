#ifndef VECTOR_MUL_PARAMS_H_
#define VECTOR_MUL_PARAMS_H_

typedef struct {
    const float *src_a; /* Tile's first operand shard   */
    const float *src_b; /* Tile's second operand shard  */
    float *dst;         /* Tile's computed result shard */
    int len;            /* Tile's shard len             */
} vector_mul_params_t;

#endif  /* VECTOR_MUL_PARAMS_H_ */
