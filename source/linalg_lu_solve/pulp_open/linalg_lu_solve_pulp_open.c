#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

PI_L1 play_fmt_t *y;

#ifdef  CLUSTER

PI_L1 float local_sum[NUM_CORES];

#ifdef PLAY_PACKED

static inline float row_dot(const play_fmt_t * restrict row, const play_fmt_t * restrict vec, const int start, const int end)
{
    const play_fmt_packed_t *row_packed;
    const play_fmt_packed_t *vec_packed;
    play_fmt_packed_t sum_packed1;
    play_fmt_packed_t sum_packed2;
    play_fmt_t sum;
    int num_ops;
    int op;
    int k;

    sum_packed1[0] = 0;
    sum_packed1[1] = 0;
    sum_packed2[0] = 0;
    sum_packed2[1] = 0;
    sum = 0;

    k = start;
    if ((k % 2) & (k < end)) {
        sum += row[k] * vec[k];
        k++;
    }
    row_packed = (const play_fmt_packed_t *) &row[k];
    vec_packed = (const play_fmt_packed_t *) &vec[k];
    num_ops = (end - k) / 4;
    for (op = 0; op < num_ops; op++) {
        sum_packed1 += row_packed[2 * op] * vec_packed[2 * op];
        sum_packed2 += row_packed[2 * op + 1] * vec_packed[2 * op + 1];
    }
    for (k += 4 * num_ops; k < end; k++)
        sum += row[k] * vec[k];

    sum_packed1 += sum_packed2;
    return sum + sum_packed1[0] + sum_packed1[1];
}

int linalg_lu_solve_pulp_open_cluster(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec, const int * restrict perm, play_fmt_t * restrict result, const int dim_M, const int dim_N)
{
    const play_fmt_t *mat_m;
    float sum;
    int block;
    int start;
    int left;
    int end;
    int id;
    int m, i;

    id = pi_core_id();
    if (id == 0)
        y = pmsis_l1_malloc(dim_M * sizeof(play_fmt_t));

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    /* Forward substitution (L * y = perm * v) */
    for (m = 0; m < dim_M; m++) {
        mat_m = &mat[m * dim_N];
        block = m / NUM_CORES;
        left = m % NUM_CORES;
        start = id * block + (id < left ? id : left);
        end = start + block + (id < left ? 1 : 0);

        local_sum[id] = row_dot(mat_m, y, start, end);

#if NUM_CORES > 1
        pi_cl_team_barrier();
#endif

        if (id == 0) {
            sum = 0;
            for (i = 0; i < NUM_CORES; i++)
                sum += local_sum[i];
            y[m] = vec[perm[m]] - sum;
        }

#if NUM_CORES > 1
        pi_cl_team_barrier();
#endif
    }

    /* Backward substitution (U * x = y) */
    for (m = (dim_M - 1); m >= 0; m--) {
        mat_m = &mat[m * dim_N];
        block = (dim_N - (m + 1)) / NUM_CORES;
        left = (dim_N - (m + 1)) % NUM_CORES;
        start = id * block + (id < left ? id : left) + (m + 1);
        end = start + block + (id < left ? 1 : 0);

        local_sum[id] = row_dot(mat_m, result, start, end);

#if NUM_CORES > 1
        pi_cl_team_barrier();
#endif

        if (id == 0) {
            sum = 0;
            for (i = 0; i < NUM_CORES; i++)
                sum += local_sum[i];
            result[m] = (y[m] - sum) / mat_m[m];
        }

#if NUM_CORES > 1
        pi_cl_team_barrier();
#endif
    }

    if (id == 0)
        pmsis_l1_malloc_free(y, dim_M * sizeof(play_fmt_t));

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

int linalg_lu_solve_pulp_open_cluster(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec, const int * restrict perm, play_fmt_t * restrict result, const int dim_M, const int dim_N)
{
    const play_fmt_t *mat_m;
    int num_ops;
    int rem_ops;
    float sum;
    int block;
    int start;
    int left;
    int end;
    int id;
    int op;
    int m, k, i;

    id = pi_core_id();
    if (id == 0)
        y = pmsis_l1_malloc(dim_M * sizeof(play_fmt_t));

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    /* Forward substitution (L * y = perm * v) */
    for (m = 0; m < dim_M; m++) {
        float sum1, sum2;

        mat_m = &mat[m * dim_N];
        block = m / NUM_CORES;
        left = m % NUM_CORES;
        start = id * block + (id < left ? id : left);
        end = start + block + (id < left ? 1 : 0);
        num_ops = (end - start) / 2;
        rem_ops = (end - start) % 2;
        sum1 = 0;
        sum2 = 0;
        k = start;
        for (op = 0; op < num_ops; op++) {
            sum1 += mat_m[k] * y[k];
            sum2 += mat_m[k + 1] * y[k + 1];
            k += 2;
        }
        if (rem_ops)
            sum1 += mat_m[end - 1] * y[end - 1];

        local_sum[id] = sum1 + sum2;

#if NUM_CORES > 1
        pi_cl_team_barrier();
#endif

        if (id == 0) {
            sum = 0;
            for (i = 0; i < NUM_CORES; i++)
                sum += local_sum[i];
            y[m] = vec[perm[m]] - sum;
        }

#if NUM_CORES > 1
        pi_cl_team_barrier();
#endif
    }

    /* Backward substitution (U * x = y) */
    for (m = (dim_M - 1); m >= 0; m--) {
        float sum1, sum2;

        mat_m = &mat[m * dim_N];
        block = (dim_N - (m + 1)) / NUM_CORES;
        left = (dim_N - (m + 1)) % NUM_CORES;
        start = id * block + (id < left ? id : left) + (m + 1);
        end = start + block + (id < left ? 1 : 0);
        num_ops = (end - start) / 2;
        rem_ops = (end - start) % 2;
        sum1 = 0;
        sum2 = 0;
        k = start;
        for (op = 0; op < num_ops; op++) {
            sum1 += mat_m[k] * result[k];
            sum2 += mat_m[k + 1] * result[k + 1];
            k += 2;
        }
        if (rem_ops)
            sum1 += mat_m[end - 1] * result[end - 1];

        local_sum[id] = sum1 + sum2;

#if NUM_CORES > 1
        pi_cl_team_barrier();
#endif

        if (id == 0) {
            sum = 0;
            for (i = 0; i < NUM_CORES; i++)
                sum += local_sum[i];
            result[m] = (y[m] - sum) / mat_m[m];
        }

#if NUM_CORES > 1
        pi_cl_team_barrier();
#endif
    }

    if (id == 0)
        pmsis_l1_malloc_free(y, dim_M * sizeof(play_fmt_t));

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static int linalg_lu_solve_pulp_open_fc(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec, const int * restrict perm, play_fmt_t * restrict result, const int dim_M, const int dim_N)
{
    int perm_idx;
    float sum;

    y = pmsis_l1_malloc(dim_M * sizeof(play_fmt_t));

    /* Forward substitution (L * y = perm * v) */
    for (int m = 0; m < dim_M; m++) {
        sum = 0;
        perm_idx = perm[m];

        for (int k = 0; k < m; k++)
            sum += mat[m * dim_N + k] * y[k];
        y[m] = vec[perm_idx] - sum;
    }

    /* Backward substitution (U * x = y) */
    for (int m = (dim_M - 1); m >= 0; m--) {
        sum = 0;

        for (int k = (m + 1); k < dim_N; k++)
            sum += mat[m * dim_N + k] * result[k];
        result[m] = (y[m] - sum) / mat[m * dim_N + m];
    }

    return 0;
}

#endif  /* CLUSTER */

int linalg_lu_solve_impl(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec, const int * restrict perm, play_fmt_t * restrict result, const int dim_M, const int dim_N)
{
    int ret;

#ifdef  CLUSTER
    ret = linalg_lu_solve_pulp_open_cluster(mat, vec, perm, result, dim_M, dim_N);
#else   /* CLUSTER */
    ret = linalg_lu_solve_pulp_open_fc(mat, vec, perm, result, dim_M, dim_N);
#endif  /* CLUSTER */

    return ret;
}
