#ifndef VECTOR_DOT_PARAMS_H_
#define VECTOR_DOT_PARAMS_H_

#include "play.h"

typedef struct {
    const play_fmt_t *src_a;    /* Tile's first operand shard      */
    const play_fmt_t *src_b;    /* Tile's second operand shard     */
    play_fmt_t *dst;            /* Tile's shard dot product        */
    int len;                    /* Tile's shard len                */
#ifdef  CLUSTER
    float local_dot[NUM_CORES]; /* Per-core partial dot products   */
#endif  /* CLUSTER */
} vector_dot_params_t;

#endif  /* VECTOR_DOT_PARAMS_H_ */
