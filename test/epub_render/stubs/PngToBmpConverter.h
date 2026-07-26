#pragma once
// Host-render stub: cover-thumbnail extraction only (PNGdec needs zlib
// internals). Not called on the chapter-text-render path this tool exercises.
#include <HalStorage.h>

class Print;

class PngToBmpConverter {
 public:
  static bool pngFileToBmpStream(HalFile&, Print&, bool = true) { return false; }
  static bool pngFileToBmpStreamWithSize(HalFile&, Print&, int, int) { return false; }
  static bool pngFileTo1BitBmpStreamWithSize(HalFile&, Print&, int, int) { return false; }
};
