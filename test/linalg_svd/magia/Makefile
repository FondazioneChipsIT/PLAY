# -----------------------------------------------------------------------------
# CHECKs
# -----------------------------------------------------------------------------
PLATFORM ?= GVSOC

ifeq ($(PLATFORM), GVSOC)
RUNNER_PLATFORM = gvsoc
else
$(error PLATFORM not supported)
endif

ifeq ($(MAGIA_SDK_HOME),)
$(error MAGIA_SDK_HOME is not set)
endif

ifdef USE_CLUSTER
ifdef USE_SPATZ
$(error USE_CLUSTER and USE_SPATZ are mutually exclusive)
endif	# USE_SPATZ
else ifndef USE_SPATZ
$(error Compute unit not selected: set USE_CLUSTER=1 or USE_SPATZ=1)
endif	# USE_CLUSTER

# -----------------------------------------------------------------------------
# FLAGs
# -----------------------------------------------------------------------------
TILES ?= 4	# Default
COMPILER ?= LLVM	# Default

ifdef USE_CLUSTER
COMPUTE_UNIT = cluster
APP_CFLAGS += -DCLUSTER
ifdef NUM_CORES
APP_CFLAGS += -DNUM_CORES=$(NUM_CORES)
else	# NUM_CORES
APP_CFLAGS += -DNUM_CORES=1
endif	# NUM_CORES
else	# USE_CLUSTER
COMPUTE_UNIT = spatz
endif	# USE_CLUSTER

APP_CFLAGS += -DTARGET_IS_MAGIA
APP_CFLAGS += -O3 -g -I$(INC_DIR) -I$(DATA_DIR) -I$(COMMON_DIR) -fno-math-errno -ffast-math

# -----------------------------------------------------------------------------
# VARIABLEs
# -----------------------------------------------------------------------------
MKFILE_PATH := $(abspath $(lastword $(MAKEFILE_LIST)))
MKFILE_DIR := $(dir $(MKFILE_PATH))
SOURCE_DIR := $(abspath $(CURRENT_DIR)/../../source)

APP_SRCS += $(MKFILE_DIR)/main.c

# The kernels run on the compute unit as the tasks of one SDK task binary,
# included by the control core sources through its header magia_task_bin.h.
# linalg_svd has no task of its own: the control core dispatches the tasks of its sub-kernels
TASK_SRCS := $(wildcard $(foreach kernel, $(ARCH_KERNELS), $(SOURCE_DIR)/$(kernel)/magia/task/$(kernel)_magia_$(COMPUTE_UNIT)_task.c))
APP_CFLAGS += $(foreach kernel, $(ARCH_KERNELS), -I$(SOURCE_DIR)/$(kernel)/magia/include)

empty :=
space := $(empty) $(empty)
CMAKE_APP_SRCS := $(subst $(space),;,$(strip $(APP_SRCS)))
CMAKE_TASK_SRCS := $(subst $(space),;,$(strip $(TASK_SRCS)))
CMAKE_APP_CFLAGS := $(subst $(space),;,$(strip $(APP_CFLAGS)))
MAGIA_WORK_DIR := $(MKFILE_DIR)/
MAGIA_BUILD_DIR := $(MKFILE_DIR)/BUILD/
# Name of the SDK task binary and of the control core executable (bin/magia/ is the SDK task output dir)
TEST_NAME := magia_task

# -----------------------------------------------------------------------------
# RULEs
# -----------------------------------------------------------------------------
.PHONY: all build run clean

all: build

build:
	cd $(MAGIA_SDK_HOME) && \
	TEST_NAME=$(TEST_NAME) PRJ_SRCS="$(CMAKE_APP_SRCS)" TASK_SRCS="$(CMAKE_TASK_SRCS)" APP_CFLAGS="$(CMAKE_APP_CFLAGS)" USE_CLUSTER=$(USE_CLUSTER) \
	$(MAKE) build tiles=$(TILES) compiler=$(COMPILER) test=$(TEST_NAME) test_path=$(MAGIA_WORK_DIR) \
		CMAKE_BUILDDIR=$(MAGIA_BUILD_DIR) TEST_BUILD_BINARY_DIR=$(MAGIA_BUILD_DIR)/$(TEST_NAME)

run: build
	cd $(MAGIA_SDK_HOME) && \
	$(MAKE) run tiles=$(TILES) compiler=$(COMPILER) platform=$(RUNNER_PLATFORM) test=$(TEST_NAME) \
		CMAKE_BUILDDIR=$(MAGIA_BUILD_DIR) BIN_ABS_PATH=$(MAGIA_BUILD_DIR)/bin

clean:
	rm -rf $(MAGIA_BUILD_DIR)
