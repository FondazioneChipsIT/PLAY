cmake_minimum_required(VERSION 3.13)

set(TEST_NAME $ENV{TEST_NAME})
set(PRJ_SRCS $ENV{PRJ_SRCS})
set(TASK_SRCS $ENV{TASK_SRCS})
set(APP_CFLAGS $ENV{APP_CFLAGS})
set(USE_CLUSTER $ENV{USE_CLUSTER})

# PRJ_SRCS run on the control core, TASK_SRCS on the compute unit as the task
if(USE_CLUSTER)
    list(APPEND PULP_CFLAGS_DEFINES ${APP_CFLAGS})
    add_pulp_task(
        TEST_NAME ${TEST_NAME}
        TASK_SOURCES ${TASK_SRCS}
        INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_cv32_executable_with_pulp(
        TARGET_NAME ${TEST_NAME}
        SOURCES ${PRJ_SRCS}
        INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
    )
else()
    list(GET TASK_SRCS 0 FIRST_TASK_SRC)
    get_filename_component(FIRST_TASK_NAME ${FIRST_TASK_SRC} NAME_WE)
    list(APPEND SPATZ_TASK_DEFINE ${APP_CFLAGS})
    add_spatz_task(
        TEST_NAME ${TEST_NAME}
        FIRST_TASK_NAME ${FIRST_TASK_NAME}
        TASK_SOURCES ${TASK_SRCS}
        INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_cv32_executable_with_spatz(
        TARGET_NAME ${TEST_NAME}
        SOURCES ${PRJ_SRCS}
        INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
    )
endif()

target_compile_options(${TEST_NAME} PRIVATE ${APP_CFLAGS})
