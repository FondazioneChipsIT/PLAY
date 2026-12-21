#ifndef VECTOR_OFFSET_PARAMS_H_
#define VECTOR_OFFSET_PARAMS_H_

#include "play.h"

typedef struct {
    const play_fmt_t *src;      /* Tile's source shard          */
    play_fmt_t offset;          /* Scalar added to src          */
    play_fmt_t *dst;            /* Tile's computed result shard */
    int len;                    /* Tile's shard len             */
} vector_offset_params_t;

#endif  /* VECTOR_OFFSET_PARAMS_H_ */
