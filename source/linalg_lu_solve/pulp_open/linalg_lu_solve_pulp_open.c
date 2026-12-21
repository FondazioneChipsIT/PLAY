#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

PI_L1 play_fmt_t *y;

#ifdef  CLUSTER

static inline void barrier()
{
#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif
}

#ifdef PLAY_PACKED

PI_L1 float local_sum[NUM_CORES];

static inline play_fmt_t row_dot(const play_fmt_t * restrict row, const play_fmt_t * restrict vec, const int start, const int end)
{
    const play_fmt_packed_t *a2;
    const play_fmt_packed_t *v2;
    play_fmt_packed_t sum2_1;
    play_fmt_packed_t sum2_2;
    play_fmt_t sum;
    int tot_ops;
    int op;
    int k;

    sum2_1[0] = 0;
    sum2_1[1] = 0;
    sum2_2[0] = 0;
    sum2_2[1] = 0;
    sum = 0;

    k = start;
    if ((k & 1) && (k < end)) {
        sum += row[k] * vec[k];
        k++;
    }

    a2 = (const play_fmt_packed_t *) &row[k];
    v2 = (const play_fmt_packed_t *) &vec[k];
    tot_ops = (end - k) / 4;
    op = 0;

    if (tot_ops > 0) {
        do {
            sum2_1 += a2[0] * v2[0];
            sum2_2 += a2[1] * v2[1];

            a2 += 2;
            v2 += 2;
            op++;
        } while (op < tot_ops);
        k += 4 * tot_ops;
    }

    for (; k < end; k++)
        sum += row[k] * vec[k];

    sum2_1 += sum2_2;
    return sum + sum2_1[0] + sum2_1[1];
}

int linalg_lu_solve_pulp_open_cluster(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec, const int * restrict perm, play_fmt_t * restrict result, const int dim_M, const int dim_N)
{
    int perm_idx;
    play_fmt_t sum;
    int start;
    int block;
    int left;
    int end;
    int id;

    id = pi_core_id();
    if (id == 0)
        y = pmsis_l1_malloc(dim_M * sizeof(play_fmt_t));

    barrier();

    for (int m = 0; m < dim_M; m++) {
        sum = 0;
        perm_idx = perm[m];

        block = m / NUM_CORES;
        left = m % NUM_CORES;
        start = id * block + (id < left ? id : left);
        end = start + block + (id < left ? 1 : 0);

        local_sum[id] = row_dot(&mat[m * dim_N], y, start, end);

        barrier();
        if (id == 0) {
            for (int i = 0; i < NUM_CORES; i++)
                sum += local_sum[i];
            y[m] = vec[perm_idx] - sum;
        }
        barrier();
    }

    for (int m = (dim_M - 1); m >= 0; m--) {
        sum = 0;

        block = (dim_N - (m + 1)) / NUM_CORES;
        left = (dim_N - (m + 1)) % NUM_CORES;
        start = id * block + (id < left ? id : left) + (m + 1);
        end = start + block + (id < left ? 1 : 0);

        local_sum[id] = row_dot(&mat[m * dim_N], result, start, end);

        barrier();
        if (id == 0) {
            for (int i = 0; i < NUM_CORES; i++)
                sum += local_sum[i];
            result[m] = (y[m] - sum) / mat[m * dim_N + m];
        }
        barrier();
    }

    if (id == 0)
        pmsis_l1_malloc_free(y, dim_M * sizeof(play_fmt_t));

    barrier();

    return 0;
}

#else   /* PLAY_PACKED */

/* partial sums, double-buffered by row so that one barrier per row is enough */
PI_L1 float local_sum[2][NUM_CORES];

int linalg_lu_solve_pulp_open_cluster(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec, const int * restrict perm, play_fmt_t * restrict result, const int dim_M, const int dim_N)
{
    play_fmt_t *y_c;
    play_fmt_t *x_c;
    int tot_ops;
    int rem_ops;
    float sum;
    int start;
    int block;
    int left;
    int end;
    int id;
    int op;
    int k;
    int r;

    id = pi_core_id();
    if (id == 0)
        y = pmsis_l1_malloc(2 * NUM_CORES * dim_M * sizeof(play_fmt_t));

    barrier();

    /* Every core computes each y[m] and x[m] itself from the partial sums and keeps them in
     * its own copy: nothing is shared after the barrier, and core 0 also writes the result */
    y_c = y + id * dim_M;
    x_c = y + (NUM_CORES + id) * dim_M;
    r = 0;

    /* Forward substitution (L * y = perm * v) */
    for (int m = 0; m < dim_M; m++) {
        float sum1, sum2;

        block = m / NUM_CORES;
        left = m % NUM_CORES;
        start = id * block + (id < left ? id : left);
        end = start + block + (id < left ? 1 : 0);
        tot_ops = (end - start) / 2;
        rem_ops = (end - start) % 2;
        sum1 = 0;
        sum2 = 0;
        k = start;
        op = 0;

        if (tot_ops != 0) {
            do {
                sum1 += mat[m * dim_N + k] * y_c[k];
                sum2 += mat[m * dim_N + (k + 1)] * y_c[k + 1];

                k += 2;
                op++;
            } while (op < tot_ops);
        }

        if (rem_ops)
            sum1 += mat[m * dim_N + (end - 1)] * y_c[end - 1];

        local_sum[r & 1][id] = sum1 + sum2;
        barrier();

        sum = 0;
        for (int i = 0; i < NUM_CORES; i++)
            sum += local_sum[r & 1][i];
        y_c[m] = vec[perm[m]] - sum;
        r++;
    }

    /* Backward substitution (U * x = y) */
    for (int m = (dim_M - 1); m >= 0; m--) {
        float sum1, sum2;

        block = (dim_N - (m + 1)) / NUM_CORES;
        left = (dim_N - (m + 1)) % NUM_CORES;
        start = id * block + (id < left ? id : left) + (m + 1);
        end = start + block + (id < left ? 1 : 0);
        tot_ops = (end - start) / 2;
        rem_ops = (end - start) % 2;
        sum1 = 0;
        sum2 = 0;
        k = start;
        op = 0;

        if (tot_ops != 0) {
            do {
                sum1 += mat[m * dim_N + k] * x_c[k];
                sum2 += mat[m * dim_N + (k + 1)] * x_c[k + 1];

                k += 2;
                op++;
            } while (op < tot_ops);
        }

        if (rem_ops)
            sum1 += mat[m * dim_N + (end - 1)] * x_c[end - 1];

        local_sum[r & 1][id] = sum1 + sum2;
        barrier();

        sum = 0;
        for (int i = 0; i < NUM_CORES; i++)
            sum += local_sum[r & 1][i];
        x_c[m] = (y_c[m] - sum) / mat[m * dim_N + m];
        if (id == 0)
            result[m] = x_c[m];
        r++;
    }

    barrier();

    if (id == 0)
        pmsis_l1_malloc_free(y, 2 * NUM_CORES * dim_M * sizeof(play_fmt_t));

    barrier();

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
