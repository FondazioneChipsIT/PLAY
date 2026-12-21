#ifndef VECTOR_MIN_PARAMS_H_
#define VECTOR_MIN_PARAMS_H_

#include "play.h"

typedef struct {
    const play_fmt_t *src;              /* Tile's source shard          */
    play_fmt_t *min;                    /* Tile's shard minimum         */
    int len;                            /* Tile's shard len             */
#ifdef  CLUSTER
    play_fmt_t local_min[NUM_CORES];    /* Per-core partial minimums    */
#endif  /* CLUSTER */
} vector_min_params_t;

#endif  /* VECTOR_MIN_PARAMS_H_ */
