# SPIKE: CMake build of the small-core design on Linux:
#   src/apl + its tests, the APL-only IBus engine, and the settings dialogs.
# Uses distro packages only (abseil, protobuf, googletest, ibus, gtk, wx).
cmake_minimum_required(VERSION 3.24)
project(aplime LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
add_compile_options(-funsigned-char -Wno-sign-compare -Wno-char-subscripts)

set(APLIME_PREFIX "/opt/aplime" CACHE PATH "Install prefix compiled into the engine")
option(APLIME_BUILD_SETUP_WX "Build the wxWidgets settings dialog" ON)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(absl REQUIRED)
# Ubuntu 26.04 ships protobuf 3.21.12, which is too old for
# base/protobuf_util.cc (Reflection::GetStringView), so the default is to fetch
# the version MODULE.bazel pins and build it against the distro abseil.
option(APLIME_SYSTEM_PROTOBUF "Use the distro protobuf" OFF)
if(APLIME_SYSTEM_PROTOBUF)
  find_package(Protobuf REQUIRED)
else()
  include(FetchContent)
  set(protobuf_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(protobuf_INSTALL OFF CACHE BOOL "" FORCE)
  set(protobuf_ABSL_PROVIDER package CACHE STRING "" FORCE)
  FetchContent_Declare(protobuf
    URL https://github.com/protocolbuffers/protobuf/releases/download/v34.1/protobuf-34.1.tar.gz)
  FetchContent_MakeAvailable(protobuf)
  include(${protobuf_SOURCE_DIR}/cmake/protobuf-generate.cmake)
endif()
find_package(GTest REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(IBUS REQUIRED IMPORTED_TARGET ibus-1.0 glib-2.0 gobject-2.0)
pkg_check_modules(GTK3 REQUIRED IMPORTED_TARGET gtk+-3.0)

set(GEN ${CMAKE_CURRENT_BINARY_DIR}/gen)
set(TOOLENV ${CMAKE_COMMAND} -E env PYTHONPATH=${CMAKE_CURRENT_SOURCE_DIR} LANG=C)
file(MAKE_DIRECTORY ${GEN}/apl ${GEN}/base ${GEN}/protocol ${GEN}/unix/ibus)
include_directories(${CMAKE_CURRENT_SOURCE_DIR} ${GEN})

# --- generated files (the Bazel side is mozc_embed_file / mozc_run_build_tool) ---
function(embed_file out var)   # embed_file(<out> <var> [SKIP_UNTIL s] <input>)
  cmake_parse_arguments(A "" "SKIP_UNTIL" "" ${ARGN})
  set(extra)
  if(A_SKIP_UNTIL)
    set(extra "--skip_until=${A_SKIP_UNTIL}")
  endif()
  add_custom_command(OUTPUT ${GEN}/${out}
    COMMAND ${TOOLENV} ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/build_tools/embed_file.py
            --input=${CMAKE_CURRENT_SOURCE_DIR}/${A_UNPARSED_ARGUMENTS} --name=${var}
            --as_string_view ${extra} --output=${GEN}/${out}
    DEPENDS ${A_UNPARSED_ARGUMENTS} build_tools/embed_file.py VERBATIM)
endfunction()
embed_file(apl/en_gb_layout_tsv.inc kEnGbLayoutTsv data/apl/en_GB.tsv)
embed_file(apl/en_us_layout_tsv.inc kEnUsLayoutTsv data/apl/en_US.tsv)
embed_file(unix/ibus/ibus_config_textproto.inc kIbusConfigTextProto
           SKIP_UNTIL "# proto-file:" unix/ibus/ibus_config.textproto)

file(GLOB CONFIG_STREAM_DATA data/preedit/*.tsv data/keymap/*.tsv)
add_custom_command(OUTPUT ${GEN}/base/config_file_stream_data.inc
  COMMAND ${TOOLENV} ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/base/gen_config_file_stream_data.py
          --output=${GEN}/base/config_file_stream_data.inc ${CONFIG_STREAM_DATA}
  DEPENDS ${CONFIG_STREAM_DATA} base/gen_config_file_stream_data.py VERBATIM)

add_custom_command(OUTPUT ${GEN}/base/mozc_version.txt
  COMMAND ${TOOLENV} ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/build_tools/mozc_version.py
          --template_path=${CMAKE_CURRENT_SOURCE_DIR}/version.bzl --target_platform=Linux
          --channel=stable --output=${GEN}/base/mozc_version.txt
  DEPENDS version.bzl build_tools/mozc_version.py VERBATIM)
add_custom_command(OUTPUT ${GEN}/base/version_def.h
  COMMAND ${TOOLENV} ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/build_tools/replace_version.py
          --version_file=${GEN}/base/mozc_version.txt --branding=Mozc
          --input=${CMAKE_CURRENT_SOURCE_DIR}/base/version_def_template.h
          --output=${GEN}/base/version_def.h
  DEPENDS ${GEN}/base/mozc_version.txt base/version_def_template.h VERBATIM)

set(GEN_XML ${TOOLENV} ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/unix/ibus/gen_mozc_xml.py
    --branding=Mozc --server_dir=${APLIME_PREFIX}/lib
    --ibus_mozc_path=${APLIME_PREFIX}/lib/ibus-engine-aplime
    --ibus_mozc_icon_path=${APLIME_PREFIX}/share/ibus-aplime/product_icon.png)
add_custom_command(OUTPUT ${GEN}/unix/ibus/main.h
  COMMAND ${GEN_XML} --output_cpp > ${GEN}/unix/ibus/main.h
  DEPENDS unix/ibus/gen_mozc_xml.py VERBATIM)
add_custom_command(OUTPUT ${GEN}/aplime.xml
  COMMAND ${GEN_XML} > ${GEN}/aplime.xml DEPENDS unix/ibus/gen_mozc_xml.py VERBATIM)

# --- protos ---
add_library(aplime_proto STATIC
  protocol/candidate_window.proto protocol/commands.proto protocol/config.proto
  protocol/engine_builder.proto unix/ibus/ibus_config.proto)
protobuf_generate(TARGET aplime_proto PROTOC_OUT_DIR ${GEN}
                  IMPORT_DIRS ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(aplime_proto PUBLIC protobuf::libprotobuf)

# --- core ---
add_library(aplime_base STATIC
  base/clock.cc base/config_file_stream.cc base/dom_code.cc base/environ.cc
  base/file_stream.cc base/file_util.cc base/hash.cc base/init_mozc.cc
  base/log_file.cc base/mmap.cc base/number_util.cc base/protobuf_util.cc
  base/strings/internal/double_array.cc base/strings/internal/japanese_rules.cc
  base/strings/internal/utf8_internal.cc base/strings/unicode.cc
  base/system_util.cc base/text_normalizer.cc base/util.cc base/version.cc
  base/vlog.cc composer/key_event_util.cc config/config_handler.cc
  ${GEN}/base/config_file_stream_data.inc ${GEN}/base/version_def.h)
target_compile_definitions(aplime_base PRIVATE
  MOZC_DOCUMENT_DIR="${APLIME_PREFIX}/lib/documents"
  MOZC_PROFILE_DIR_NAME="aplime" MOZC_SERVER_DIR="${APLIME_PREFIX}/lib")
target_link_libraries(aplime_base PUBLIC aplime_proto
  absl::flags absl::flags_parse absl::log absl::log_flags absl::log_initialize absl::check
  absl::status absl::statusor absl::strings absl::str_format absl::time
  absl::random_random absl::flat_hash_map absl::flat_hash_set absl::no_destructor
  absl::synchronization absl::span)

add_library(apl STATIC
  apl/default_config.cc apl/layout.cc apl/shift_resolver.cc
  ${GEN}/apl/en_gb_layout_tsv.inc ${GEN}/apl/en_us_layout_tsv.inc)
target_link_libraries(apl PUBLIC aplime_base)

# --- tests ---
enable_testing()
foreach(t default_config layout shift_resolver)
  add_executable(${t}_test apl/${t}_test.cc)
  target_link_libraries(${t}_test PRIVATE apl GTest::gmock GTest::gmock_main)
  add_test(NAME ${t}_test COMMAND ${t}_test)
endforeach()

# --- IBus engine ---
add_executable(ibus-engine-aplime
  unix/ibus/apl_engine.cc unix/ibus/engine_registrar.cc unix/ibus/ibus_config.cc
  unix/ibus/ibus_wrapper.cc unix/ibus/key_event_handler.cc
  unix/ibus/key_translator.cc unix/ibus/main.cc unix/ibus/message_translator.cc
  unix/ibus/path_util.cc
  ${GEN}/unix/ibus/main.h ${GEN}/unix/ibus/ibus_config_textproto.inc ${GEN}/aplime.xml)
target_compile_definitions(ibus-engine-aplime PRIVATE
  MOZC_IBUS_INSTALL_DIR="${APLIME_PREFIX}/share/ibus-aplime")
target_link_libraries(ibus-engine-aplime PRIVATE apl PkgConfig::IBUS)

# --- settings dialogs (spike variants) ---
add_executable(aplime-setup-gtk setup_spike/gtk_c/aplime_setup.c)
target_link_libraries(aplime-setup-gtk PRIVATE PkgConfig::GTK3)
if(APLIME_BUILD_SETUP_WX)
  find_package(wxWidgets REQUIRED COMPONENTS core base)
  include(${wxWidgets_USE_FILE})
  add_executable(aplime-setup-wx WIN32 MACOSX_BUNDLE setup_spike/wx/aplime_setup.cc)
  target_link_libraries(aplime-setup-wx PRIVATE ${wxWidgets_LIBRARIES})
endif()

install(TARGETS ibus-engine-aplime aplime-setup-gtk DESTINATION lib)
install(FILES ${GEN}/aplime.xml DESTINATION share/ibus/component)
install(PROGRAMS setup_spike/gtk_py/ibus-setup-aplime.py DESTINATION libexec)
