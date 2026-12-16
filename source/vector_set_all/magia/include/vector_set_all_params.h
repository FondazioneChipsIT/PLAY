#ifndef VECTOR_SET_ALL_PARAMS_H_
#define VECTOR_SET_ALL_PARAMS_H_

typedef struct {
    float *vec;         /* Tile's shard to fill         */
    float val;          /* Value written in every elem  */
    int len;            /* Tile's shard len             */
} vector_set_all_params_t;

#endif  /* VECTOR_SET_ALL_PARAMS_H_ */
