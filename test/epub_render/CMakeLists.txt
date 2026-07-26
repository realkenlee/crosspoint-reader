# Standalone CMake project (not folded into test/CMakeLists.txt's gtest
# suite — this is a CLI tool, not a test, and has no reason to fetch
# googletest or run under `pio run -t unit-tests`). Build directly:
#   cmake -S test/epub_render -B build/epub_render -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/epub_render
cmake_minimum_required(VERSION 3.16)
project(epub_render CXX C)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")

# Renders a chapter of a real EPUB using CrossPoint's actual layout/pagination
# code (ChapterHtmlSlimParser -> Page -> TextBlock, driving the real
# GfxRenderer), against host stand-ins for the ESP32 hardware layer
# (Arduino/HalStorage/HalDisplay). Text-only for v1: image decoding needs
# Arduino's FS.h + zlib internals the stubs/ dir doesn't provide, so
# ImageDecoderFactory is stubbed to report "unsupported" — chapters render
# with images skipped rather than placeholder boxes.
add_executable(epub_render
  main.cpp

  # Host stand-ins for the ESP32 HAL (real POSIX file I/O / malloc'd buffer,
  # not no-ops — this tool needs actually-working file reads).
  stubs/HalStorage.cpp
  stubs/HalDisplay.cpp
  stubs/uzlib_adler32.c

  # Real CrossPoint source — this is the actual point of this tool.
  ${REPO_ROOT}/lib/Epub/Epub.cpp
  ${REPO_ROOT}/lib/Epub/Epub/Section.cpp
  ${REPO_ROOT}/lib/Epub/Epub/BookMetadataCache.cpp
  ${REPO_ROOT}/lib/Epub/Epub/parsers/ContainerParser.cpp
  ${REPO_ROOT}/lib/Epub/Epub/parsers/ContentOpfParser.cpp
  ${REPO_ROOT}/lib/Epub/Epub/parsers/TocNavParser.cpp
  ${REPO_ROOT}/lib/Epub/Epub/parsers/TocNcxParser.cpp
  ${REPO_ROOT}/lib/Epub/Epub/parsers/ChapterHtmlSlimParser.cpp
  ${REPO_ROOT}/lib/Epub/Epub/Page.cpp
  ${REPO_ROOT}/lib/Epub/Epub/ParsedText.cpp
  ${REPO_ROOT}/lib/Epub/Epub/blocks/TextBlock.cpp
  ${REPO_ROOT}/lib/Epub/Epub/blocks/ImageBlock.cpp
  ${REPO_ROOT}/lib/Epub/Epub/css/CssParser.cpp
  ${REPO_ROOT}/lib/Epub/Epub/htmlEntities.cpp
  ${REPO_ROOT}/lib/Epub/Epub/hyphenation/Hyphenator.cpp
  ${REPO_ROOT}/lib/Epub/Epub/hyphenation/HyphenationCommon.cpp
  ${REPO_ROOT}/lib/Epub/Epub/hyphenation/LanguageRegistry.cpp
  ${REPO_ROOT}/lib/Epub/Epub/hyphenation/LiangHyphenation.cpp
  ${REPO_ROOT}/lib/Epub/Epub/converters/ImageDimsProbe.cpp

  ${REPO_ROOT}/lib/GfxRenderer/GfxRenderer.cpp
  ${REPO_ROOT}/lib/GfxRenderer/FontCacheManager.cpp
  ${REPO_ROOT}/lib/GfxRenderer/Bitmap.cpp
  ${REPO_ROOT}/lib/GfxRenderer/BitmapHelpers.cpp
  ${REPO_ROOT}/lib/EpdFont/EpdFontFamily.cpp
  ${REPO_ROOT}/lib/EpdFont/EpdFont.cpp
  ${REPO_ROOT}/lib/EpdFont/SdCardFont.cpp
  ${REPO_ROOT}/lib/EpdFont/FontDecompressor.cpp
  ${REPO_ROOT}/lib/InflateReader/InflateReader.cpp
  ${REPO_ROOT}/lib/uzlib/src/tinflate.c

  ${REPO_ROOT}/lib/ZipFile/ZipFile.cpp
  ${REPO_ROOT}/lib/miniz/src/InflateStream.cpp
  ${REPO_ROOT}/lib/miniz/src/miniz_impl.c
  ${REPO_ROOT}/lib/Utf8/Utf8.cpp
  ${REPO_ROOT}/lib/MiniBidi/minibidi.c
  ${REPO_ROOT}/lib/MiniBidi/BidiUtils.cpp
  ${REPO_ROOT}/lib/Memory/BuildScratch.cpp
  ${REPO_ROOT}/lib/FsHelpers/FsHelpers.cpp
)

target_include_directories(epub_render PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs          # shadows Arduino/Hal*/Print/image-converter headers
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs/Epub/converters
  ${REPO_ROOT}/lib
  ${REPO_ROOT}/lib/Epub
  ${REPO_ROOT}/lib/Epub/Epub
  ${REPO_ROOT}/lib/GfxRenderer
  ${REPO_ROOT}/lib/EpdFont
  ${REPO_ROOT}/lib/EpdFont/builtinFonts
  ${REPO_ROOT}/lib/hal
  ${REPO_ROOT}/lib/FsHelpers
  ${REPO_ROOT}/lib/Memory
  ${REPO_ROOT}/lib/Serialization
  ${REPO_ROOT}/lib/Utf8
  ${REPO_ROOT}/lib/MiniBidi
  ${REPO_ROOT}/lib/XmlParserUtils
  ${REPO_ROOT}/lib/ZipFile
  ${REPO_ROOT}/lib/uzlib/src
  ${REPO_ROOT}/lib/InflateReader
  ${REPO_ROOT}/lib/miniz/src
  ${REPO_ROOT}/lib/miniz/third_party
  ${REPO_ROOT}/src
  /opt/homebrew/include  # system libexpat (already used by validate_epub.py's C library)
)

find_library(EXPAT_LIB expat PATHS /opt/homebrew/lib /usr/lib)
target_link_libraries(epub_render PRIVATE ${EXPAT_LIB})

target_compile_definitions(epub_render PRIVATE
  XML_GE=0
  FREEINK_DEVICE_X3=1
)
