#ifndef VECTOR_DOT_PARAMS_H_
#define VECTOR_DOT_PARAMS_H_

typedef struct {
    const float *src_a;         /* Tile's first operand shard      */
    const float *src_b;         /* Tile's second operand shard     */
    float *dst;                 /* Tile's shard dot product        */
    int len;                    /* Tile's shard len                */
#ifdef  CLUSTER
    float partial[NUM_CORES];   /* Per-core partial dot products   */
#endif  /* CLUSTER */
} vector_dot_params_t;

#endif  /* VECTOR_DOT_PARAMS_H_ */
