#ifndef VECTOR_SET_ALL_PARAMS_H_
#define VECTOR_SET_ALL_PARAMS_H_

#include "play.h"

typedef struct {
    play_fmt_t *vec;            /* Tile's shard to fill         */
    play_fmt_t val;             /* Value written in every elem  */
    int len;                    /* Tile's shard len             */
} vector_set_all_params_t;

#endif  /* VECTOR_SET_ALL_PARAMS_H_ */
