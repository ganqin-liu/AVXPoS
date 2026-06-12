
CC = /opt/gcc-13.3/bin/gcc
CFLAGS = -O3 -fomit-frame-pointer -m64 -mbmi2 -fwrapv -mtune=native -march=native -z noexecstack -w
LDFLAGS = -L. -lblst
INCLUDES = -I./bindings

C_SRCS   = src/fp12_avx.c \
           src/fp_2x2_avx.c \
           src/fp_4x2_avx.c \
           src/fp_8x1_avx.c \
           src/fp_avx_utils.c \
           src/e2ops_avx.c \
           src/e1ops_avx.c \
           src/fp12_tower.c \
           src/e1batch_avx.c \
           src/e1_2x_avx.c \
           src/e1_4x_avx.c \
           src/e2_2x_avx.c \
           src/e2_4x_avx.c \
           src/e2batch_avx.c \
           src/aggregate_avx.c \
           src/fp12_2x_avx.c \
           src/fp12_4x2_avx.c \
           src/fp12_8x1_avx.c

ASM_SRCS = src/rdtsc64.S

OBJS = $(C_SRCS:.c=.o) $(ASM_SRCS:.S=.o)
COMMON_OBJS = $(OBJS)
TEST8_SRC = test_avx8x1.c
TEST8_OBJ = $(TEST8_SRC:.c=.o)
MIDLEVEL_BENCH_SRC = test_midlevel_bench.c
MIDLEVEL_BENCH_OBJ = $(MIDLEVEL_BENCH_SRC:.c=.o)
MILLERLOOP_BENCH_SRC = test_millerloop_batch_bench.c
MILLERLOOP_BENCH_OBJ = $(MILLERLOOP_BENCH_SRC:.c=.o)
LOWLEVEL_BENCH_SRC = test_lowlevel_bench.c
LOWLEVEL_BENCH_OBJ = $(LOWLEVEL_BENCH_SRC:.c=.o)
COREVERIFY_ALIGN_BENCH_SRC = test_coreverify_align_bench.c
COREVERIFY_ALIGN_BENCH_OBJ = $(COREVERIFY_ALIGN_BENCH_SRC:.c=.o)
MAV_DUDECT_SRC = test_mav_dudect.c
MAV_DUDECT_OBJ = $(MAV_DUDECT_SRC:.c=.o)
TEST_E1_2X_SRC = test_e1_2x.c
TEST_E1_2X_OBJ = $(TEST_E1_2X_SRC:.c=.o)
TEST_E1_4X_SRC = test_e1_4x.c
TEST_E1_4X_OBJ = $(TEST_E1_4X_SRC:.c=.o)
TEST_E2_2X_SRC = test_e2_2x.c
TEST_E2_2X_OBJ = $(TEST_E2_2X_SRC:.c=.o)
TEST_E2_4X_SRC = test_e2_4x.c
TEST_E2_4X_OBJ = $(TEST_E2_4X_SRC:.c=.o)

TARGET8 = test_avx8x1
MIDLEVEL_BENCH = midlevelbench
MILLERLOOP_BENCH = millerloopbench
LOWLEVEL_BENCH = test_lowlevel_bench
COREVERIFY_ALIGN_BENCH = coreverifyalignbench
MAV_DUDECT = mavdudect
TEST_E1_2X = test_e1_2x
TEST_E1_4X = test_e1_4x
TEST_E2_2X = test_e2_2x
TEST_E2_4X = test_e2_4x

all: $(TARGET8) $(MIDLEVEL_BENCH) $(MILLERLOOP_BENCH) $(LOWLEVEL_BENCH) $(COREVERIFY_ALIGN_BENCH) $(MAV_DUDECT) $(TEST_E1_2X) $(TEST_E1_4X) $(TEST_E2_2X) $(TEST_E2_4X)

$(TARGET8): $(COMMON_OBJS) $(TEST8_OBJ)
	$(CC) $(COMMON_OBJS) $(TEST8_OBJ) $(LDFLAGS) -o $(TARGET8)

$(MIDLEVEL_BENCH): $(COMMON_OBJS) $(MIDLEVEL_BENCH_OBJ)
	$(CC) $(COMMON_OBJS) $(MIDLEVEL_BENCH_OBJ) $(LDFLAGS) -o $(MIDLEVEL_BENCH)

$(MILLERLOOP_BENCH): $(COMMON_OBJS) $(MILLERLOOP_BENCH_OBJ)
	$(CC) $(COMMON_OBJS) $(MILLERLOOP_BENCH_OBJ) $(LDFLAGS) -o $(MILLERLOOP_BENCH)

$(LOWLEVEL_BENCH): $(COMMON_OBJS) $(LOWLEVEL_BENCH_OBJ)
	$(CC) $(COMMON_OBJS) $(LOWLEVEL_BENCH_OBJ) $(LDFLAGS) -o $(LOWLEVEL_BENCH)

$(COREVERIFY_ALIGN_BENCH): $(COMMON_OBJS) $(COREVERIFY_ALIGN_BENCH_OBJ)
	$(CC) $(COMMON_OBJS) $(COREVERIFY_ALIGN_BENCH_OBJ) $(LDFLAGS) -o $(COREVERIFY_ALIGN_BENCH)

$(MAV_DUDECT): $(COMMON_OBJS) $(MAV_DUDECT_OBJ)
	$(CC) $(COMMON_OBJS) $(MAV_DUDECT_OBJ) $(LDFLAGS) -lm -o $(MAV_DUDECT)

$(TEST_E1_2X): $(COMMON_OBJS) $(TEST_E1_2X_OBJ)
	$(CC) $(COMMON_OBJS) $(TEST_E1_2X_OBJ) $(LDFLAGS) -o $(TEST_E1_2X)

$(TEST_E1_4X): $(COMMON_OBJS) $(TEST_E1_4X_OBJ)
	$(CC) $(COMMON_OBJS) $(TEST_E1_4X_OBJ) $(LDFLAGS) -o $(TEST_E1_4X)

$(TEST_E2_2X): $(COMMON_OBJS) $(TEST_E2_2X_OBJ)
	$(CC) $(COMMON_OBJS) $(TEST_E2_2X_OBJ) $(LDFLAGS) -o $(TEST_E2_2X)

$(TEST_E2_4X): $(COMMON_OBJS) $(TEST_E2_4X_OBJ)
	$(CC) $(COMMON_OBJS) $(TEST_E2_4X_OBJ) $(LDFLAGS) -o $(TEST_E2_4X)

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS) $(TEST8_OBJ) $(MIDLEVEL_BENCH_OBJ) $(MILLERLOOP_BENCH_OBJ) $(LOWLEVEL_BENCH_OBJ) $(COREVERIFY_ALIGN_BENCH_OBJ) $(MAV_DUDECT_OBJ) $(TEST_E1_2X_OBJ) $(TEST_E1_4X_OBJ) $(TEST_E2_2X_OBJ) $(TEST_E2_4X_OBJ) $(TARGET8) $(MIDLEVEL_BENCH) $(MILLERLOOP_BENCH) $(LOWLEVEL_BENCH) $(COREVERIFY_ALIGN_BENCH) $(MAV_DUDECT) $(TEST_E1_2X) $(TEST_E1_4X) $(TEST_E2_2X) $(TEST_E2_4X)

.PHONY: all clean
