# Portable Standalone Makefile for Multilingual G2P (Pure C99 + C++20 Wrapper)
CC       ?= gcc
CXX      ?= g++
AR       ?= ar
BUILD    := build

LOCALE_DEFS := \
	-DCONFIG_MG2P_LOCALE_DE_DE=1 \
	-DCONFIG_MG2P_LOCALE_EN_US=1 \
	-DCONFIG_MG2P_LOCALE_ES_ES=1 \
	-DCONFIG_MG2P_LOCALE_FR_FR=1 \
	-DCONFIG_MG2P_LOCALE_IT_IT=1 \
	-DCONFIG_MG2P_LOCALE_PT_BR=1 \
	-DCONFIG_MG2P_LOCALE_TR_TR=1

COMMON_CFLAGS := -std=c99 -O2 -fPIC -Wall -Wextra -Wno-unused-parameter -D_POSIX_C_SOURCE=200809L $(LOCALE_DEFS)
INCLUDES      := -Iinclude -Isrc -Ilang/de_DE

CORE_SRCS := \
	src/mg2p_api.c \
	src/mg2p_locale.c \
	src/mg2p_dictionary.c \
	src/mg2p_dict_binary.c \
	src/mg2p_memory.c \
	src/mg2p_morph.c \
	src/mg2p_normalize.c \
	src/mg2p_phoneme.c \
	src/mg2p_phoneme_parser.c \
	src/mg2p_phonology.c \
	src/mg2p_render.c \
	src/mg2p_rules.c \
	src/mg2p_stress.c

LANG_SRCS := \
	lang/de_DE/de_DE_dict.c \
	lang/de_DE/de_DE_rules_data.c \
	lang/de_DE/de_DE_morphology_data.c \
	lang/de_DE/de_DE_morph_trie.c \
	lang/de_DE/de_DE_ipa.c \
	lang/de_DE/de_DE_phonemes_data.c \
	lang/de_DE/de_DE_normalize.c \
	lang/en_US/en_US_dict.c \
	lang/en_US/en_US_ipa.c \
	lang/en_US/en_US_phonemes_data.c \
	lang/en_US/en_US_normalize.c \
	lang/en_US/en_US_rules.c \
	lang/es_ES/es_ES_dict.c \
	lang/es_ES/es_ES_ipa.c \
	lang/es_ES/es_ES_phonemes_data.c \
	lang/es_ES/es_ES_normalize.c \
	lang/es_ES/es_ES_rules.c \
	lang/fr_FR/fr_FR_pack.c \
	lang/it_IT/it_IT_pack.c \
	lang/pt_BR/pt_BR_pack.c \
	lang/tr_TR/tr_TR_pack.c

LIB_SRCS := $(CORE_SRCS) $(LANG_SRCS)
LIB_OBJS := $(patsubst %.c,$(BUILD)/standalone/%.o,$(LIB_SRCS))
HOST_OBJS := $(patsubst %.c,$(BUILD)/host/%.o,$(LIB_SRCS))

HOST_TESTS := \
	test_dictionary_case \
	test_runtime_bounds \
	test_memory \
	test_phonological_rules \
	test_normalization \
	test_stream \
	test_language_pilot \
	test_multilingual_g2p \
	test_fuzz_and_safety

SANITIZE_FLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer -g -O1

HUFFMAN_LANG_SRCS := $(patsubst lang/de_DE/de_DE_dict.c,lang/de_DE/de_DE_dict_compressed.c,$(LANG_SRCS))
HUFFMAN_OBJS := $(patsubst %.c,$(BUILD)/huffman/%.o,$(CORE_SRCS) $(HUFFMAN_LANG_SRCS))
SAN_OBJS := $(patsubst %.c,$(BUILD)/asan/%.o,$(LIB_SRCS))

.PHONY: all cli eval build_dict lib shared test sanitize huffman-test py-test check clean

all: lib shared cli eval build_dict

lib: $(BUILD)/libmg2p.a

shared: $(BUILD)/libmg2p.so

cli: $(BUILD)/mg2p_cli

eval: $(BUILD)/mg2p_eval

build_dict: $(BUILD)/build_dict

$(BUILD)/standalone/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(COMMON_CFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD)/libmg2p.a: $(LIB_OBJS)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(BUILD)/libmg2p.so: $(LIB_OBJS)
	@mkdir -p $(dir $@)
	$(CC) -shared -o $@ $^

$(BUILD)/mg2p_cli: tools/mg2p_cli.c $(BUILD)/libmg2p.a
	@mkdir -p $(dir $@)
	$(CC) $(COMMON_CFLAGS) $(INCLUDES) $< $(BUILD)/libmg2p.a -o $@

$(BUILD)/mg2p_eval: tools/mg2p_eval.c $(BUILD)/libmg2p.a
	@mkdir -p $(dir $@)
	$(CC) $(COMMON_CFLAGS) $(INCLUDES) $< $(BUILD)/libmg2p.a -lpthread -lm -o $@

$(BUILD)/build_dict: tools/build_dict.c
	@mkdir -p $(dir $@)
	$(CC) $(COMMON_CFLAGS) $< -o $@

$(BUILD)/host/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(COMMON_CFLAGS) -DMG2P_HOST_TEST -Itests/host/include $(INCLUDES) -c $< -o $@

$(BUILD)/host/libc_stubs.o: tests/host/stubs/libc_stubs.c
	@mkdir -p $(dir $@)
	$(CC) $(COMMON_CFLAGS) -DMG2P_HOST_TEST -Itests/host/include $(INCLUDES) -c $< -o $@

$(BUILD)/host/libmg2p_host.a: $(HOST_OBJS) $(BUILD)/host/libc_stubs.o
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(BUILD)/tests/%: tests/host/%.c $(BUILD)/host/libmg2p_host.a
	@mkdir -p $(dir $@)
	$(CC) $(COMMON_CFLAGS) -DMG2P_HOST_TEST -Itests/host/include $(INCLUDES) $< $(BUILD)/host/libmg2p_host.a -lpthread -o $@

$(BUILD)/tests/test_cpp_wrapper: tests/host/test_cpp_wrapper.cpp $(BUILD)/libmg2p.a
	@mkdir -p $(dir $@)
	$(CXX) -std=c++17 -O2 -Wall -Wextra $(LOCALE_DEFS) -Iinclude $< $(BUILD)/libmg2p.a -o $@

test: $(addprefix $(BUILD)/tests/,$(HOST_TESTS)) $(BUILD)/tests/test_cpp_wrapper
	@for t in $(HOST_TESTS) test_cpp_wrapper; do \
		echo "  RUN  $$t"; \
		if [ "$$t" = "test_fuzz_and_safety" ]; then \
			MG2P_QUIET_LOG=1 $(BUILD)/tests/$$t || exit 1; \
		else \
			$(BUILD)/tests/$$t || exit 1; \
		fi; \
	done
	@echo "ALL C99 + C++17 + FUZZ TESTS PASSED"

# ---- AddressSanitizer + UndefinedBehaviorSanitizer (-Werror) ----
$(BUILD)/asan/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(COMMON_CFLAGS) -Werror $(SANITIZE_FLAGS) -DMG2P_HOST_TEST -Itests/host/include $(INCLUDES) -c $< -o $@

$(BUILD)/asan/libc_stubs.o: tests/host/stubs/libc_stubs.c
	@mkdir -p $(dir $@)
	$(CC) $(COMMON_CFLAGS) -Werror $(SANITIZE_FLAGS) -DMG2P_HOST_TEST -Itests/host/include $(INCLUDES) -c $< -o $@

$(BUILD)/asan/libmg2p_asan.a: $(SAN_OBJS) $(BUILD)/asan/libc_stubs.o
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(BUILD)/tests_asan/%: tests/host/%.c $(BUILD)/asan/libmg2p_asan.a
	@mkdir -p $(dir $@)
	$(CC) $(COMMON_CFLAGS) -Werror $(SANITIZE_FLAGS) -DMG2P_HOST_TEST -Itests/host/include $(INCLUDES) $< $(BUILD)/asan/libmg2p_asan.a -lpthread -o $@

$(BUILD)/tests_asan/test_cpp_wrapper: tests/host/test_cpp_wrapper.cpp $(BUILD)/asan/libmg2p_asan.a
	@mkdir -p $(dir $@)
	$(CXX) -std=c++17 -Wall -Wextra -Werror $(SANITIZE_FLAGS) $(LOCALE_DEFS) -Iinclude $< $(BUILD)/asan/libmg2p_asan.a -o $@

sanitize: $(addprefix $(BUILD)/tests_asan/,$(HOST_TESTS)) $(BUILD)/tests_asan/test_cpp_wrapper
	@for t in $(HOST_TESTS) test_cpp_wrapper; do \
		echo "  ASAN/UBSAN  $$t"; \
		if [ "$$t" = "test_fuzz_and_safety" ]; then \
			MG2P_QUIET_LOG=1 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 $(BUILD)/tests_asan/$$t || exit 1; \
		else \
			UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 $(BUILD)/tests_asan/$$t || exit 1; \
		fi; \
	done
	@echo "ALL ASAN + UBSAN + LEAK-SANITIZER CHECKS PASSED"

# ---- Compressed Huffman ROM Mode Verification ----
$(BUILD)/huffman/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(COMMON_CFLAGS) -DCONFIG_MG2P_DICT_HUFFMAN_TRIE=1 -DMG2P_HOST_TEST -Itests/host/include $(INCLUDES) -c $< -o $@

$(BUILD)/huffman/libc_stubs.o: tests/host/stubs/libc_stubs.c
	@mkdir -p $(dir $@)
	$(CC) $(COMMON_CFLAGS) -DCONFIG_MG2P_DICT_HUFFMAN_TRIE=1 -DMG2P_HOST_TEST -Itests/host/include $(INCLUDES) -c $< -o $@

$(BUILD)/huffman/libmg2p_huffman.a: $(HUFFMAN_OBJS) $(BUILD)/huffman/libc_stubs.o
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(BUILD)/tests_huffman/%: tests/host/%.c $(BUILD)/huffman/libmg2p_huffman.a
	@mkdir -p $(dir $@)
	$(CC) $(COMMON_CFLAGS) -DCONFIG_MG2P_DICT_HUFFMAN_TRIE=1 -DMG2P_HOST_TEST -Itests/host/include $(INCLUDES) $< $(BUILD)/huffman/libmg2p_huffman.a -lpthread -o $@

huffman-test: $(addprefix $(BUILD)/tests_huffman/,$(HOST_TESTS))
	@for t in $(HOST_TESTS); do \
		echo "  HUFFMAN  $$t"; \
		if [ "$$t" = "test_fuzz_and_safety" ]; then \
			MG2P_QUIET_LOG=1 $(BUILD)/tests_huffman/$$t || exit 1; \
		else \
			$(BUILD)/tests_huffman/$$t || exit 1; \
		fi; \
	done
	@echo "ALL HUFFMAN COMPRESSED ROM TESTS PASSED"

py-test: shared
	python3 -m unittest -v tests/test_python_bindings.py

check: all test sanitize huffman-test py-test
	@echo "ALL RELEASE VERIFICATION GATES PASSED"

clean:
	rm -rf $(BUILD) build_test
