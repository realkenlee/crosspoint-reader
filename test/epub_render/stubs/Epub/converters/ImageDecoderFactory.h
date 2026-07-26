#pragma once
// Host-render stub: real JPEGDEC/PNGdec decoding needs Arduino's FS.h and
// zlib internals this tool doesn't stub. v1 scope is text layout — images
// are skipped (ChapterHtmlSlimParser treats isFormatSupported()==false as
// "no image support", the same fallback path a firmware build without those
// libraries would take), not rendered as placeholders yet.
#include <string>

// ImageBlock.cpp calls decoder->decodeToFramebuffer(...) even though the
// factory always hands back nullptr here — the full type still has to be
// visible to compile that call. The real header is fully portable (no
// Arduino coupling), so just use it as-is.
#include "Epub/converters/ImageToFramebufferDecoder.h"

class ImageDecoderFactory {
 public:
  static ImageToFramebufferDecoder* getDecoder(const std::string&) { return nullptr; }
  static bool isFormatSupported(const std::string&) { return false; }
};
