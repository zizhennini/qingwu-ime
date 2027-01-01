cmake_minimum_required(VERSION 3.15)
project(qingwu-ime VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(GNUInstallDirs)
include(CTest)
find_package(Python3 COMPONENTS Interpreter REQUIRED)
# The tray test imports Gtk/AppIndicator; a conda python earlier on PATH often
# lacks gi, so prefer the distro interpreter and fall back when absent.
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    # Desktop-pet renderer only; everything else is dependency-free.
    pkg_check_modules(PET_CAT QUIET IMPORTED_TARGET cairo pango pangocairo x11 xi)
endif()
find_program(QINGWU_GTK_PYTHON NAMES python3 PATHS /usr/bin NO_DEFAULT_PATH)
if(NOT QINGWU_GTK_PYTHON)
    set(QINGWU_GTK_PYTHON "${Python3_EXECUTABLE}")
endif()

# The Fcitx 4 SDK is unpacked into .deps/sysroot by scripts/fetch-sdk.sh so a
# build needs no root privileges. On a machine with libfcitx-dev installed
# system-wide, point QINGWU_FCITX_SYSROOT at / instead.
set(QINGWU_FCITX_SYSROOT "${CMAKE_SOURCE_DIR}/.deps/sysroot" CACHE PATH
    "Root containing usr/include/fcitx and the Fcitx 4 link stubs")
set(FCITX4_INCLUDE_DIR "${QINGWU_FCITX_SYSROOT}/usr/include")
set(FCITX4_LIBRARY_DIR "${QINGWU_FCITX_SYSROOT}/usr/lib/${CMAKE_LIBRARY_ARCHITECTURE}")

# ---- Framework selection ----------------------------------------------------
# The project ships the same engine for both input method frameworks. By
# default (AUTO) every addon is built for which the host provides a usable
# SDK: an addon is only built when its framework can be found, so an fcitx5
# machine builds the fcitx5 addon and an fcitx4 machine keeps building the
# fcitx4 one. Force a side with ON/OFF to override detection.
set(QINGWU_ENABLE_FCITX4 "AUTO" CACHE STRING "Build the Fcitx 4 addon: AUTO/ON/OFF")
set(QINGWU_ENABLE_FCITX5 "AUTO" CACHE STRING "Build the Fcitx 5 addon: AUTO/ON/OFF")
set_property(CACHE QINGWU_ENABLE_FCITX4 PROPERTY STRINGS AUTO ON OFF)
set_property(CACHE QINGWU_ENABLE_FCITX5 PROPERTY STRINGS AUTO ON OFF)

# Fcitx 4 detection: headers in the fetched sysroot or on the system.
set(QINGWU_FCITX4_FOUND FALSE)
if(EXISTS "${FCITX4_INCLUDE_DIR}/fcitx/ime.h")
    set(QINGWU_FCITX4_FOUND TRUE)
elseif(EXISTS "/usr/include/fcitx/ime.h")
    set(QINGWU_FCITX4_FOUND TRUE)
    set(FCITX4_INCLUDE_DIR "/usr/include")
    if(NOT EXISTS "${FCITX4_LIBRARY_DIR}")
        set(FCITX4_LIBRARY_DIR "/usr/lib/${CMAKE_LIBRARY_ARCHITECTURE}")
    endif()
endif()

# Fcitx 5 detection: distro dev packages (libfcitx5core-dev) or the same
# fetched sysroot. Old fcitx5 snapshots without CMake package support are
# treated as "not available" so AUTO keeps the Fcitx 4 build on such hosts.
set(QINGWU_FCITX5_SYSROOT "${CMAKE_SOURCE_DIR}/.deps/sysroot" CACHE PATH
    "Root containing usr/include/Fcitx5 (scripts/fetch-sdk.sh)")
if(EXISTS "${QINGWU_FCITX5_SYSROOT}/usr")
    # Make any CMake packages unpacked by fetch-sdk.sh (e.g. Fcitx5Core /
    # Fcitx5Module on hosts without the distro dev packages) discoverable.
    list(APPEND CMAKE_PREFIX_PATH "${QINGWU_FCITX5_SYSROOT}/usr")
endif()
find_package(Fcitx5Core QUIET)
set(QINGWU_FCITX5_FOUND ${Fcitx5Core_FOUND})
# Optional: fcitx5's testfrontend module enables the in-process end-to-end
# test of the fcitx5 addon (tools/qingwu_fcitx5_test.cpp). Fcitx5 5.1 exports
# an imported CMake target; older 5.0 packages ship the addon library and the
# testfrontend/testing headers without Fcitx5ModuleConfig.cmake.
find_package(Fcitx5Module QUIET COMPONENTS TestFrontend)
set(QINGWU_FCITX5_TESTFRONTEND FALSE)
if(TARGET Fcitx5::Module::TestFrontend)
    set(QINGWU_FCITX5_TESTFRONTEND TRUE)
elseif(QINGWU_ENABLE_FCITX5)
    find_library(FCITX5_TESTFRONTEND_LIBRARY
        NAMES testfrontend
        PATHS
            "/usr/lib/${CMAKE_LIBRARY_ARCHITECTURE}/fcitx5"
            "/usr/lib/fcitx5"
            "/usr/local/lib/fcitx5"
        NO_DEFAULT_PATH)
    if(FCITX5_TESTFRONTEND_LIBRARY)
        set(QINGWU_FCITX5_TESTFRONTEND TRUE)
    endif()
endif()

macro(qingwu_resolve_framework OPTION FOUND ERROR_HINT)
    if("${${OPTION}}" STREQUAL "AUTO")
        if(${FOUND})
            set(${OPTION} ON)
        else()
            set(${OPTION} OFF)
        endif()
    elseif(${OPTION} AND NOT ${FOUND})
        message(FATAL_ERROR "${ERROR_HINT}")
    endif()
endmacro()

qingwu_resolve_framework(QINGWU_ENABLE_FCITX4 QINGWU_FCITX4_FOUND
    "QINGWU_ENABLE_FCITX4=ON but Fcitx 4 headers not found. Run: bash scripts/fetch-sdk.sh")
qingwu_resolve_framework(QINGWU_ENABLE_FCITX5 QINGWU_FCITX5_FOUND
    "QINGWU_ENABLE_FCITX5=ON but Fcitx5Core was not found. Install libfcitx5core-dev or run: bash scripts/fetch-sdk.sh")
if(NOT QINGWU_ENABLE_FCITX4 AND NOT QINGWU_ENABLE_FCITX5)
    message(FATAL_ERROR
        "Neither Fcitx 4 nor Fcitx 5 SDK was found.\n"
        "  Fcitx 4: bash scripts/fetch-sdk.sh (or install fcitx-libs-dev)\n"
        "  Fcitx 5: install libfcitx5core-dev libfcitx5config-dev libfcitx5utils-dev")
endif()
message(STATUS "Qingwu IME front ends: Fcitx4=${QINGWU_ENABLE_FCITX4} Fcitx5=${QINGWU_ENABLE_FCITX5}")

# ---- Runtime dictionaries, generated from the upstream SQLite word list ----
set(QINGWU_GENERATED_DATA "${CMAKE_BINARY_DIR}/data")
set(QINGWU_OPENCC_DATA_DIR "${QINGWU_GENERATED_DATA}/opencc")
file(MAKE_DIRECTORY "${QINGWU_OPENCC_DATA_DIR}")
foreach(QINGWU_OPENCC_FILE STCharacters.txt STPhrases.txt)
    configure_file(
        "${CMAKE_SOURCE_DIR}/vendor/data/opencc/${QINGWU_OPENCC_FILE}"
        "${QINGWU_OPENCC_DATA_DIR}/${QINGWU_OPENCC_FILE}"
        COPYONLY)
endforeach()
set(QINGWU_DICT_FILES
    "${QINGWU_GENERATED_DATA}/qingwu.dict.bin"
    "${QINGWU_GENERATED_DATA}/qingwu.initials.bin"
    "${QINGWU_GENERATED_DATA}/qingwu.syllables"
)
# Small curated offline word-bigram table; copied next to the dictionaries so
# the engine can load it from data_dir (and tests use build/data).
configure_file("${CMAKE_SOURCE_DIR}/data/qingwu-bigrams.tsv"
               "${QINGWU_GENERATED_DATA}/qingwu-bigrams.tsv" COPYONLY)
add_custom_command(
    OUTPUT ${QINGWU_DICT_FILES}
    COMMAND ${Python3_EXECUTABLE}
            "${CMAKE_SOURCE_DIR}/scripts/build_dictionary.py"
            --source "${CMAKE_SOURCE_DIR}/vendor/data/pinyin.dict.db.zip"
            --extra "${CMAKE_SOURCE_DIR}/data/qingwu-extra.tsv"
            --extra "${CMAKE_SOURCE_DIR}/data/qingwu-full.tsv.gz"
            --output-dir "${QINGWU_GENERATED_DATA}"
            --quiet
    DEPENDS "${CMAKE_SOURCE_DIR}/scripts/build_dictionary.py"
            "${CMAKE_SOURCE_DIR}/data/qingwu-extra.tsv"
            "${CMAKE_SOURCE_DIR}/data/qingwu-full.tsv.gz"
            "${CMAKE_SOURCE_DIR}/vendor/data/pinyin.dict.db.zip"
    COMMENT "Generating Linux runtime dictionaries from the upstream lexicon"
    VERBATIM
)
add_custom_target(qingwu-dictionaries ALL DEPENDS ${QINGWU_DICT_FILES})

# Shuangpin schemes are installed next to the dictionaries; mirror that layout
# in the build tree so the engine (and ctest) can load them without installing.
add_custom_target(qingwu-schemas ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/vendor/schemas"
            "${QINGWU_GENERATED_DATA}/schemas"
    COMMENT "Copying shuangpin schemas into the build data directory"
)

# ---- Framework-independent engine ----
add_library(qingwu-core STATIC
    src/core/bigram.cpp
    src/core/config.cpp
    src/core/dictionary.cpp
    src/core/pinyin.cpp
    src/core/traditional.cpp
    src/core/toolbox.cpp
    src/core/engine.cpp
    src/core/pet_notify.cpp
    src/core/skin_fx_notify.cpp
)
set_target_properties(qingwu-core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(qingwu-core PUBLIC
    "${CMAKE_SOURCE_DIR}/src"
    "${CMAKE_SOURCE_DIR}/vendor/include"
)
target_compile_options(qingwu-core PRIVATE -Wall -Wextra -Wno-unused-parameter)

# ---- Headless verification tool ----
add_executable(qingwu-query tools/query.cpp)
target_link_libraries(qingwu-query PRIVATE qingwu-core)
add_dependencies(qingwu-query qingwu-dictionaries)

# Reproducible lexicon / sentence ranking evaluation over a versioned corpus.
add_executable(qingwu-eval tools/eval.cpp)
target_link_libraries(qingwu-eval PRIVATE qingwu-core)
target_compile_options(qingwu-eval PRIVATE -Wall -Wextra -Wno-unused-parameter)
add_dependencies(qingwu-eval qingwu-dictionaries)

# Lightweight engine startup / key latency / RSS baseline probe.
add_executable(qingwu-bench tools/bench.cpp)
target_link_libraries(qingwu-bench PRIVATE qingwu-core)
target_compile_options(qingwu-bench PRIVATE -Wall -Wextra -Wno-unused-parameter)
add_dependencies(qingwu-bench qingwu-dictionaries)

# Engine-level regression tests (shuangpin, partial selection, reload, quotes).
add_executable(qingwu-engine-test tools/engine_test.cpp)
target_link_libraries(qingwu-engine-test PRIVATE qingwu-core)
add_dependencies(qingwu-engine-test qingwu-dictionaries qingwu-schemas)

# Desktop-pet event channel: datagram delivery and graceful no-op behavior.
add_executable(qingwu-pet-notify-test tools/pet_notify_test.cpp)
target_link_libraries(qingwu-pet-notify-test PRIVATE qingwu-core)

# 2027 theme effect channel: key/commit + cursor rect datagrams.
add_executable(qingwu-skin-fx-notify-test tools/skin_fx_notify_test.cpp)
target_link_libraries(qingwu-skin-fx-notify-test PRIVATE qingwu-core)

# ---- Desktop pet renderer ----
# KuroCat's MIT-licensed Cairo cat renderer and physics, wrapped in a tiny C
# ABI. The Python pet owns the window, socket, drag and menu; this library only
# turns key events and the pointer into frames.
if(PET_CAT_FOUND)
    add_library(qingwu-pet-cat SHARED src/pet/pet_cat.cpp)
    target_include_directories(qingwu-pet-cat PRIVATE
        "${CMAKE_SOURCE_DIR}/third_party/kurocat")
    target_compile_definitions(qingwu-pet-cat PRIVATE
        QINGWU_PET_DATA_SOURCE="${CMAKE_SOURCE_DIR}/data/pet")
    target_link_libraries(qingwu-pet-cat PRIVATE PkgConfig::PET_CAT pthread)
    set_target_properties(qingwu-pet-cat PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    target_compile_options(qingwu-pet-cat PRIVATE
        -Wall -Wextra -Wno-unused-parameter)
else()
    message(WARNING
        "Cairo/Pango/X11 development files not found; building without the "
        "desktop-pet renderer (libqingwu-pet-cat.so).")
endif()

# ---- Fcitx 4 input method addon ----
if(QINGWU_ENABLE_FCITX4)
    add_library(qingwu-addon MODULE src/fcitx/qingwu_addon.cpp)
    set_target_properties(qingwu-addon PROPERTIES
        PREFIX ""
        OUTPUT_NAME "fcitx-qingwu"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/addon"
    )
    target_include_directories(qingwu-addon SYSTEM PRIVATE
        "${FCITX4_INCLUDE_DIR}"
        "${CMAKE_SOURCE_DIR}/vendor/include"
    )
    target_include_directories(qingwu-addon PRIVATE "${CMAKE_SOURCE_DIR}/src")
    target_compile_definitions(qingwu-addon PRIVATE
        QINGWU_DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/qingwu/data"
    )
    target_link_directories(qingwu-addon PRIVATE "${FCITX4_LIBRARY_DIR}")
    target_link_libraries(qingwu-addon PRIVATE qingwu-core fcitx-core fcitx-config fcitx-utils)
    target_compile_options(qingwu-addon PRIVATE -Wall -Wextra -Wno-unused-parameter
        -fvisibility=hidden)
    add_dependencies(qingwu-addon qingwu-dictionaries)
endif()

# ---- Fcitx 5 input method addon ----
if(QINGWU_ENABLE_FCITX5)
    add_library(qingwu-addon-fcitx5 MODULE src/fcitx5/qingwu_addon.cpp)
    set_target_properties(qingwu-addon-fcitx5 PROPERTIES
        PREFIX ""
        OUTPUT_NAME "libqingwu"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/fcitx5"
    )
    target_include_directories(qingwu-addon-fcitx5 PRIVATE "${CMAKE_SOURCE_DIR}/src")
    target_compile_definitions(qingwu-addon-fcitx5 PRIVATE
        QINGWU_DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/qingwu/data"
    )
    target_link_libraries(qingwu-addon-fcitx5 PRIVATE Fcitx5::Core qingwu-core)
    # Fcitx 5.1.19+ public headers use std::span and require C++20.
    if(Fcitx5Core_VERSION VERSION_GREATER_EQUAL 5.1.19)
        target_compile_features(qingwu-addon-fcitx5 PRIVATE cxx_std_20)
    endif()
    target_compile_options(qingwu-addon-fcitx5 PRIVATE -Wall -Wextra
        -Wno-unused-parameter -fvisibility=hidden)
    add_dependencies(qingwu-addon-fcitx5 qingwu-dictionaries)
endif()

# ---- Tests ----
if(BUILD_TESTING)
    if(QINGWU_ENABLE_FCITX4)
        # ABI contract test: FcitxCandidateWordFree frees strWord/strExtra/priv.
        add_executable(qingwu-candidate-abi-test tools/candidate_abi_test.cpp)
        target_include_directories(qingwu-candidate-abi-test SYSTEM PRIVATE
            "${FCITX4_INCLUDE_DIR}")
        target_include_directories(qingwu-candidate-abi-test PRIVATE
            "${CMAKE_SOURCE_DIR}/src/fcitx")
        target_link_directories(qingwu-candidate-abi-test PRIVATE
            "${FCITX4_LIBRARY_DIR}")
        target_link_libraries(qingwu-candidate-abi-test PRIVATE
            fcitx-core fcitx-config fcitx-utils)
        add_test(NAME fcitx_candidate_abi COMMAND qingwu-candidate-abi-test)
        # On hosts without a system-wide fcitx4 runtime (link-and-test against
        # the fetched sysroot), libfcitx-core's own dependencies must be
        # resolvable too; RUNPATH does not apply to transitive lookups.
        if(NOT EXISTS "/usr/lib/${CMAKE_LIBRARY_ARCHITECTURE}/libfcitx-core.so.0")
            set_tests_properties(fcitx_candidate_abi PROPERTIES ENVIRONMENT
                "LD_LIBRARY_PATH=${FCITX4_LIBRARY_DIR}")
        endif()
    endif()

    add_test(NAME dictionary_pinyin
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys nihao --expect "你好")
    # Reproducible lexicon / sentence ranking evaluation. Every expected target
    # must stay in the first page (top 9), per-case ranks may not get worse than
    # the checked-in baseline, and overall/sentence top-1 floors fail the build
    # on regression. The JSON report is written next to the test binaries.
    add_test(NAME lexicon_eval
        COMMAND qingwu-eval --data "${QINGWU_GENERATED_DATA}"
                --corpus "${CMAKE_SOURCE_DIR}/tests/eval_cases.tsv"
                --baseline "${CMAKE_SOURCE_DIR}/tests/eval_baseline.tsv"
                --require-top 9 --min-top1 0.95
                --min-top1-category sentence=0.93
                --json "${CMAKE_BINARY_DIR}/eval_report.json")
    add_test(NAME bench_smoke
        COMMAND qingwu-bench --data "${QINGWU_GENERATED_DATA}"
                --iterations 1)
    add_test(NAME bench_fuzzy_smoke
        COMMAND qingwu-bench --data "${QINGWU_GENERATED_DATA}"
                --fuzzy 1023 --iterations 1)
    add_test(NAME dictionary_sentence
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys woaini --expect "我爱你")
    # Shuangpin: a separate XDG_CONFIG_HOME keeps the scheme out of the other
    # tests, which run with the default full-pinyin config.
    set(QINGWU_TEST_CONFIG "${CMAKE_BINARY_DIR}/test-config")
    file(MAKE_DIRECTORY "${QINGWU_TEST_CONFIG}/xiaohe/qingwu")
    file(WRITE "${QINGWU_TEST_CONFIG}/xiaohe/qingwu/config.json"
         "{\"shuangpin\": \"xiaohe\"}\n")
    add_test(NAME shuangpin_xiaohe
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys nihc --expect "你好")
    set_tests_properties(shuangpin_xiaohe PROPERTIES ENVIRONMENT
        "XDG_CONFIG_HOME=${QINGWU_TEST_CONFIG}/xiaohe")
    # Fuzzy pinyin: z/zh on, "zongguo" resolves to 中国.
    file(MAKE_DIRECTORY "${QINGWU_TEST_CONFIG}/fuzzy/qingwu")
    file(WRITE "${QINGWU_TEST_CONFIG}/fuzzy/qingwu/config.json"
         "{\"fuzzy\": 1}\n")
    add_test(NAME fuzzy_z_zh
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys zongguo --expect "中国")
    set_tests_properties(fuzzy_z_zh PROPERTIES ENVIRONMENT
        "XDG_CONFIG_HOME=${QINGWU_TEST_CONFIG}/fuzzy")
    # Extended fuzzy groups: f/h (128), ian/iang (256), uan/uang (512).
    file(MAKE_DIRECTORY "${QINGWU_TEST_CONFIG}/fuzzy-ext/qingwu")
    file(WRITE "${QINGWU_TEST_CONFIG}/fuzzy-ext/qingwu/config.json"
         "{\"fuzzy\": 896}\n")
    add_test(NAME fuzzy_f_h
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys heng --expect "风")
    add_test(NAME fuzzy_ian_iang
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys qian --expect "强")
    add_test(NAME fuzzy_uan_uang
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys guan --expect "光")
    set_tests_properties(fuzzy_f_h fuzzy_ian_iang fuzzy_uan_uang PROPERTIES
        ENVIRONMENT "XDG_CONFIG_HOME=${QINGWU_TEST_CONFIG}/fuzzy-ext")
    # Traditional output: preview and commit use OpenCC's character/phrase
    # tables; context-sensitive phrases win over per-character mapping.
    file(MAKE_DIRECTORY "${QINGWU_TEST_CONFIG}/traditional/qingwu")
    file(WRITE "${QINGWU_TEST_CONFIG}/traditional/qingwu/config.json"
         "{\"traditional\": true}\n")
    add_test(NAME traditional_output
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "zhongguo\\S" --expect "中國" --expect-commit "中國")
    add_test(NAME traditional_phrase
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "toufa\\S" --expect "頭髮" --expect-commit "頭髮")
    set_tests_properties(traditional_output traditional_phrase PROPERTIES
        ENVIRONMENT "XDG_CONFIG_HOME=${QINGWU_TEST_CONFIG}/traditional")
    # Quick mode: v1 lists symbols, the digit after v1 selects one.
    add_test(NAME quick_symbols
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "v11" --expect-commit "，")
    # Local toolbox: calculator accepts operators and '=' commits the result;
    # RMB, Unicode and UUID quick codes produce no dictionary frequency data.
    add_test(NAME quick_toolbox_calc
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "vjs12+3*4=" --expect-commit "24")
    add_test(NAME quick_toolbox_rmb
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "vrmb1234.56\\S"
                --expect-commit "壹仟贰佰叁拾肆元伍角陆分")
    add_test(NAME quick_toolbox_unicode
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "vuni4e2d\\S" --expect-commit "中")
    # Take first / last character from the first multi-character candidate.
    add_test(NAME word_char_extract
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "nihao]" --expect-commit "好")
    # Paired punctuation: "(" commits both brackets and moves the caret back;
    # the matching ")" then skips over the closing bracket without a commit.
    add_test(NAME paired_punctuation
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "()" --expect-commit "（）")
    # Regression: selecting a single character while a shuangpin syllable
    # expands to more letters than keys typed used to throw std::out_of_range.
    add_test(NAME shuangpin_partial_select
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "zhzh6" --expect "脏")
    set_tests_properties(shuangpin_partial_select PROPERTIES ENVIRONMENT
        "XDG_CONFIG_HOME=${QINGWU_TEST_CONFIG}/xiaohe")
    add_test(NAME engine_regressions
        COMMAND qingwu-engine-test "${QINGWU_GENERATED_DATA}"
                "${QINGWU_TEST_CONFIG}" "${CMAKE_BINARY_DIR}/test-user")

    add_test(NAME dictionary_initials
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys nh --expect "你好")
    # Mixed pinyin combines full syllables with single-letter initials.
    file(MAKE_DIRECTORY "${QINGWU_TEST_CONFIG}/mixed/qingwu")
    file(WRITE "${QINGWU_TEST_CONFIG}/mixed/qingwu/config.json" "{}\n")
    add_test(NAME dictionary_mixed
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user-mixed"
                --keys wsyige --expect "我是一个")
    set_tests_properties(dictionary_mixed PROPERTIES ENVIRONMENT
        "XDG_CONFIG_HOME=${QINGWU_TEST_CONFIG}/mixed;XDG_DATA_HOME=${CMAKE_BINARY_DIR}/test-data-mixed;QINGWU_CONFIG_NO_RELOAD=1")
    # Prefix range for "sh" is larger than the old 40k scan cap; 说 must stay.
    add_test(NAME dictionary_prefix_wide
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys sh --expect "说")
    add_test(NAME dictionary_extra_qingwu
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys qingwushurufa --expect "青梧输入法")
    add_test(NAME dictionary_full_lexicon
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys zuonvrennan --expect "做女人难")
    # Upstream syllable_ids split "gong" as g:o:n:g, so 办公室 used to be
    # keyed as "bongs"; initials are now re-derived from the character count.
    add_test(NAME initials_resegmented_word
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys bgs --expect "办公室")
    add_test(NAME initials_resegmented_long
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys zhrmghg --expect "中华人民共和国")
    # The opposite upstream failure (tuan for 图案, yin:i:an for 一年) now
    # yields the expected per-character abbreviations as well.
    add_test(NAME initials_merged_syllable
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys yn --expect "一年")
    add_test(NAME backspace_and_commit
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "nihao\\B\\B\\S" --expect "你好")
    add_test(NAME commit_first_candidate
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "nihao\\S" --expect-commit "你好")
    add_test(NAME chinese_punctuation
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "," --expect-commit "，")
    add_test(NAME select_by_digit
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "nihao1" --expect-commit "你好")
    # English mode must emit verbatim ASCII: fcitx's global fcitx-punc module
    # otherwise converts ',' to '，' regardless of the IME's English state.
    add_test(NAME english_mode_punctuation
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "\\T," --expect-commit ",")
    add_test(NAME english_mode_ascii
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "\\Tabc.1" --expect-commit "abc.1")
    add_test(NAME punctuation_round_trip
        COMMAND qingwu-query --data "${QINGWU_GENERATED_DATA}"
                --user "${CMAKE_BINARY_DIR}/test-user"
                --keys "\\T,\\T," --expect-commit ",，")
    # qingwu-config --export/--import: JSON backup of config, phrases and the
    # user dictionary (staged for the next engine start). Runs against a
    # throwaway profile with hot reload disabled.
    add_test(NAME config_backup
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/backup_test.py"
                "${CMAKE_SOURCE_DIR}/scripts/qingwu-config")
    # List/remove/clear learned words, staged for the next engine start.
    add_test(NAME user_dict
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/user_dict_test.py"
                "${CMAKE_SOURCE_DIR}/scripts/qingwu-config")
    # Desktop-pet event channel (datagram delivery, no-op without a pet).
    add_test(NAME pet_notify COMMAND qingwu-pet-notify-test)
    # 2027 theme effect channel (keys/commits + cursor rect, no-op without tray).
    add_test(NAME skin_fx_notify COMMAND qingwu-skin-fx-notify-test)
    # qingwu-2027 effect logic: event parsing, skin gating, placement and
    # headless Cairo frames. Skipped when Gtk/AppIndicator/cairo is unavailable.
    add_test(NAME skin_fx
        COMMAND ${QINGWU_GTK_PYTHON} "${CMAKE_SOURCE_DIR}/tools/skin_fx_test.py"
                "${CMAKE_SOURCE_DIR}/scripts/qingwu-tray")
    set_tests_properties(skin_fx PROPERTIES SKIP_RETURN_CODE 77)
    # Tray light/dark following: pure selection logic, no display server.
    # Skipped (77) where Gtk/AppIndicator typelibs are unavailable.
    add_test(NAME theme_follow
        COMMAND ${QINGWU_GTK_PYTHON} "${CMAKE_SOURCE_DIR}/tools/theme_follow_test.py"
                "${CMAKE_SOURCE_DIR}/scripts/qingwu-tray")
    set_tests_properties(theme_follow PROPERTIES SKIP_RETURN_CODE 77)
    # Theme geometry / DPI scaling / contrast audit for all 13 skins/themes.
    # Read-only; skipped (77) when Pillow is unavailable.
    add_test(NAME theme_audit
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/theme_audit_test.py"
                "${CMAKE_SOURCE_DIR}")
    set_tests_properties(theme_audit PROPERTIES SKIP_RETURN_CODE 77)
    # Desktop pet: renderer binding, key/pointer events, config and socket.
    # Without the Cairo dev packages there is no library to bind, so skip the
    # test instead of referencing a missing target.
    if(TARGET qingwu-pet-cat)
        add_test(NAME pet_ui
            COMMAND ${QINGWU_GTK_PYTHON} "${CMAKE_SOURCE_DIR}/tools/pet_test.py"
                    "${CMAKE_SOURCE_DIR}/scripts/qingwu-pet"
                    "$<TARGET_FILE:qingwu-pet-cat>")
        set_tests_properties(pet_ui PROPERTIES SKIP_RETURN_CODE 77)
    endif()

    if(QINGWU_ENABLE_FCITX5 AND QINGWU_FCITX5_TESTFRONTEND)
        # End-to-end test of the real fcitx5 addon .so inside an in-process
        # fcitx5 Instance, driving keys through fcitx5's own testfrontend
        # addon and asserting commits / panel contents (same approach as
        # fcitx5-chinese-addons' testpinyin).
        file(MAKE_DIRECTORY
            "${CMAKE_BINARY_DIR}/test/fcitx5/addon"
            "${CMAKE_BINARY_DIR}/test/fcitx5/inputmethod")
        configure_file("${CMAKE_SOURCE_DIR}/data/fcitx5-addon-qingwu.conf"
            "${CMAKE_BINARY_DIR}/test/fcitx5/addon/qingwu.conf" COPYONLY)
        configure_file("${CMAKE_SOURCE_DIR}/data/fcitx5-im-qingwu.conf"
            "${CMAKE_BINARY_DIR}/test/fcitx5/inputmethod/qingwu.conf" COPYONLY)
        file(WRITE "${CMAKE_BINARY_DIR}/test/fcitx5/addon/testfrontend.conf"
            "[Addon]\nName=testfrontend\nType=SharedLibrary\n"
            "Library=libtestfrontend\nCategory=Frontend\n")
        # A pass-through "keyboard slot" entry backed by fcitx5's testim addon
        # (system libtestim.so): makes the group a real two-member list so
        # the core trigger keys can deactivate qingwu.
        file(WRITE "${CMAKE_BINARY_DIR}/test/fcitx5/inputmethod/testkb.conf"
            "[InputMethod]\nName=TestKB\nIcon=fcitx\nLabel=T\nLangCode=en\n"
            "Addon=testim\n")
        add_executable(qingwu-fcitx5-test tools/qingwu_fcitx5_test.cpp)
        target_link_libraries(qingwu-fcitx5-test PRIVATE Fcitx5::Core)
        if(TARGET Fcitx5::Module::TestFrontend)
            target_link_libraries(qingwu-fcitx5-test PRIVATE
                Fcitx5::Module::TestFrontend)
        endif()
        if(Fcitx5Core_VERSION VERSION_GREATER_EQUAL 5.1.19)
            target_compile_features(qingwu-fcitx5-test PRIVATE cxx_std_20)
        endif()
        target_include_directories(qingwu-fcitx5-test PRIVATE
            "${CMAKE_SOURCE_DIR}/src")
        target_compile_definitions(qingwu-fcitx5-test PRIVATE
            QINGWU_TEST_DATA_DIR="${CMAKE_BINARY_DIR}/data"
            QINGWU_TEST_BUILD_DIR="${CMAKE_BINARY_DIR}")
        add_dependencies(qingwu-fcitx5-test qingwu-dictionaries qingwu-addon-fcitx5)
        add_test(NAME fcitx5_end_to_end COMMAND qingwu-fcitx5-test)
    endif()
endif()

# ---- Installation ----
if(QINGWU_ENABLE_FCITX4)
    install(TARGETS qingwu-addon LIBRARY
            DESTINATION "${CMAKE_INSTALL_LIBDIR}/fcitx")
    install(FILES "${CMAKE_SOURCE_DIR}/data/fcitx-qingwu.conf"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/fcitx/addon")
    install(FILES "${CMAKE_SOURCE_DIR}/data/qingwu.conf"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/fcitx/inputmethod")
endif()
if(QINGWU_ENABLE_FCITX5)
    # FCITX_INSTALL_ADDONDIR is exported by Fcitx5Core's CMake package
    # (/usr/lib/<triplet>/fcitx5); the addon descriptor and the input method
    # registration follow fcitx5's pkgdata layout.
    install(TARGETS qingwu-addon-fcitx5 LIBRARY
            DESTINATION "${FCITX_INSTALL_ADDONDIR}")
    install(FILES "${CMAKE_SOURCE_DIR}/data/fcitx5-addon-qingwu.conf"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/fcitx5/addon"
            RENAME "qingwu.conf")
    install(FILES "${CMAKE_SOURCE_DIR}/data/fcitx5-im-qingwu.conf"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/fcitx5/inputmethod"
            RENAME "qingwu.conf")
    # 青梧专属应用图标（同一枚透明底「凤羽」的多尺寸版本），供输入法
    # 指示器、桌面环境和「启动器」按 Icon=qingwu 查找。
    install(DIRECTORY "${CMAKE_SOURCE_DIR}/data/icons/hicolor/"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor"
            FILES_MATCHING PATTERN "qingwu.png")
    # 旧版输入法配置里写的 Icon=fcitx-qingwu 仍指向同一枚新图标，升级不破图。
    install(FILES "${CMAKE_SOURCE_DIR}/data/icons/hicolor/24x24/apps/qingwu.png"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/24x24/apps"
            RENAME "fcitx-qingwu.png")
    # Classic-ui themes generated from the Qingjian skins by
    # scripts/generate_fcitx5_themes.py (committed, no Pillow needed).
    install(DIRECTORY "${CMAKE_SOURCE_DIR}/data/fcitx5-themes/"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/fcitx5/themes")
endif()
install(FILES ${QINGWU_DICT_FILES}
        DESTINATION "${CMAKE_INSTALL_DATADIR}/qingwu/data")
install(DIRECTORY "${CMAKE_SOURCE_DIR}/data/pet/"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/qingwu/pet")
install(FILES
            "${CMAKE_SOURCE_DIR}/vendor/data/opencc/STCharacters.txt"
            "${CMAKE_SOURCE_DIR}/vendor/data/opencc/STPhrases.txt"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/qingwu/data/opencc")
install(DIRECTORY "${CMAKE_SOURCE_DIR}/vendor/schemas/"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/qingwu/data/schemas"
        FILES_MATCHING PATTERN "*.json")
install(FILES "${CMAKE_SOURCE_DIR}/data/qingwu-bigrams.tsv"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/qingwu/data")
install(FILES "${CMAKE_SOURCE_DIR}/vendor/data/default.json"
              "${CMAKE_SOURCE_DIR}/vendor/data/punctuation.json"
              "${CMAKE_SOURCE_DIR}/vendor/data/themes.json"
              "${CMAKE_SOURCE_DIR}/vendor/data/english.words.tsv"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/qingwu/data")
# Fcitx4 classic-ui skins ported from the Qingjian project (GPL-3.0-or-later):
# /usr/share/fcitx/skin/<id>/fcitx_skin.conf + PNGs, selectable in fcitx
# appearance settings. Generated by scripts/generate_skin.py, committed so the
# build does not need Pillow.
if(QINGWU_ENABLE_FCITX4)
    install(DIRECTORY "${CMAKE_SOURCE_DIR}/data/skins/"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/fcitx/skin")
endif()
install(PROGRAMS "${CMAKE_SOURCE_DIR}/scripts/qingwu-config"
        DESTINATION "${CMAKE_INSTALL_BINDIR}")# Tray settings daemon (AppIndicator): icon shows only while qingwu is the
# active input method; the menu exposes every config key plus skin switching.
# Works with both fcitx4 and fcitx5 (auto-detected via dbus at startup).
install(PROGRAMS "${CMAKE_SOURCE_DIR}/scripts/qingwu-tray"
        DESTINATION "${CMAKE_INSTALL_BINDIR}")
# Desktop pet: the single black-cat skin, started at login (and toggleable
# from the tray). Events come from the Fcitx 4/5 addons over a Unix datagram
# socket.
install(PROGRAMS "${CMAKE_SOURCE_DIR}/scripts/qingwu-pet"
        DESTINATION "${CMAKE_INSTALL_BINDIR}")
# Optional GNOME Shell pointer bridge: qingwu-pet copies the matching
# legacy/ES-module extension into the user's extension directory on GNOME
# Wayland, where XWayland's pointer query freezes over native Wayland windows.
install(DIRECTORY "${CMAKE_SOURCE_DIR}/data/gnome-shell-extension/"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/qingwu/gnome-shell-extension")
install(FILES "${CMAKE_SOURCE_DIR}/third_party/kurocat/NOTICE.txt"
        DESTINATION "${CMAKE_INSTALL_DOCDIR}" RENAME KUROCAT-NOTICE.txt)
install(FILES "${CMAKE_SOURCE_DIR}/third_party/kurocat/LICENSE"
        DESTINATION "${CMAKE_INSTALL_DOCDIR}" RENAME KUROCAT-LICENSE.txt)
if(PET_CAT_FOUND)
    install(TARGETS qingwu-pet-cat
            LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}/qingwu")
endif()
install(FILES "${CMAKE_SOURCE_DIR}/data/qingwu-pet.desktop"
        DESTINATION "/etc/xdg/autostart")
install(FILES "${CMAKE_SOURCE_DIR}/data/qingwu-tray.desktop"
        DESTINATION "/etc/xdg/autostart")
install(FILES "${CMAKE_SOURCE_DIR}/data/icons/qingwu-tray-cn.png"
              "${CMAKE_SOURCE_DIR}/data/icons/qingwu-tray-en.png"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/qingwu/icons")
install(FILES "${CMAKE_SOURCE_DIR}/README.md"
              "${CMAKE_SOURCE_DIR}/README.en.md"
        DESTINATION "${CMAKE_INSTALL_DOCDIR}")
# GPL-3.0 project: ship the license, notices and the upstream dictionary
# licenses (rime-ice GPL-3.0, Apache-2.0, LGPL, ...) with the binary package.
install(FILES "${CMAKE_SOURCE_DIR}/vendor/licenses/LICENSE"
        DESTINATION "${CMAKE_INSTALL_DOCDIR}" RENAME copyright)
install(FILES "${CMAKE_SOURCE_DIR}/vendor/licenses/NOTICE"
              "${CMAKE_SOURCE_DIR}/vendor/licenses/THIRD_PARTY_NOTICES.txt"
        DESTINATION "${CMAKE_INSTALL_DOCDIR}")
install(DIRECTORY "${CMAKE_SOURCE_DIR}/vendor/licenses/data/"
        DESTINATION "${CMAKE_INSTALL_DOCDIR}/licenses")

# ---- Debian package ----
# Packaging is done by scripts/build-deb.sh via `cmake --install` into a
# staging tree followed by `dpkg-deb -b -Zgzip -z1`. CPack's default xz
# compression takes a very long time on the ~127 MiB binary dictionaries, so
# it is intentionally not used here. packaging/control.in is expanded by that
# script after install, when Installed-Size and the framework dependencies
# (whatever front ends were built) are known.
