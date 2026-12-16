#ifndef VECTOR_AXPY_PARAMS_H_
#define VECTOR_AXPY_PARAMS_H_

typedef struct {
    const float *src_a; /* Tile's first operand shard   */
    const float *src_b; /* Tile's second operand shard  */
    float alpha;        /* Scalar multiplying src_a     */
    float *dst;         /* Tile's computed result shard */
    int len;            /* Tile's shard len             */
} vector_axpy_params_t;

#endif  /* VECTOR_AXPY_PARAMS_H_ */
