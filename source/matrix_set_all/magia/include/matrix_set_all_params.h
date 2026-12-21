#ifndef MATRIX_SET_ALL_PARAMS_H_
#define MATRIX_SET_ALL_PARAMS_H_

#include "play.h"

typedef struct {
    play_fmt_t *mat;            /* Tile's rows                  */
    play_fmt_t val;             /* Value to set                 */
    int dim_M;                  /* Tile's number of rows        */
    int dim_N;                  /* Number of columns            */
} matrix_set_all_params_t;

#endif  /* MATRIX_SET_ALL_PARAMS_H_ */
