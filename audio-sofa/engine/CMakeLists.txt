# The engine part of the Audio SOFA plugin, a plugin of the engine contract that every app of the plugin links in and that the desktop player loads as a library. The tooling builds the target `haylen-plugin-audio-sofa` against the SDK of the engine, whose target `haylen::native` gives it the headers of the contract. It reads SOFA files with libmysofa, whose HDF5 reader inflates through zlib. Both build here from their pinned release archives, checked by their SHA-256. The engine already links a zlib with the plain names of its functions, so this zlib and libmysofa compile with `Z_PREFIX`, which gives every zlib function the prefix `z_` and keeps the two apart. The table `z_errmsg` has that name in every zlib, so this one takes a name of its own.
cmake_minimum_required(VERSION 3.28...4.4)
project(audio-sofa-engine LANGUAGES C CXX)

include(FetchContent)
include(GenerateExportHeader)

find_package(haylen CONFIG REQUIRED)

FetchContent_Declare(audio-sofa-zlib URL "https://github.com/madler/zlib/releases/download/v1.4/zlib-1.4.tar.gz" URL_HASH SHA256=02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584 SOURCE_SUBDIR none)
FetchContent_Declare(audio-sofa-mysofa URL "https://github.com/hoene/libmysofa/archive/refs/tags/v1.3.5.tar.gz" URL_HASH SHA256=f29508c335c83d8703f943ffc9ca783ac39aca84e851357f13a55af0f8143137 SOURCE_SUBDIR none)
FetchContent_MakeAvailable(audio-sofa-zlib audio-sofa-mysofa)

# Only the inflation of zlib, which the HDF5 reader of libmysofa calls.
set(zlibDir "${audio-sofa-zlib_SOURCE_DIR}")
add_library(haylen-plugin-audio-sofa-zlib STATIC "${zlibDir}/adler32.c" "${zlibDir}/crc32.c" "${zlibDir}/inffast.c" "${zlibDir}/inflate.c" "${zlibDir}/inftrees.c" "${zlibDir}/zutil.c")
target_include_directories(haylen-plugin-audio-sofa-zlib SYSTEM PUBLIC "${zlibDir}")
target_compile_definitions(haylen-plugin-audio-sofa-zlib PUBLIC Z_PREFIX PRIVATE z_errmsg=audio_sofa_z_errmsg)

set(mysofaDir "${audio-sofa-mysofa_SOURCE_DIR}/src")
set(mysofaSources hrtf/reader.c hdf/superblock.c hdf/dataobject.c hdf/btree.c hdf/fractalhead.c hdf/gunzip.c hdf/gcol.c hrtf/check.c hrtf/spherical.c hrtf/lookup.c hrtf/tools.c hrtf/kdtree.c hrtf/neighbors.c hrtf/interpolate.c hrtf/resample.c hrtf/loudness.c hrtf/minphase.c hrtf/easy.c hrtf/cache.c resampler/speex_resampler.c)
list(TRANSFORM mysofaSources PREPEND "${mysofaDir}/")
add_library(haylen-plugin-audio-sofa-mysofa STATIC ${mysofaSources})
set(CPACK_PACKAGE_VERSION_MAJOR 1)
set(CPACK_PACKAGE_VERSION_MINOR 3)
set(CPACK_PACKAGE_VERSION_PATCH 5)
# The library keeps the install folder of the machine that builds it as the place of a file that the plugin never asks for, so the folder stays out of the binary.
block()
  set(CMAKE_INSTALL_PREFIX "")
  configure_file("${mysofaDir}/config.h.in" "${CMAKE_CURRENT_BINARY_DIR}/mysofa/config.h")
endblock()
generate_export_header(haylen-plugin-audio-sofa-mysofa BASE_NAME MYSOFA EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/mysofa/mysofa_export.h" EXPORT_MACRO_NAME MYSOFA_EXPORT STATIC_DEFINE MYSOFA_STATIC)
target_compile_definitions(haylen-plugin-audio-sofa-mysofa PUBLIC MYSOFA_STATIC)
target_include_directories(haylen-plugin-audio-sofa-mysofa SYSTEM PUBLIC "${mysofaDir}/hrtf" "${CMAKE_CURRENT_BINARY_DIR}/mysofa")
target_link_libraries(haylen-plugin-audio-sofa-mysofa PRIVATE haylen-plugin-audio-sofa-zlib)
if(UNIX)
  target_link_libraries(haylen-plugin-audio-sofa-mysofa PRIVATE m)
endif()

# The header of libmysofa that names the byte orders knows no Emscripten, whose C library brings the same functions in its own header.
if(EMSCRIPTEN)
  target_compile_options(haylen-plugin-audio-sofa-mysofa PRIVATE -include endian.h)
  target_compile_definitions(haylen-plugin-audio-sofa-mysofa PRIVATE PORTABLE_ENDIAN_H__)
endif()

foreach(dependency haylen-plugin-audio-sofa-zlib haylen-plugin-audio-sofa-mysofa)
  set_target_properties(${dependency} PROPERTIES C_STANDARD 99 C_VISIBILITY_PRESET hidden POSITION_INDEPENDENT_CODE ON)
endforeach()

add_library(haylen-plugin-audio-sofa AudioSofaEngine.cpp HrtfSet.cpp PackageFile.cpp SofaAsset.cpp SofaType.cpp)
target_link_libraries(haylen-plugin-audio-sofa PRIVATE haylen::native haylen-plugin-audio-sofa-mysofa)
target_compile_features(haylen-plugin-audio-sofa PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-audio-sofa PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
