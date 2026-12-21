# -----------------------------------------------------------------------------
# VARIABLEs
# -----------------------------------------------------------------------------
CURRENT_DIR := $(shell pwd)

SRC_DIR_REL = ../../source/linalg_lu_decomp/ ../../source/matrix_swap_rows ../../source/matrix_memcpy
INC_DIR_REL = ../../include
DATA_DIR_REL = test_data
COMMON_DIR_REL = ../common

SRC_DIR = $(foreach dir, $(SRC_DIR_REL), $(abspath $(CURRENT_DIR)/$(dir)))
INC_DIR = $(abspath $(CURRENT_DIR)/$(INC_DIR_REL))
DATA_DIR = $(abspath $(CURRENT_DIR)/$(DATA_DIR_REL))
COMMON_DIR = $(abspath $(CURRENT_DIR)/$(COMMON_DIR_REL))

APP = linalg-lu-decomp-test
include ../common/arch_select.mk

# Collect only top-level SRC_DIR .c files (the arch implementation is added by add_arch_impl)
SRC_SRCS := $(foreach dir, $(SRC_DIR), $(wildcard $(dir)/*.c))
APP_SRCS := $(SRC_SRCS) $(wildcard $(COMMON_DIR)/*.c)

# Append the appropriate arch implementation
$(call add_arch_impl,linalg_lu_decomp)
$(call add_arch_impl,matrix_swap_rows)
$(call add_arch_impl,matrix_memcpy)

# -----------------------------------------------------------------------------
# FLAGs
# -----------------------------------------------------------------------------
ifdef PRINT_DATA
APP_CFLAGS += -DPRINT_DATA
endif

ifdef STATS
APP_CFLAGS += -DSTATS
endif

ifdef PACKED
APP_CFLAGS += -DPLAY_PACKED
endif

# BF16 does not reach the tolerance on this test: with 8 bits of mantissa the partial pivoting
# picks different rows than the FP32 reference, so the LU factors and the permutation differ
ifeq ($(FORMAT),BF16)
$(warning linalg_lu_decomp is not accurate with FORMAT=BF16: the test is expected to fail)
endif

ifdef ENABLE_LOGGING
APP_CFLAGS += -DENABLE_LOGGING
endif

# -----------------------------------------------------------------------------
# TARGETs
# -----------------------------------------------------------------------------
ifeq ($(TARGET), PULP_OPEN)
include pulp-open/Makefile
else ifeq ($(TARGET), SPATZ)
include spatz/Makefile
else ifeq ($(TARGET), MAGIA)
include magia/Makefile
else
$(error Invalid TARGET: $(TARGET))
endif
