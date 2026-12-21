#ifndef VECTOR_MUL_PARAMS_H_
#define VECTOR_MUL_PARAMS_H_

#include "play.h"

typedef struct {
    const play_fmt_t *src_a;    /* Tile's first operand shard   */
    const play_fmt_t *src_b;    /* Tile's second operand shard  */
    play_fmt_t *dst;            /* Tile's computed result shard */
    int len;                    /* Tile's shard len             */
} vector_mul_params_t;

#endif  /* VECTOR_MUL_PARAMS_H_ */
