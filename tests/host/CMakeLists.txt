cmake_minimum_required(VERSION 3.16)
project(mg2p_host_test C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(CTest)

option(MG2P_HOST_TEST_ALL_LOCALES "Include all 7 rule-first locales" ON)
option(MG2P_HOST_TEST_HUFFMAN "Use the compressed German dictionary" OFF)

if(MSVC)
    add_compile_options(/bigobj)
endif()

add_compile_definitions(MG2P_HOST_TEST CONFIG_MG2P_LOCALE_DE_DE)
if(MG2P_HOST_TEST_ALL_LOCALES)
    add_compile_definitions(
        CONFIG_MG2P_LOCALE_EN_US
        CONFIG_MG2P_LOCALE_ES_ES
        CONFIG_MG2P_LOCALE_FR_FR
        CONFIG_MG2P_LOCALE_IT_IT
        CONFIG_MG2P_LOCALE_PT_BR
        CONFIG_MG2P_LOCALE_TR_TR
    )
endif()
if(MG2P_HOST_TEST_HUFFMAN)
    add_compile_definitions(CONFIG_MG2P_DICT_HUFFMAN_TRIE)
endif()

set(MG2P_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")

include_directories(
    "${MG2P_ROOT}/include"
    "${MG2P_ROOT}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

file(GLOB MG2P_SOURCES
    "${MG2P_ROOT}/src/*.c"
    "${MG2P_ROOT}/lang/de_DE/*.c"
)

if(MG2P_HOST_TEST_ALL_LOCALES)
    file(GLOB MG2P_EXTRA_LOCALES
        "${MG2P_ROOT}/lang/en_US/*.c"
        "${MG2P_ROOT}/lang/es_ES/*.c"
        "${MG2P_ROOT}/lang/fr_FR/*.c"
        "${MG2P_ROOT}/lang/it_IT/*.c"
        "${MG2P_ROOT}/lang/pt_BR/*.c"
        "${MG2P_ROOT}/lang/tr_TR/*.c"
    )
    list(APPEND MG2P_SOURCES ${MG2P_EXTRA_LOCALES})
endif()

if(MG2P_HOST_TEST_HUFFMAN)
    list(REMOVE_ITEM MG2P_SOURCES "${MG2P_ROOT}/lang/de_DE/de_DE_dict.c")
else()
    list(REMOVE_ITEM MG2P_SOURCES "${MG2P_ROOT}/lang/de_DE/de_DE_dict_compressed.c")
endif()

add_library(mg2p STATIC ${MG2P_SOURCES})

function(add_mg2p_test target source test_name)
    add_executable(${target} ${source}
        "${CMAKE_CURRENT_SOURCE_DIR}/stubs/libc_stubs.c")
    target_link_libraries(${target} PRIVATE mg2p)
    add_test(NAME ${test_name} COMMAND ${target})
endfunction()

add_mg2p_test(test_dictionary_case test_dictionary_case.c dictionary_preserves_case_variants)
add_mg2p_test(test_runtime_bounds test_runtime_bounds.c runtime_bounds_and_german_ipa_rendering)
add_mg2p_test(test_memory test_memory.c memory_allocation_fallbacks)
add_mg2p_test(test_phonological_rules test_phonological_rules.c german_phonological_rules)
add_mg2p_test(test_normalization test_normalization.c text_normalization)
add_mg2p_test(test_stream test_stream.c structured_phoneme_stream)

if(MG2P_HOST_TEST_ALL_LOCALES)
    add_mg2p_test(test_language_pilot test_language_pilot.c multilingual_architecture_pilot)
    add_mg2p_test(test_multilingual_g2p test_multilingual_g2p.c multilingual_rule_first_suite)
    add_mg2p_test(test_cpp_wrapper test_cpp_wrapper.cpp cpp17_raii_wrapper)

    if(NOT WIN32)
        find_package(Threads REQUIRED)
        add_executable(test_fuzz_and_safety test_fuzz_and_safety.c
            "${CMAKE_CURRENT_SOURCE_DIR}/stubs/libc_stubs.c")
        target_link_libraries(test_fuzz_and_safety PRIVATE mg2p Threads::Threads)
        add_test(NAME adversarial_fuzz_and_thread_safety COMMAND test_fuzz_and_safety)
        set_tests_properties(adversarial_fuzz_and_thread_safety PROPERTIES
            ENVIRONMENT "MG2P_QUIET_LOG=1")
    endif()
endif()

add_library(mg2p_shared SHARED ${MG2P_SOURCES}
    "${CMAKE_CURRENT_SOURCE_DIR}/stubs/libc_stubs.c")
set_target_properties(mg2p_shared PROPERTIES
    OUTPUT_NAME "mg2p_shared"
    WINDOWS_EXPORT_ALL_SYMBOLS ON
)
