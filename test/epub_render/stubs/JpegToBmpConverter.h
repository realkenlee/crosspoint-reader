#pragma once
// Host-render stub: cover-thumbnail extraction only (JPEGDEC needs Arduino's
// FS.h). Not called on the chapter-text-render path this tool exercises.
#include <HalStorage.h>

class Print;

class JpegToBmpConverter {
 public:
  static bool jpegFileToBmpStream(HalFile&, Print&, bool = true) { return false; }
  static bool jpegFileToBmpStreamWithSize(HalFile&, Print&, int, int) { return false; }
  static bool jpegFileTo1BitBmpStreamWithSize(HalFile&, Print&, int, int) { return false; }
};
