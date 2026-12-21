#ifndef VECTOR_MEMCPY_PARAMS_H_
#define VECTOR_MEMCPY_PARAMS_H_

#include "play.h"

typedef struct {
    const play_fmt_t *src;      /* Tile's source shard      */
    play_fmt_t *dst;            /* Tile's destination shard */
    int len;                    /* Tile's shard len         */
} vector_memcpy_params_t;

#endif  /* VECTOR_MEMCPY_PARAMS_H_ */
