PYTHON ?= python3
.DEFAULT_GOAL := all
CC := /opt/gcc-13.3/bin/gcc
AR ?= ar
BUILD ?= build/native
CPPFLAGS += -Iinclude
NATIVE_FLAGS = -march=native -mtune=native -mbmi2 -fwrapv -fomit-frame-pointer -ffunction-sections -fdata-sections
CFLAGS ?= -O3 -std=c11 -Wall -Wextra -Werror $(NATIVE_FLAGS)
SIMD_FLAGS = -mavx512f -mavx512dq -mavx512vl -mavx512ifma
TEST_LIBS = -lgmp
BLST_ROOT ?= $(ARTIFACT)
GEN_SOURCES = $(wildcard src/generated/r*.c) $(wildcard src/generated/point8*.c) $(wildcard src/generated/jacobian8*.c)
OBJECTS = $(patsubst src/%.c,$(BUILD)/%.o,$(GEN_SOURCES)) $(BUILD)/api.o $(BUILD)/boundary.o $(BUILD)/point8_api.o $(BUILD)/jacobian8_api.o $(BUILD)/jacobian8_add_api.o $(BUILD)/decompress8.o $(BUILD)/subgroup8.o $(BUILD)/hash8.o $(BUILD)/pmul8.o
POINT4_OBJECTS = $(patsubst src/%.c,$(BUILD)/%.o,$(wildcard src/generated/point4*.c)) $(BUILD)/point4_boundary.o $(BUILD)/point4_api.o
FRONTEND4_OBJECTS = $(BUILD)/decompress4.o $(BUILD)/subgroup4.o $(BUILD)/hash4.o $(BUILD)/hash4_boundary.o $(BUILD)/pmul4.o $(BUILD)/pmul4_boundary.o $(BUILD)/weighted_sum4.o
POINT2_OBJECTS = $(patsubst src/%.c,$(BUILD)/%.o,$(wildcard src/generated/point2*.c)) $(BUILD)/point2_boundary.o $(BUILD)/point2_api.o
FRONTEND2_OBJECTS = $(BUILD)/decompress2.o $(BUILD)/subgroup2.o $(BUILD)/hash2.o $(BUILD)/hash2_boundary.o $(BUILD)/pmul2.o $(BUILD)/pmul2_boundary.o $(BUILD)/weighted_sum2.o

POINT1_OBJECTS = $(patsubst src/%.c,$(BUILD)/%.o,$(wildcard src/generated/point1*.c)) $(BUILD)/point1_boundary.o $(patsubst src/%.c,$(BUILD)/%.o,$(wildcard src/point1_api.c))

FRONTEND1_OBJECTS = $(BUILD)/frontend1_compat.o $(BUILD)/subgroup1.o $(BUILD)/pmul1.o $(BUILD)/pmul1_boundary.o $(BUILD)/hash1.o $(BUILD)/hash1_boundary.o
BACKEND_FINAL_OBJECTS = $(BUILD)/eprime_add.o $(BUILD)/weighted_sum8.o $(BUILD)/native_frontend.o
PAIRING_R52_OBJECTS = $(BUILD)/pairing_r52_tower.o $(BUILD)/pairing_r52_layout.o $(BUILD)/pairing_r52_finalexp.o $(BUILD)/pairing_r52_miller.o $(BUILD)/pairing_r52_wide2.o $(BUILD)/pairing_r52_wide4.o $(BUILD)/pairing_r52_wide8.o $(BUILD)/pairing_r52_schedule.o

$(BUILD)/eprime_add.o: src/eprime_add.c src/eprime_internal.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/src_blst $(CFLAGS) -Wno-unused-function -MMD -MP -c $< -o $@
-include $(BUILD)/eprime_add.d

$(BUILD)/weighted_sum8.o: src/weighted_sum8.c src/weighted_sum8_internal.h src/native_transport.h src/pmul8_internal.h include/avxpos4_sum8.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $(SIMD_FLAGS) -MMD -MP -c $< -o $@
-include $(BUILD)/weighted_sum8.d

$(BUILD)/native_frontend.o: src/native_frontend.c src/native_frontend.h src/native_transport.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $(SIMD_FLAGS) -MMD -MP -c $< -o $@
-include $(BUILD)/native_frontend.d

$(BUILD)/test_backend_native: tests/test_backend_native.c tests/pmul8_oracle.h tests/point1_oracle.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: test-backend-native
test-backend-native: $(BUILD)/test_backend_native
	$(BUILD)/test_backend_native

.PHONY: all generate check-generated check-plan check-bounds matrix test test-blst bench clean

all: $(BUILD)/libavxpos4.a $(BUILD)/test_kernels $(BUILD)/bench_kernels

generate:
	$(PYTHON) scripts/gen_kernels.py
	$(PYTHON) scripts/gen_boundary.py
	$(PYTHON) scripts/gen_point8.py
	$(PYTHON) scripts/gen_point8_selection.py
	$(PYTHON) scripts/gen_jacobian8.py
	$(PYTHON) scripts/gen_jacobian8_selection.py
	$(PYTHON) scripts/gen_jacobian8_add.py
	$(PYTHON) scripts/gen_jacobian8_add_selection.py
	$(PYTHON) scripts/gen_point4.py
	$(PYTHON) scripts/gen_point4_boundary.py
	$(PYTHON) scripts/gen_point4_selection.py
	$(PYTHON) scripts/gen_point2.py
	$(PYTHON) scripts/gen_point1.py
	$(PYTHON) scripts/gen_point1_selection.py
	$(PYTHON) scripts/gen_point2_boundary.py
	$(PYTHON) scripts/gen_point2_selection.py
	$(PYTHON) scripts/gen_frontend4.py
	$(PYTHON) scripts/gen_hash4.py
	$(PYTHON) scripts/gen_frontend2.py
	$(PYTHON) scripts/gen_frontend1.py
	$(PYTHON) scripts/gen_hash2.py
	$(PYTHON) scripts/gen_artifact_point8_bench.py
	$(PYTHON) scripts/gen_decompress8.py
	$(PYTHON) scripts/gen_subgroup8.py
	$(PYTHON) scripts/gen_hash8.py
	$(PYTHON) scripts/gen_hash8_vectors.py
	$(PYTHON) scripts/gen_pmul8.py
	$(PYTHON) scripts/gen_verify_data.py
	$(PYTHON) scripts/gen_pairing_r52.py
	$(PYTHON) scripts/gen_pairing_r52_wide.py
	$(PYTHON) scripts/gen_pairing_r52_layout.py
	$(PYTHON) scripts/gen_vms8_route.py --reference $(ARTIFACT_ROOT)/src/aggregate_avx.c

check-generated:
	$(PYTHON) scripts/gen_kernels.py --check
	$(PYTHON) scripts/gen_boundary.py --check
	$(PYTHON) scripts/gen_point8.py --check
	$(PYTHON) scripts/gen_point8_selection.py --check
	$(PYTHON) scripts/gen_jacobian8.py --check
	$(PYTHON) scripts/gen_jacobian8_selection.py --check
	$(PYTHON) scripts/gen_jacobian8_add.py --check
	$(PYTHON) scripts/gen_jacobian8_add_selection.py --check
	$(PYTHON) scripts/gen_point4.py --check
	$(PYTHON) scripts/gen_point4_boundary.py --check
	$(PYTHON) scripts/gen_point4_selection.py --check
	$(PYTHON) scripts/gen_point2.py --check
	$(PYTHON) scripts/gen_point1.py --check
	$(PYTHON) scripts/gen_point1_selection.py --check
	$(PYTHON) scripts/gen_point2_boundary.py --check
	$(PYTHON) scripts/gen_point2_selection.py --check
	$(PYTHON) scripts/gen_frontend4.py --check
	$(PYTHON) scripts/gen_hash4.py --check
	$(PYTHON) scripts/gen_frontend2.py --check
	$(PYTHON) scripts/gen_frontend1.py --check
	$(PYTHON) scripts/gen_hash2.py --check
	$(PYTHON) scripts/gen_artifact_point8_bench.py --check
	$(PYTHON) scripts/gen_decompress8.py --check
	$(PYTHON) scripts/gen_subgroup8.py --check
	$(PYTHON) scripts/gen_hash8.py --check
	$(PYTHON) scripts/gen_hash8_vectors.py --check
	$(PYTHON) scripts/gen_pmul8.py --check
	$(PYTHON) scripts/gen_verify_data.py --check
	$(PYTHON) scripts/gen_pairing_r52.py --check
	$(PYTHON) scripts/gen_pairing_r52_wide.py --check
	$(PYTHON) scripts/gen_pairing_r52_layout.py --check
	$(PYTHON) scripts/gen_vms8_route.py --reference $(ARTIFACT_ROOT)/src/aggregate_avx.c --check

check-plan:
	$(PYTHON) scripts/check_plan.py

matrix:
	$(PYTHON) scripts/matrix.py --summary

check-bounds:
	$(PYTHON) scripts/check_bounds.py

$(BUILD)/generated/%.o: src/generated/%.c include/avxpos4.h include/avxpos4_point8.h include/avxpos4_jacobian8.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SIMD_FLAGS) -c $< -o $@

$(BUILD)/%.o: src/%.c include/avxpos4.h include/avxpos4_point8.h include/avxpos4_jacobian8.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/decompress8.o: src/decompress8.c src/decompress8_internal.h src/generated/decompress8_data.h include/avxpos4_vms8.h include/avxpos4.h src/optimization_config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) $(SIMD_FLAGS) -c $< -o $@

$(BUILD)/subgroup8.o: src/subgroup8.c src/subgroup8_internal.h src/generated/subgroup8_data.h include/avxpos4_vms8.h include/avxpos4_subgroup8.h include/avxpos4_jacobian8.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) $(SIMD_FLAGS) -MMD -MP -c $< -o $@

$(BUILD)/hash8.o: src/hash8.c src/hash8_internal.h src/decompress8_internal.h src/subgroup8_internal.h src/generated/hash8_data.h include/avxpos4_hash8.h src/optimization_config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) $(SIMD_FLAGS) -MMD -MP -c $< -o $@

$(BUILD)/hash8_boundary.o: src/hash8_boundary.c src/hash8_internal.h include/avxpos4_hash8.h include/avxpos4_vms8.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/pmul8.o: src/pmul8.c src/pmul8_internal.h src/generated/pmul8_data.h include/avxpos4_pmul8.h src/optimization_config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SIMD_FLAGS) -MMD -MP -c $< -o $@

$(BUILD)/pmul8_boundary.o: src/pmul8_boundary.c src/generated/pmul8_data.h include/avxpos4_pmul8.h include/avxpos4_vms8.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/aggregate_r52.o: src/aggregate_r52.c src/generated/verify_data.h include/avxpos4_verify.h include/avxpos4_point8.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) $(SIMD_FLAGS) -MMD -MP -c $< -o $@

$(BUILD)/verify.o: src/verify.c src/generated/verify_data.h include/avxpos4_verify.h include/avxpos4_pairing.h include/avxpos4_vms8.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) -MMD -MP -c $< -o $@

-include $(BUILD)/aggregate_r52.d $(BUILD)/verify.d

$(BUILD)/test_kernels: tests/test_kernels.c $(OBJECTS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lgmp -o $@

$(BUILD)/libavxpos4.a: $(OBJECTS) $(POINT4_OBJECTS) $(FRONTEND4_OBJECTS) $(POINT2_OBJECTS) $(FRONTEND2_OBJECTS) $(POINT1_OBJECTS) $(FRONTEND1_OBJECTS) $(BACKEND_FINAL_OBJECTS)
	rm -f $@.tmp
	$(AR) rcs $@.tmp $^
	mv $@.tmp $@

$(BUILD)/bench_kernels: bench/bench_kernels.c $(OBJECTS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -o $@

test: check-plan check-generated check-bounds $(BUILD)/test_kernels
	$(BUILD)/test_kernels

$(BUILD)/test_blst: tests/test_blst.c $(OBJECTS)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) $^ $(BLST_ROOT)/libblst.a -o $@

test-blst: $(BUILD)/test_blst
	$(BUILD)/test_blst

bench: $(BUILD)/bench_kernels
	$(BUILD)/bench_kernels

$(BUILD)/test_point8_fields: tests/test_point8_fields.c $(OBJECTS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lgmp -o $@

$(BUILD)/test_point8: tests/test_point8.c tests/point8_oracle.h $(OBJECTS)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) $(filter %.c %.o,$^) $(BLST_ROOT)/libblst.a -o $@

$(BUILD)/bench_point8: bench/bench_point8.c tests/point8_oracle.h $(OBJECTS)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) $(filter %.c %.o,$^) $(BLST_ROOT)/libblst.a -o $@

.PHONY: test-point8
test-point8: check-generated $(BUILD)/test_point8_fields $(BUILD)/test_point8
	$(PYTHON) scripts/check_point8_bounds.py
	$(BUILD)/test_point8_fields
	$(BUILD)/test_point8

$(BUILD)/test_jacobian8: tests/test_jacobian8.c tests/jacobian8_oracle.h tests/point8_oracle.h $(OBJECTS)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) $(filter %.c %.o,$^) $(BLST_ROOT)/libblst.a -o $@

$(BUILD)/bench_coordinates8: bench/bench_coordinates8.c tests/jacobian8_oracle.h tests/point8_oracle.h $(OBJECTS)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) $(filter %.c %.o,$^) $(BLST_ROOT)/libblst.a -o $@

.PHONY: test-jacobian8
test-jacobian8: check-generated $(BUILD)/test_jacobian8
	$(PYTHON) scripts/check_jacobian8_bounds.py
	$(BUILD)/test_jacobian8

$(BUILD)/test_jacobian8_add: tests/test_jacobian8_add.c tests/jacobian8_oracle.h tests/point8_oracle.h $(OBJECTS)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) $(filter %.c %.o,$^) $(BLST_ROOT)/libblst.a -o $@

.PHONY: test-jacobian8-add
test-jacobian8-add: check-generated $(BUILD)/test_jacobian8_add
	$(PYTHON) scripts/check_jacobian8_add_bounds.py
	$(BUILD)/test_jacobian8_add

$(POINT4_OBJECTS): include/avxpos4_point4.h

$(POINT2_OBJECTS): include/avxpos4_point2.h

$(FRONTEND2_OBJECTS): src/field2_internal.h src/point2_internal.h src/generated/frontend2_data.h src/generated/frontend2_linear.h src/generated/frontend2_power.h src/generated/hash2_data.h include/avxpos4_frontend2.h include/avxpos4_subgroup2.h include/avxpos4_hash2.h include/avxpos4_pmul2.h src/decompress2_internal.h src/subgroup2_internal.h src/hash2_internal.h src/pmul2_internal.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $(SIMD_FLAGS) -MMD -MP -c $(patsubst $(BUILD)/%.o,src/%.c,$@) -o $@

-include $(FRONTEND2_OBJECTS:.o=.d)

$(BUILD)/test_point2_fields: tests/test_point2_fields.c $(POINT2_OBJECTS) $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(POINT2_OBJECTS) $(BUILD)/libavxpos4_vms8.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_point2: tests/test_point2.c tests/point2_oracle.h tests/point8_oracle.h tests/subgroup8_fixtures.h $(POINT2_OBJECTS) $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(POINT2_OBJECTS) $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: test-point2
test-point2: check-generated $(BUILD)/test_point2_fields $(BUILD)/test_point2 $(BUILD)/test_point2_selected
	$(PYTHON) scripts/check_point2_bounds.py
	$(BUILD)/test_point2_fields
	$(BUILD)/test_point2
	$(BUILD)/test_point2_selected

$(BUILD)/test_point2_selected: tests/test_point2_selected.c tests/point2_oracle.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: point2
point2: $(BUILD)/libavxpos4_vms8.a $(BUILD)/bench_point2

$(BUILD)/artifact/point2_adapter.o: bench/artifact_point2.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(SIMD_FLAGS) -w -I$(ARTIFACT_ROOT)/src -I$(ARTIFACT_ROOT)/bindings -MMD -MP -c $< -o $@

-include $(BUILD)/artifact/point2_adapter.d

$(BUILD)/bench_point2: bench/bench_point2.c tests/point2_oracle.h tests/point4_oracle.h tests/point8_oracle.h $(POINT2_OBJECTS) $(BUILD)/artifact/point2_adapter.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(POINT2_OBJECTS) $(BUILD)/artifact/point2_adapter.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_point4_fields: tests/test_point4_fields.c $(POINT4_OBJECTS) $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(POINT4_OBJECTS) $(BUILD)/libavxpos4_vms8.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_point4: tests/test_point4.c tests/point4_oracle.h tests/point8_oracle.h tests/subgroup8_fixtures.h $(POINT4_OBJECTS) $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(POINT4_OBJECTS) $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: test-point4
test-point4: check-generated $(BUILD)/test_point4_fields $(BUILD)/test_point4 $(BUILD)/test_point4_selected
	$(PYTHON) scripts/check_point4_bounds.py
	$(BUILD)/test_point4_fields
	$(BUILD)/test_point4
	$(BUILD)/test_point4_selected

$(BUILD)/test_point4_selected: tests/test_point4_selected.c tests/point4_oracle.h $(POINT4_OBJECTS) $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(POINT4_OBJECTS) $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: point4
point4: $(BUILD)/libavxpos4_vms8.a $(BUILD)/bench_point4

$(FRONTEND4_OBJECTS): include/avxpos4_frontend4.h include/avxpos4_subgroup4.h src/field4_internal.h src/decompress4_internal.h src/subgroup4_internal.h src/generated/frontend4_data.h src/generated/frontend4_linear.h src/generated/frontend4_power.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $(SIMD_FLAGS) -MMD -MP -c src/$(notdir $(@:.o=.c)) -o $@

-include $(FRONTEND4_OBJECTS:.o=.d)

$(BUILD)/hash4.o: src/generated/hash4_data.h src/hash4_internal.h include/avxpos4_hash4.h
$(BUILD)/hash4_boundary.o: src/hash4_internal.h include/avxpos4_hash4.h
$(BUILD)/pmul4.o $(BUILD)/pmul4_boundary.o: src/pmul4_internal.h include/avxpos4_pmul4.h
$(BUILD)/weighted_sum4.o: src/pmul4_internal.h include/avxpos4_pmul4.h

$(BUILD)/test_decompress4: tests/test_decompress4.c tests/point4_oracle.h src/decompress4_internal.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_subgroup4: tests/test_subgroup4.c tests/point4_oracle.h tests/subgroup8_fixtures.h src/subgroup4_internal.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_hash4: tests/test_hash4.c tests/hash4_oracle.h tests/hash8_vectors.h tests/point4_oracle.h tests/subgroup8_fixtures.h src/hash4_internal.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: test-frontend4
test-frontend4: check-generated $(BUILD)/test_decompress4 $(BUILD)/test_subgroup4 $(BUILD)/test_hash4 $(BUILD)/test_pmul4 $(BUILD)/test_weighted_sum4
	$(PYTHON) scripts/check_frontend4_bounds.py
	$(PYTHON) scripts/check_hash4_bounds.py
	$(BUILD)/test_decompress4
	$(BUILD)/test_subgroup4
	$(BUILD)/test_hash4
	$(BUILD)/test_pmul4
	$(BUILD)/test_weighted_sum4

$(BUILD)/test_weighted_sum4: tests/test_weighted_sum4.c tests/pmul4_oracle.h src/pmul4_internal.h $(BUILD)/vms8_prepmul_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prepmul_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_pmul4: tests/test_pmul4.c tests/pmul4_oracle.h tests/point4_oracle.h src/pmul4_internal.h $(BUILD)/vms8_prepmul_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prepmul_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/bench_frontend4: bench/bench_frontend4.c tests/pmul4_oracle.h tests/vms8_fixtures.h $(BUILD)/vms8_prepmul_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prepmul_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/artifact/point4_adapter.o: bench/artifact_point4.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(SIMD_FLAGS) -w -I$(ARTIFACT_ROOT)/src -I$(ARTIFACT_ROOT)/bindings -MMD -MP -c $< -o $@

-include $(BUILD)/artifact/point4_adapter.d

$(BUILD)/bench_point4: bench/bench_point4.c tests/point4_oracle.h tests/point8_oracle.h $(POINT4_OBJECTS) $(BUILD)/artifact/point4_adapter.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(POINT4_OBJECTS) $(BUILD)/artifact/point4_adapter.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

# Compile references into this project's build tree; never mutate the artifact.
ARTIFACT_ROOT ?= $(BLST_ROOT)
ARTIFACT_UNITS = e1batch_avx e2batch_avx fp_8x1_avx fp12_8x1_avx
ARTIFACT_OBJECTS = $(addprefix $(BUILD)/artifact/,$(addsuffix .o,$(ARTIFACT_UNITS))) $(BUILD)/artifact/adapter.o
$(BUILD)/artifact/%.o: $(ARTIFACT_ROOT)/src/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(SIMD_FLAGS) -w -ffunction-sections -fdata-sections -I$(ARTIFACT_ROOT)/bindings -MMD -MP -c $< -o $@

$(BUILD)/artifact/adapter.o: bench/artifact_point8.c bench/artifact_point8.h
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(SIMD_FLAGS) -w -ffunction-sections -fdata-sections -I$(ARTIFACT_ROOT)/bindings -MMD -MP -c $< -o $@

-include $(ARTIFACT_OBJECTS:.o=.d)

$(BUILD)/bench_jacobian8_artifact: bench/bench_jacobian8_artifact.c bench/jacobian8_artifact_entries.h tests/artifact_point8_oracle.h tests/jacobian8_oracle.h tests/point8_oracle.h $(OBJECTS) $(ARTIFACT_OBJECTS)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) $(filter %.c %.o,$^) $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

DECOMP_ARTIFACT_OBJECTS = $(ARTIFACT_OBJECTS) $(BUILD)/artifact/fp_avx_utils.o
-include $(BUILD)/artifact/fp_avx_utils.d

$(BUILD)/test_decompress8: tests/test_decompress8.c tests/point8_oracle.h src/decompress8_internal.h include/avxpos4_vms8.h $(OBJECTS) $(DECOMP_ARTIFACT_OBJECTS)
	$(CC) $(CPPFLAGS) -I$(BLST_ROOT)/bindings $(CFLAGS) $(filter %.c %.o,$^) $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: test-decompress8
test-decompress8: check-generated $(BUILD)/test_decompress8
	$(PYTHON) scripts/check_decompress8_bounds.py
	$(BUILD)/test_decompress8

# All original sources are compiled into this project; no baseline writes.
VMS_REFERENCE_UNITS = fp12_avx fp_2x2_avx fp_4x2_avx fp_8x1_avx fp_avx_utils e2ops_avx e1ops_avx fp12_tower e1batch_avx e1_2x_avx e1_4x_avx e2_2x_avx e2_4x_avx e2batch_avx aggregate_avx fp12_2x_avx fp12_4x2_avx fp12_8x1_avx
VMS_REFERENCE_OBJECTS = $(addprefix $(BUILD)/artifact/,$(addsuffix .o,$(VMS_REFERENCE_UNITS)))
-include $(VMS_REFERENCE_OBJECTS:.o=.d) $(BUILD)/vms8_route.d $(BUILD)/vms8_decode_only_route.d $(BUILD)/vms8_prehash_route.d $(BUILD)/vms8_prepmul_route.d $(BUILD)/subgroup8.d $(BUILD)/hash8.d $(BUILD)/hash8_boundary.d $(BUILD)/pmul8.d $(BUILD)/pmul8_boundary.d

$(BUILD)/vms8_route.o: src/vms8_route.c include/avxpos4_vms8.h src/generated/vms8_aggregate.h src/optimization_config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(ARTIFACT_ROOT)/bindings -I$(ARTIFACT_ROOT)/src $(CFLAGS) $(SIMD_FLAGS) -w -MMD -MP -c $< -o $@

$(BUILD)/vms8_decode_only_route.o: src/vms8_route.c include/avxpos4_vms8.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(ARTIFACT_ROOT)/bindings -I$(ARTIFACT_ROOT)/src $(CFLAGS) $(SIMD_FLAGS) -w -DAVXPOS4_VMS8_DECODE_ONLY -MMD -MP -c $< -o $@

$(BUILD)/vms8_prehash_route.o: src/vms8_route.c include/avxpos4_vms8.h src/generated/vms8_aggregate.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(ARTIFACT_ROOT)/bindings -I$(ARTIFACT_ROOT)/src $(CFLAGS) $(SIMD_FLAGS) -w -DAVXPOS4_VMS8_PREHASH -MMD -MP -c $< -o $@

$(BUILD)/vms8_prepmul_route.o: src/vms8_route.c include/avxpos4_vms8.h src/generated/vms8_aggregate.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(ARTIFACT_ROOT)/bindings -I$(ARTIFACT_ROOT)/src $(CFLAGS) $(SIMD_FLAGS) -w -DAVXPOS4_VMS8_PREPMUL -MMD -MP -c $< -o $@

$(BUILD)/vms8_premiller_route.o: src/vms8_route.c include/avxpos4_vms8.h src/generated/vms8_aggregate.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(ARTIFACT_ROOT)/bindings -I$(ARTIFACT_ROOT)/src $(CFLAGS) $(SIMD_FLAGS) -w -DAVXPOS4_VMS8_PREMILLER -MMD -MP -c $< -o $@

$(BUILD)/pairing.o: src/pairing.c include/avxpos4_pairing.h Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) -MMD -MP -c $< -o $@

$(PAIRING_R52_OBJECTS): $(BUILD)/%.o: src/%.c src/pairing_r52_internal.h src/pairing_r52_field.h src/pairing_r52_wide_impl.h src/generated/pairing_r52_data.h src/generated/pairing_r52_wide_formulas.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $(SIMD_FLAGS) -MMD -MP -c $< -o $@

-include $(PAIRING_R52_OBJECTS:.o=.d)

src/generated/pairing_r52_wide_formulas.h: scripts/gen_pairing_r52_wide.py src/pairing_r52_tower.c src/pairing_r52_miller.c
	$(PYTHON) scripts/gen_pairing_r52_wide.py

$(BUILD)/pairing_r52_layout.o: src/pairing_r52_layout_field.h src/generated/pairing_r52_layout_graphs.h
$(BUILD)/pairing_r52_wide4.o: src/pairing_r52_layout_field.h
src/generated/pairing_r52_layout_graphs.h tests/pairing_r52_split_reference.h: scripts/gen_pairing_r52_layout.py reference/r48_pairing_layout.json
	$(PYTHON) scripts/gen_pairing_r52_layout.py

-include $(BUILD)/pairing.d $(BUILD)/vms8_premiller_route.d

src/generated/vms8_aggregate.h: scripts/gen_vms8_route.py src/vms4_sum_fragment.h src/vms2_sum_fragment.h src/vms8_sum_fragment.h $(ARTIFACT_ROOT)/src/aggregate_avx.c
	$(PYTHON) scripts/gen_vms8_route.py --reference $(ARTIFACT_ROOT)/src/aggregate_avx.c

$(BUILD)/vms4_route.o: src/vms8_route.c src/generated/vms8_aggregate.h include/avxpos4_vms4.h src/optimization_config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(ARTIFACT_ROOT)/bindings -I$(ARTIFACT_ROOT)/src $(CFLAGS) $(SIMD_FLAGS) -w -DAVXPOS4_VMS4_ONLY -MMD -MP -c $< -o $@

$(BUILD)/vms8_prefrontend4_route.o: src/vms8_route.c src/generated/vms8_aggregate.h src/optimization_config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(ARTIFACT_ROOT)/bindings -I$(ARTIFACT_ROOT)/src $(CFLAGS) $(SIMD_FLAGS) -w -DAVXPOS4_VMS8_PREFRONTEND4 -MMD -MP -c $< -o $@

-include $(BUILD)/vms4_route.d $(BUILD)/vms8_prefrontend4_route.d

# Historical stage additions were appended to the measured archive. Preserve
# that member order in clean builds as well, including the linked code layout.
VMS_LIBRARY_OBJECTS = $(filter-out $(BUILD)/subgroup8.o $(BUILD)/hash8.o $(BUILD)/pmul8.o,$(OBJECTS)) \
	$(VMS_REFERENCE_OBJECTS) $(BUILD)/vms8_route.o $(BUILD)/subgroup8.o \
	$(BUILD)/hash8.o $(BUILD)/hash8_boundary.o $(BUILD)/pmul8.o \
	$(BUILD)/pmul8_boundary.o $(BUILD)/pairing.o $(PAIRING_R52_OBJECTS) $(BUILD)/aggregate_r52.o $(BUILD)/verify.o $(POINT4_OBJECTS) $(FRONTEND4_OBJECTS) $(BUILD)/vms4_route.o $(POINT2_OBJECTS) $(FRONTEND2_OBJECTS) $(BUILD)/vms2_route.o $(POINT1_OBJECTS) $(FRONTEND1_OBJECTS) $(BACKEND_FINAL_OBJECTS)
$(BUILD)/libavxpos4_vms8.a: $(VMS_LIBRARY_OBJECTS) Makefile
	rm -f $@.tmp
	$(AR) rcs $@.tmp $(VMS_LIBRARY_OBJECTS)
	mv $@.tmp $@

$(BUILD)/test_vms8: tests/test_vms8.c tests/vms8_fixtures.h tests/point8_oracle.h include/avxpos4_vms8.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -Wl,--wrap=avxpos4_p2s_uncompress_batch8_v8x -Wl,--wrap=avxpos4_p1_affines_groupcheck_batch8 -Wl,--wrap=avxpos4_p2_affines_groupcheck_batch8 -Wl,--wrap=avxpos4_hash_to_g2_8x -Wl,--wrap=avxpos4_p1_affine_pmul8 -Wl,--wrap=avxpos4_p2_affine_pmul8 -Wl,--wrap=avxpos4_miller_loop_n -Wl,--wrap=avxpos4_miller_loop_1 -Wl,--wrap=avxpos4_fp12_finalverify -Wl,--wrap=avxpos4_r52_g2_uncompress8 -Wl,--wrap=avxpos4_r52_g1_jac8_subgroup -Wl,--wrap=avxpos4_r52_g1_pmul8 -Wl,--wrap=avxpos4_r52_g2_jac8_subgroup -Wl,--wrap=avxpos4_r52_g2_pmul8 -o $@

.PHONY: test-vms8
test-vms8: $(BUILD)/test_vms8
	$(BUILD)/test_vms8

$(BUILD)/bench_decompress8: bench/bench_decompress8.c bench/vms8_decode_only.h tests/vms8_fixtures.h include/avxpos4_vms8.h $(BUILD)/vms8_decode_only_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_decode_only_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_subgroup8: tests/test_subgroup8.c tests/subgroup8_fixtures.h tests/jacobian8_oracle.h tests/point8_oracle.h src/subgroup8_internal.h include/avxpos4_subgroup8.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a -lgmp $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: test-subgroup8
test-subgroup8: check-generated $(BUILD)/test_subgroup8
	$(PYTHON) scripts/check_subgroup8_bounds.py
	$(BUILD)/test_subgroup8

$(BUILD)/bench_subgroup8: bench/bench_subgroup8.c bench/vms8_decode_only.h bench/vms8_prehash.h tests/vms8_fixtures.h tests/artifact_point8_oracle.h tests/jacobian8_oracle.h tests/point8_oracle.h include/avxpos4_subgroup8.h $(BUILD)/vms8_decode_only_route.o $(BUILD)/vms8_prehash_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_decode_only_route.o $(BUILD)/vms8_prehash_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_hash8: tests/test_hash8.c tests/hash8_oracle.h tests/hash8_vectors.h tests/subgroup8_fixtures.h src/hash8_internal.h src/decompress8_internal.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a -lgmp $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: test-hash8
test-hash8: check-generated $(BUILD)/test_hash8
	$(PYTHON) scripts/check_hash8_bounds.py
	$(BUILD)/test_hash8

$(BUILD)/bench_hash8: bench/bench_hash8.c bench/vms8_prehash.h bench/vms8_prepmul.h tests/hash8_oracle.h tests/vms8_fixtures.h tests/artifact_point8_oracle.h tests/jacobian8_oracle.h tests/point8_oracle.h src/hash8_internal.h $(BUILD)/vms8_prehash_route.o $(BUILD)/vms8_prepmul_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prehash_route.o $(BUILD)/vms8_prepmul_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

clean:
	rm -rf $(BUILD)

$(BUILD)/test_pmul8: tests/test_pmul8.c tests/pmul8_oracle.h tests/subgroup8_fixtures.h src/pmul8_internal.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a -lgmp $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: test-pmul8
test-pmul8: check-generated $(BUILD)/test_pmul8
	$(PYTHON) scripts/check_pmul8_bounds.py
	$(BUILD)/test_pmul8

$(BUILD)/bench_pmul8: bench/bench_pmul8.c tests/pmul8_oracle.h tests/vms8_fixtures.h bench/vms8_prepmul.h bench/vms8_premiller.h src/pmul8_internal.h $(BUILD)/vms8_prepmul_route.o $(BUILD)/vms8_premiller_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prepmul_route.o $(BUILD)/vms8_premiller_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a -lgmp $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/check_pmul8_timing: bench/check_pmul8_timing.c tests/pmul8_oracle.h src/pmul8_internal.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a -lgmp $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_pairing: tests/test_pairing.c include/avxpos4_pairing.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -pthread -Wl,--gc-sections -Wl,--wrap=blst_fp12_mul -Wl,--wrap=r52_miller_narrow -Wl,--wrap=r52_fp12_final_exp -Wl,--wrap=r52_miller_2 -Wl,--wrap=r52_miller_4 -Wl,--wrap=r52_miller_8 -Wl,--wrap=miller_loop_mav_scheduled_vec -Wl,--wrap=r52_fp12_cyclo_sqr -Wl,--wrap=r52_fp12_cyclo_sqr_n -Wl,--wrap=blst_fp2_inverse -o $@

$(BUILD)/test_pairing_r52: tests/test_pairing_r52.c tests/pairing_r52_split_reference.h src/pairing_r52_layout_field.h src/pairing_r52_internal.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_pairing_r52_wide: tests/test_pairing_r52_wide.c src/pairing_r52_internal.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: test-pairing
test-pairing: check-generated $(BUILD)/test_pairing_r52 $(BUILD)/test_pairing_r52_wide $(BUILD)/test_pairing $(BUILD)/test_pairing_context
	$(BUILD)/test_pairing_r52
	$(BUILD)/test_pairing_r52_wide
	$(BUILD)/test_pairing
	$(BUILD)/test_pairing_context

$(BUILD)/test_pairing_context: tests/test_pairing_context.c tests/vms8_fixtures.h include/avxpos4_pairing.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

# Original R48 symbols remain available for historical controls; opt uses R52.
.PHONY: vms8 vms8-selected test-vms8-selected
vms8: $(BUILD)/libavxpos4_vms8.a
vms8-selected: vms8
test-vms8-selected: test-decompress8 test-subgroup8 test-hash8 test-pmul8 test-pairing test-vms8

# Compile the original C bridge as a read-only reference. Section GC keeps
# only the existing SingleVerify/FAV/public-key aggregation dependencies.
AVXBRIDGE_ROOT = $(ARTIFACT_ROOT)/prysm-develop/crypto/bls/blst/avxbridge
$(BUILD)/artifact/verify_bridge.o: $(AVXBRIDGE_ROOT)/bridge.c $(AVXBRIDGE_ROOT)/bridge.h
	@mkdir -p $(@D)
	$(CC) -D_POSIX_C_SOURCE=200112L -I$(ARTIFACT_ROOT)/bindings $(CFLAGS) $(SIMD_FLAGS) -w -MMD -MP -c $< -o $@
-include $(BUILD)/artifact/verify_bridge.d

$(BUILD)/test_verify: tests/test_verify.c tests/verify_fixtures.h tests/point8_oracle.h include/avxpos4_verify.h $(BUILD)/artifact/verify_bridge.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/artifact/verify_bridge.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -Wl,--wrap=avxpos4_g1_8_add -Wl,--wrap=avxpos4_single_pairing_is_one -Wl,--wrap=r52_miller_2_unmerged -Wl,--wrap=r52_miller_1_fused -Wl,--wrap=r52_miller_narrow -o $@

$(BUILD)/bench_verify: bench/bench_verify.c tests/verify_fixtures.h include/avxpos4_verify.h $(BUILD)/artifact/verify_bridge.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/artifact/verify_bridge.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: verify test-verify bench-verify
verify: $(BUILD)/libavxpos4_vms8.a $(BUILD)/bench_verify
test-verify: check-generated $(BUILD)/test_verify
	$(BUILD)/test_verify
bench-verify: $(BUILD)/bench_verify
	$(BUILD)/bench_verify

$(BUILD)/test_frontend4_vms: tests/test_frontend4_vms.c tests/vms8_fixtures.h include/avxpos4_vms4.h $(BUILD)/vms8_prefrontend4_route.o $(BUILD)/vms8_boundary_control_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prefrontend4_route.o $(BUILD)/vms8_boundary_control_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -Wl,--wrap=avxpos4_p2s_uncompress_batch4_v4x -Wl,--wrap=avxpos4_p1_affines_groupcheck_batch4 -Wl,--wrap=avxpos4_p2_affines_groupcheck_batch4 -Wl,--wrap=avxpos4_hash_to_g2_4x -Wl,--wrap=avxpos4_p1_affine_pmul4 -Wl,--wrap=avxpos4_p2_affine_pmul4 -Wl,--wrap=avxpos4_p2s_uncompress_batch8_v8x -Wl,--wrap=avxpos4_p1_affines_groupcheck_batch8 -Wl,--wrap=avxpos4_p2_affines_groupcheck_batch8 -Wl,--wrap=avxpos4_hash_to_g2_8x -Wl,--wrap=avxpos4_p1_affine_pmul8 -Wl,--wrap=avxpos4_p2_affine_pmul8 -Wl,--wrap=avxpos4_p2_affine_pmul_sum4 -Wl,--wrap=avxpos4_miller_loop_n -Wl,--wrap=avxpos4_fp12_finalverify -o $@

.PHONY: test-vms4
test-vms4: $(BUILD)/test_frontend4_vms
	$(BUILD)/test_frontend4_vms

$(BUILD)/bench_vms4: bench/bench_vms4.c bench/vms8_prefrontend4.h tests/vms8_fixtures.h $(BUILD)/vms8_prefrontend4_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prefrontend4_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: frontend4 vms4
frontend4: $(BUILD)/libavxpos4_vms8.a $(BUILD)/bench_frontend4
vms4: $(BUILD)/libavxpos4_vms8.a $(BUILD)/bench_vms4

# Two-point frontend validation. Explicit objects also support isolated instrumented builds.
$(BUILD)/test_decompress2: tests/test_decompress2.c tests/point2_oracle.h $(FRONTEND2_OBJECTS) $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(FRONTEND2_OBJECTS) $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_subgroup2: tests/test_subgroup2.c tests/point2_oracle.h tests/subgroup8_fixtures.h $(FRONTEND2_OBJECTS) $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(FRONTEND2_OBJECTS) $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_hash2: tests/test_hash2.c tests/hash2_oracle.h $(FRONTEND2_OBJECTS) $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(FRONTEND2_OBJECTS) $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_pmul2: tests/test_pmul2.c tests/pmul2_oracle.h $(BUILD)/vms8_prefrontend2_route.o $(FRONTEND2_OBJECTS) $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) -DAVXPOS4_TEST_FRONTEND2_OLD $< $(BUILD)/vms8_prefrontend2_route.o $(FRONTEND2_OBJECTS) $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_weighted_sum2: tests/test_weighted_sum2.c tests/pmul2_oracle.h $(FRONTEND2_OBJECTS) $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(FRONTEND2_OBJECTS) $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: test-frontend2
test-frontend2: check-generated $(BUILD)/test_decompress2 $(BUILD)/test_subgroup2 $(BUILD)/test_hash2 $(BUILD)/test_pmul2 $(BUILD)/test_weighted_sum2
	$(PYTHON) scripts/check_frontend2_bounds.py
	$(PYTHON) scripts/check_hash2_bounds.py
	$(BUILD)/test_decompress2
	$(BUILD)/test_subgroup2
	$(BUILD)/test_hash2
	$(BUILD)/test_pmul2
	$(BUILD)/test_weighted_sum2

$(BUILD)/vms2_route.o: src/vms8_route.c src/generated/vms8_aggregate.h include/avxpos4_vms2.h src/optimization_config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(ARTIFACT_ROOT)/bindings -I$(ARTIFACT_ROOT)/src $(CFLAGS) $(SIMD_FLAGS) -w -DAVXPOS4_VMS2_ONLY -MMD -MP -c $< -o $@

$(BUILD)/vms8_prefrontend2_route.o: src/vms8_route.c src/generated/vms8_aggregate.h src/optimization_config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(ARTIFACT_ROOT)/bindings -I$(ARTIFACT_ROOT)/src $(CFLAGS) $(SIMD_FLAGS) -w -DAVXPOS4_VMS8_PREFRONTEND2 -MMD -MP -c $< -o $@

-include $(BUILD)/vms2_route.d $(BUILD)/vms8_prefrontend2_route.d

$(BUILD)/test_frontend2_vms: tests/test_frontend2_vms.c tests/vms8_fixtures.h include/avxpos4_vms2.h $(BUILD)/vms8_prefrontend2_route.o $(BUILD)/vms8_boundary_control_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prefrontend2_route.o $(BUILD)/vms8_boundary_control_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -Wl,--wrap=avxpos4_p2s_uncompress_batch4_v4x -Wl,--wrap=avxpos4_p1_affines_groupcheck_batch4 -Wl,--wrap=avxpos4_p2_affines_groupcheck_batch4 -Wl,--wrap=avxpos4_hash_to_g2_4x -Wl,--wrap=avxpos4_p1_affine_pmul4 -Wl,--wrap=avxpos4_p2_affine_pmul4 -Wl,--wrap=avxpos4_p2s_uncompress_batch8_v8x -Wl,--wrap=avxpos4_p1_affines_groupcheck_batch8 -Wl,--wrap=avxpos4_p2_affines_groupcheck_batch8 -Wl,--wrap=avxpos4_hash_to_g2_8x -Wl,--wrap=avxpos4_p1_affine_pmul8 -Wl,--wrap=avxpos4_p2_affine_pmul8 -Wl,--wrap=avxpos4_p2_affine_pmul_sum4 -Wl,--wrap=avxpos4_miller_loop_n -Wl,--wrap=avxpos4_fp12_finalverify -Wl,--wrap=avxpos4_p2s_uncompress_batch2_v2x -Wl,--wrap=avxpos4_p1_affines_groupcheck_batch2 -Wl,--wrap=avxpos4_p2_affines_groupcheck_batch2 -Wl,--wrap=avxpos4_hash_to_g2_2x -Wl,--wrap=avxpos4_p1_affine_pmul2 -Wl,--wrap=avxpos4_p2_affine_pmul2 -Wl,--wrap=avxpos4_p2_affine_pmul_sum2 -o $@

.PHONY: test-vms2
test-vms2: $(BUILD)/test_frontend2_vms
	$(BUILD)/test_frontend2_vms

$(BUILD)/bench_frontend2: bench/bench_frontend2.c tests/pmul2_oracle.h tests/vms8_fixtures.h $(BUILD)/vms8_prefrontend2_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prefrontend2_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/bench_vms2: bench/bench_vms2.c bench/vms8_prefrontend2.h tests/vms8_fixtures.h $(BUILD)/vms8_prefrontend2_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prefrontend2_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: frontend2 vms2
frontend2: $(BUILD)/libavxpos4_vms8.a $(BUILD)/bench_frontend2
vms2: $(BUILD)/libavxpos4_vms8.a $(BUILD)/bench_vms2

# Oracle and fixture dependencies used by the new frontend drivers.
$(BUILD)/test_decompress2 $(BUILD)/test_subgroup2 $(BUILD)/test_hash2 $(BUILD)/test_pmul2 $(BUILD)/test_weighted_sum2: tests/point2_oracle.h tests/point8_oracle.h
$(BUILD)/test_subgroup2 $(BUILD)/test_hash2 $(BUILD)/test_pmul2 $(BUILD)/test_weighted_sum2: tests/subgroup8_fixtures.h
$(BUILD)/test_hash2: tests/hash8_oracle.h tests/hash8_vectors.h
$(BUILD)/test_pmul2 $(BUILD)/test_weighted_sum2 $(BUILD)/bench_frontend2: tests/pmul8_oracle.h
$(BUILD)/test_frontend2_vms: tests/subgroup8_fixtures.h tests/point8_oracle.h

$(POINT1_OBJECTS): include/avxpos4_point1.h

$(BUILD)/test_point1_fields: tests/test_point1_fields.c $(POINT1_OBJECTS) $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(POINT1_OBJECTS) $(BUILD)/libavxpos4_vms8.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_point1: tests/test_point1.c tests/point1_oracle.h tests/point8_oracle.h tests/subgroup8_fixtures.h $(POINT1_OBJECTS) $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(POINT1_OBJECTS) $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: point1 test-point1
point1: $(BUILD)/libavxpos4_vms8.a $(BUILD)/bench_point1
test-point1: check-generated $(BUILD)/test_point1_fields $(BUILD)/test_point1 $(BUILD)/test_point1_selected
	$(PYTHON) scripts/check_point1_bounds.py
	$(BUILD)/test_point1_fields
	$(BUILD)/test_point1
	$(BUILD)/test_point1_selected

$(BUILD)/artifact/point1_adapter.o: bench/artifact_point1.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(SIMD_FLAGS) -w -I$(ARTIFACT_ROOT)/src -I$(ARTIFACT_ROOT)/bindings -MMD -MP -c $< -o $@

-include $(BUILD)/artifact/point1_adapter.d

$(BUILD)/bench_point1: bench/bench_point1.c tests/point1_oracle.h tests/point2_oracle.h tests/point8_oracle.h $(POINT1_OBJECTS) $(BUILD)/artifact/point1_adapter.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(POINT1_OBJECTS) $(BUILD)/artifact/point1_adapter.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(BUILD)/test_point1_selected: tests/test_point1_selected.c tests/point1_oracle.h tests/point8_oracle.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

$(FRONTEND1_OBJECTS): src/frontend1_compat.h src/field1_internal.h src/point1_internal.h src/generated/frontend1_data.h src/generated/frontend1_linear.h include/avxpos4_frontend1.h include/avxpos4_subgroup1.h include/avxpos4_hash1.h include/avxpos4_pmul1.h src/subgroup1_internal.h src/hash1_internal.h src/pmul1_internal.h src/pmul1_config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $(SIMD_FLAGS) -MMD -MP -c $(patsubst $(BUILD)/%.o,src/%.c,$@) -o $@

-include $(FRONTEND1_OBJECTS:.o=.d)

$(BUILD)/test_subgroup1: tests/test_subgroup1.c tests/point1_oracle.h tests/subgroup8_fixtures.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@
$(BUILD)/test_pmul1: tests/test_pmul1.c tests/pmul1_oracle.h tests/point1_oracle.h tests/pmul8_oracle.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@
$(BUILD)/test_hash1: tests/test_hash1.c tests/hash8_oracle.h tests/point1_oracle.h tests/hash8_vectors.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

.PHONY: test-frontend1
test-frontend1: check-generated $(BUILD)/test_subgroup1 $(BUILD)/test_pmul1 $(BUILD)/test_hash1 $(BUILD)/test_frontend1_compat $(BUILD)/test_frontend1_vms
	$(PYTHON) scripts/check_frontend1_bounds.py
	$(BUILD)/test_subgroup1
	$(BUILD)/test_pmul1
	$(BUILD)/test_hash1
	$(BUILD)/test_frontend1_compat
	$(BUILD)/test_frontend1_vms

$(BUILD)/vms8_prefrontend1_route.o: src/vms8_route.c src/generated/vms8_aggregate.h src/optimization_config.h src/frontend1_config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(ARTIFACT_ROOT)/bindings -I$(ARTIFACT_ROOT)/src $(CFLAGS) $(SIMD_FLAGS) -w -DAVXPOS4_VMS8_PREFRONTEND1 -MMD -MP -c $< -o $@
-include $(BUILD)/vms8_prefrontend1_route.d
$(BUILD)/bench_frontend1: bench/bench_frontend1.c bench/vms8_prefrontend1.h tests/pmul1_oracle.h tests/vms8_fixtures.h $(BUILD)/vms8_prefrontend1_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prefrontend1_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@

FRONTEND1_WRAP = -Wl,--wrap=avxpos4_p2s_uncompress_batch2_v2x -Wl,--wrap=avxpos4_p1_affines_groupcheck_batch2 -Wl,--wrap=avxpos4_p2_affines_groupcheck_batch2 -Wl,--wrap=avxpos4_hash_to_g2_2x -Wl,--wrap=avxpos4_p1_affine_pmul2 -Wl,--wrap=avxpos4_p2_affine_pmul2 -Wl,--wrap=avxpos4_p2s_uncompress_batch4_v4x -Wl,--wrap=avxpos4_p1_affines_groupcheck_batch4 -Wl,--wrap=avxpos4_p2_affines_groupcheck_batch4 -Wl,--wrap=avxpos4_hash_to_g2_4x -Wl,--wrap=avxpos4_p1_affine_pmul4 -Wl,--wrap=avxpos4_p2_affine_pmul4 -Wl,--wrap=avxpos4_p2s_uncompress_batch8_v8x -Wl,--wrap=avxpos4_p1_affines_groupcheck_batch8 -Wl,--wrap=avxpos4_p2_affines_groupcheck_batch8 -Wl,--wrap=avxpos4_hash_to_g2_8x -Wl,--wrap=avxpos4_p1_affine_pmul8 -Wl,--wrap=avxpos4_p2_affine_pmul8 -Wl,--wrap=avxpos4_p2_affine_pmul_sum2 -Wl,--wrap=avxpos4_p2_affine_pmul_sum4 -Wl,--wrap=avxpos4_miller_loop_n -Wl,--wrap=avxpos4_fp12_finalverify -Wl,--wrap=blst_p2_uncompress -Wl,--wrap=avxpos4_p1_affine_groupcheck1_compat -Wl,--wrap=avxpos4_p2_affine_groupcheck1_compat -Wl,--wrap=avxpos4_p1_affine_pmul1_compat -Wl,--wrap=avxpos4_p2_affine_pmul1_compat -Wl,--wrap=avxpos4_hash_to_g2_1x -Wl,--wrap=avxpos4_vms_native_frontend -Wl,--wrap=avxpos4_r52_g1_jac1_subgroup -Wl,--wrap=avxpos4_r52_g1_pmul1_mode -Wl,--wrap=avxpos4_r52_g2_jac1_subgroup -Wl,--wrap=avxpos4_r52_g2_pmul1_mode -Wl,--wrap=avxpos4_r52_g2_uncompress2 -Wl,--wrap=avxpos4_r52_g1_jac2_subgroup -Wl,--wrap=avxpos4_r52_g1_pmul2_mode -Wl,--wrap=avxpos4_r52_g2_jac2_subgroup -Wl,--wrap=avxpos4_r52_g2_pmul2_mode -Wl,--wrap=avxpos4_r52_g2_sum2 -Wl,--wrap=avxpos4_r52_g2_uncompress4 -Wl,--wrap=avxpos4_r52_g1_jac4_subgroup -Wl,--wrap=avxpos4_r52_g1_pmul4 -Wl,--wrap=avxpos4_r52_g2_jac4_subgroup -Wl,--wrap=avxpos4_r52_g2_pmul4 -Wl,--wrap=avxpos4_r52_g2_sum4 -Wl,--wrap=avxpos4_r52_g2_uncompress8 -Wl,--wrap=avxpos4_r52_g1_jac8_subgroup -Wl,--wrap=avxpos4_r52_g1_pmul8 -Wl,--wrap=avxpos4_r52_g2_jac8_subgroup -Wl,--wrap=avxpos4_r52_g2_pmul8 -Wl,--wrap=avxpos4_r52_g2_sum8 -Wl,--wrap=avxpos4_p2_affine_pmul_sum8
$(BUILD)/test_frontend1_vms: tests/test_frontend1_vms.c tests/vms8_fixtures.h tests/subgroup8_fixtures.h src/frontend1_config.h $(BUILD)/vms8_prefrontend1_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prefrontend1_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections $(FRONTEND1_WRAP) -o $@
$(BUILD)/test_frontend1_compat: tests/test_frontend1_compat.c tests/point1_oracle.h tests/subgroup8_fixtures.h bench/vms8_prefrontend1.h $(BUILD)/vms8_prefrontend1_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prefrontend1_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@


$(BUILD)/bench_vms1: bench/bench_vms1.c bench/vms8_prefrontend1.h tests/vms8_fixtures.h $(BUILD)/vms8_prefrontend1_route.o $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/vms8_prefrontend1_route.o $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -o $@
.PHONY: frontend1
frontend1: $(BUILD)/libavxpos4.a $(BUILD)/libavxpos4_vms8.a $(BUILD)/bench_frontend1 $(BUILD)/bench_vms1

# Historical width suites exercise their boundary dispatch contracts.
$(BUILD)/vms8_boundary_control_route.o: src/vms8_route.c src/generated/vms8_aggregate.h src/backend_config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -I$(ARTIFACT_ROOT)/bindings -I$(ARTIFACT_ROOT)/src $(CFLAGS) $(SIMD_FLAGS) -w -DAVXPOS4_OPT_STAGE_FUSION=0 -DAVXPOS4_OPT_PMUL_SUM8=0 -DAVXPOS4_OPT_HASH_AFFINE_CHUNK=0 -MMD -MP -c $< -o $@
-include $(BUILD)/vms8_boundary_control_route.d

$(BUILD)/test_aggregate_projective: tests/test_aggregate_projective.c tests/verify_fixtures.h tests/subgroup8_fixtures.h $(BUILD)/libavxpos4_vms8.a
	$(CC) $(CPPFLAGS) -isystem $(BLST_ROOT)/bindings $(CFLAGS) $< $(BUILD)/libavxpos4_vms8.a $(BLST_ROOT)/libblst.a $(TEST_LIBS) -Wl,--gc-sections -Wl,--wrap=malloc -Wl,--wrap=blst_fp_inverse -o $@

.PHONY: test-backend-optimization
test-backend-optimization: $(BUILD)/test_aggregate_projective $(BUILD)/test_hash1
	$(BUILD)/test_aggregate_projective
	$(BUILD)/test_hash1
