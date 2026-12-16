#ifndef VECTOR_MIN_PARAMS_H_
#define VECTOR_MIN_PARAMS_H_

typedef struct {
    const float *src;           /* Tile's source shard          */
    float *min;                 /* Tile's shard minimum         */
    int len;                    /* Tile's shard len             */
#ifdef  CLUSTER
    float local_min[NUM_CORES]; /* Per-core partial minimums    */
#endif  /* CLUSTER */
} vector_min_params_t;

#endif  /* VECTOR_MIN_PARAMS_H_ */
