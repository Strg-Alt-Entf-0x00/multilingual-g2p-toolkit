# Dual-Mode CMakeLists.txt:
#  1) ESP-IDF Component Mode (when ESP_PLATFORM is defined by idf.py)
#  2) Portable Standalone C99/C++20 Library & CLI Mode (Linux, macOS, Windows, ARM, WASM)

set(MG2P_CORE_SRCS
    "src/mg2p_api.c"
    "src/mg2p_locale.c"
    "src/mg2p_dictionary.c"
    "src/mg2p_dict_binary.c"
    "src/mg2p_memory.c"
    "src/mg2p_morph.c"
    "src/mg2p_normalize.c"
    "src/mg2p_phoneme.c"
    "src/mg2p_phoneme_parser.c"
    "src/mg2p_phonology.c"
    "src/mg2p_render.c"
    "src/mg2p_rules.c"
    "src/mg2p_stress.c"
)

if(ESP_PLATFORM)
    set(srcs ${MG2P_CORE_SRCS})

    if(CONFIG_MG2P_LOCALE_DE_DE)
        message(STATUS "mg2p: Adding German (de-DE)")
        list(APPEND srcs
            "lang/de_DE/de_DE_rules_data.c"
            "lang/de_DE/de_DE_morphology_data.c"
            "lang/de_DE/de_DE_morph_trie.c"
            "lang/de_DE/de_DE_ipa.c"
            "lang/de_DE/de_DE_phonemes_data.c"
            "lang/de_DE/de_DE_normalize.c"
        )
        if(CONFIG_MG2P_DICT_HUFFMAN_TRIE)
            list(APPEND srcs "lang/de_DE/de_DE_dict_compressed.c")
        else()
            list(APPEND srcs "lang/de_DE/de_DE_dict.c")
        endif()
    endif()

    if(CONFIG_MG2P_LOCALE_EN_US)
        message(STATUS "mg2p: Adding American English (en-US)")
        list(APPEND srcs
            "lang/en_US/en_US_dict.c"
            "lang/en_US/en_US_ipa.c"
            "lang/en_US/en_US_phonemes_data.c"
            "lang/en_US/en_US_normalize.c"
            "lang/en_US/en_US_rules.c"
        )
    endif()

    if(CONFIG_MG2P_LOCALE_ES_ES)
        message(STATUS "mg2p: Adding Castilian Spanish (es-ES)")
        list(APPEND srcs
            "lang/es_ES/es_ES_dict.c"
            "lang/es_ES/es_ES_ipa.c"
            "lang/es_ES/es_ES_phonemes_data.c"
            "lang/es_ES/es_ES_normalize.c"
            "lang/es_ES/es_ES_rules.c"
        )
    endif()

    if(CONFIG_MG2P_LOCALE_FR_FR)
        message(STATUS "mg2p: Adding Metropolitan French (fr-FR)")
        list(APPEND srcs "lang/fr_FR/fr_FR_pack.c")
    endif()

    if(CONFIG_MG2P_LOCALE_IT_IT)
        message(STATUS "mg2p: Adding Standard Italian (it-IT)")
        list(APPEND srcs "lang/it_IT/it_IT_pack.c")
    endif()

    if(CONFIG_MG2P_LOCALE_PT_BR)
        message(STATUS "mg2p: Adding Brazilian Portuguese (pt-BR)")
        list(APPEND srcs "lang/pt_BR/pt_BR_pack.c")
    endif()

    if(CONFIG_MG2P_LOCALE_TR_TR)
        message(STATUS "mg2p: Adding Standard Turkish (tr-TR)")
        list(APPEND srcs "lang/tr_TR/tr_TR_pack.c")
    endif()

    idf_component_register(
        SRCS
            ${srcs}
        INCLUDE_DIRS
            "include"
        PRIV_INCLUDE_DIRS
            "src"
            "lang/de_DE"
        REQUIRES
            esp_timer
    )
else()
    cmake_minimum_required(VERSION 3.16)
    project(mg2p VERSION 2.1.0 LANGUAGES C CXX)

    set(CMAKE_C_STANDARD 99)
    set(CMAKE_C_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)

    option(MG2P_LOCALE_DE_DE "Enable German (de-DE)" ON)
    option(MG2P_LOCALE_EN_US "Enable American English (en-US)" ON)
    option(MG2P_LOCALE_ES_ES "Enable Castilian Spanish (es-ES)" ON)
    option(MG2P_LOCALE_FR_FR "Enable Metropolitan French (fr-FR)" ON)
    option(MG2P_LOCALE_IT_IT "Enable Standard Italian (it-IT)" ON)
    option(MG2P_LOCALE_PT_BR "Enable Brazilian Portuguese (pt-BR)" ON)
    option(MG2P_LOCALE_TR_TR "Enable Standard Turkish (tr-TR)" ON)
    option(MG2P_DICT_HUFFMAN "Use compressed de-DE dictionary" OFF)
    option(MG2P_BUILD_CLI "Build standalone mg2p_cli executable" ON)
    option(MG2P_BUILD_EVAL "Build standalone mg2p_eval scientific evaluator" ON)

    set(srcs ${MG2P_CORE_SRCS})
    set(defs "")

    if(MG2P_LOCALE_DE_DE)
        list(APPEND defs CONFIG_MG2P_LOCALE_DE_DE=1)
        list(APPEND srcs
            "lang/de_DE/de_DE_rules_data.c"
            "lang/de_DE/de_DE_morphology_data.c"
            "lang/de_DE/de_DE_morph_trie.c"
            "lang/de_DE/de_DE_ipa.c"
            "lang/de_DE/de_DE_phonemes_data.c"
            "lang/de_DE/de_DE_normalize.c"
        )
        if(MG2P_DICT_HUFFMAN)
            list(APPEND defs CONFIG_MG2P_DICT_HUFFMAN_TRIE=1)
            list(APPEND srcs "lang/de_DE/de_DE_dict_compressed.c")
        else()
            list(APPEND srcs "lang/de_DE/de_DE_dict.c")
        endif()
    endif()

    if(MG2P_LOCALE_EN_US)
        list(APPEND defs CONFIG_MG2P_LOCALE_EN_US=1)
        list(APPEND srcs
            "lang/en_US/en_US_dict.c"
            "lang/en_US/en_US_ipa.c"
            "lang/en_US/en_US_phonemes_data.c"
            "lang/en_US/en_US_normalize.c"
            "lang/en_US/en_US_rules.c"
        )
    endif()

    if(MG2P_LOCALE_ES_ES)
        list(APPEND defs CONFIG_MG2P_LOCALE_ES_ES=1)
        list(APPEND srcs
            "lang/es_ES/es_ES_dict.c"
            "lang/es_ES/es_ES_ipa.c"
            "lang/es_ES/es_ES_phonemes_data.c"
            "lang/es_ES/es_ES_normalize.c"
            "lang/es_ES/es_ES_rules.c"
        )
    endif()

    if(MG2P_LOCALE_FR_FR)
        list(APPEND defs CONFIG_MG2P_LOCALE_FR_FR=1)
        list(APPEND srcs "lang/fr_FR/fr_FR_pack.c")
    endif()

    if(MG2P_LOCALE_IT_IT)
        list(APPEND defs CONFIG_MG2P_LOCALE_IT_IT=1)
        list(APPEND srcs "lang/it_IT/it_IT_pack.c")
    endif()

    if(MG2P_LOCALE_PT_BR)
        list(APPEND defs CONFIG_MG2P_LOCALE_PT_BR=1)
        list(APPEND srcs "lang/pt_BR/pt_BR_pack.c")
    endif()

    if(MG2P_LOCALE_TR_TR)
        list(APPEND defs CONFIG_MG2P_LOCALE_TR_TR=1)
        list(APPEND srcs "lang/tr_TR/tr_TR_pack.c")
    endif()

    add_library(mg2p STATIC ${srcs})
    target_include_directories(mg2p
        PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/lang/de_DE"
    )
    target_compile_definitions(mg2p PUBLIC ${defs})

    add_library(mg2p_shared SHARED ${srcs})
    target_include_directories(mg2p_shared
        PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/lang/de_DE"
    )
    target_compile_definitions(mg2p_shared PUBLIC ${defs})
    set_target_properties(mg2p_shared PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)

    if(MG2P_BUILD_CLI)
        add_executable(mg2p_cli "tools/mg2p_cli.c")
        target_link_libraries(mg2p_cli PRIVATE mg2p)
        target_include_directories(mg2p_cli PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    endif()

    if(MG2P_BUILD_EVAL)
        find_package(Threads REQUIRED)
        add_executable(mg2p_eval "tools/mg2p_eval.c")
        target_link_libraries(mg2p_eval PRIVATE mg2p Threads::Threads)
        if(UNIX)
            target_link_libraries(mg2p_eval PRIVATE m)
        endif()
        target_include_directories(mg2p_eval PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    endif()
endif()
