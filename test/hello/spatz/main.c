#include "play.h"
#include "utils.h"

#include "snrt.h"
#include "printf.h"

static void run_test()
{
    hello_world();
}

static int run_test_on_spatz()
{
    run_test();
    return 0;
}

static int test_hello()
{
    int ret;

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("INFO | Running 'hello_world' test on Spatz Cluster with %d Core Compelx\n", NUM_CC);
#endif  /* ENABLE_LOGGING */

    ret = run_test_on_spatz();

    return ret;
}

static int test_kickoff()
{
    int ret;

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("\n##################################### HELLO_WORLD TEST ####################################\n\n");
#endif  /* ENABLE_LOGGING */

    ret = test_hello();

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("\n##########################################################################################\n\n");
#endif  /* ENABLE_LOGGING */

    return ret;
}

int main()
{
    return test_kickoff();
}
