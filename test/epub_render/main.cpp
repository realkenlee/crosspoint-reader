// epub_render: dumps page N of an EPUB's spine to a PNG, using CrossPoint's
// real ChapterHtmlSlimParser/Page/GfxRenderer pipeline — the same pagination
// and text layout the X3 itself runs, not an approximation of it.
//
// Usage: epub_render <path-to.epub> [pageIndex] [outPrefix]
#include <Epub.h>
#include <FontCacheManager.h>
#include <FontDecompressor.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <fontIds.h>

#include <builtinFonts/all.h>

#include <sys/stat.h>

#include <cstdio>
#include <memory>
#include <vector>

#include "Epub/Page.h"
#include "Epub/parsers/ChapterHtmlSlimParser.h"

extern HalDisplay display;

namespace {
// Same construction main.cpp uses for the real reading font.
EpdFont notoserif14RegularFont(&notoserif_14_regular);
EpdFont notoserif14BoldFont(&notoserif_14_bold);
EpdFont notoserif14ItalicFont(&notoserif_14_italic);
EpdFont notoserif14BoldItalicFont(&notoserif_14_bolditalic);
EpdFontFamily notoserif14FontFamily(&notoserif14RegularFont, &notoserif14BoldFont, &notoserif14ItalicFont,
                                    &notoserif14BoldItalicFont);

// Minimal BMP writer for the packed 1-bit framebuffer GfxRenderer owns —
// avoids a PNG library dependency for this tool. Bit 0 = black per
// GfxRenderer's Color enum (Clear=0, White set via clearScreen(0xFF)).
bool writeBmp1Bit(const char* path, const uint8_t* buf, int width, int height, int widthBytes) {
  FILE* f = fopen(path, "wb");
  if (!f) return false;
  const int rowBytes = ((width + 31) / 32) * 4;  // BMP rows are 4-byte aligned
  const uint32_t pixelDataSize = rowBytes * height;
  const uint32_t paletteSize = 2 * 4;
  const uint32_t headerSize = 14 + 40 + paletteSize;
  const uint32_t fileSize = headerSize + pixelDataSize;

  auto w16 = [f](uint16_t v) { fwrite(&v, 2, 1, f); };
  auto w32 = [f](uint32_t v) { fwrite(&v, 4, 1, f); };

  fwrite("BM", 1, 2, f);
  w32(fileSize);
  w32(0);
  w32(headerSize);
  w32(40);
  w32(width);
  w32(height);  // positive height = bottom-up rows (BMP convention)
  w16(1);
  w16(1);
  w32(0);
  w32(pixelDataSize);
  w32(0);
  w32(0);
  w32(2);
  w32(0);
  // Palette: index 0 = black, index 1 = white (GfxRenderer bit=1 means "off"/white per drawPixel's `state`)
  const uint8_t black[4] = {0, 0, 0, 0};
  const uint8_t white[4] = {255, 255, 255, 0};
  fwrite(black, 4, 1, f);
  fwrite(white, 4, 1, f);

  std::vector<uint8_t> row(rowBytes);
  for (int y = height - 1; y >= 0; y--) {  // bottom-up
    memset(row.data(), 0, rowBytes);
    memcpy(row.data(), buf + y * widthBytes, std::min(widthBytes, rowBytes));
    fwrite(row.data(), 1, rowBytes, f);
  }
  fclose(f);
  return true;
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <path-to.epub> [pageIndex] [outPrefix]\n", argv[0]);
    return 1;
  }
  const std::string epubPath = argv[1];
  const int targetSpineIndex = argc > 2 ? atoi(argv[2]) : 0;
  const std::string outPrefix = argc > 3 ? argv[3] : "/tmp/epub_render_page";

  display.begin();
  GfxRenderer renderer(display);
  renderer.begin();
  renderer.insertFont(NOTOSERIF_14_FONT_ID, notoserif14FontFamily);
  renderer.setOrientation(GfxRenderer::Portrait);

  static FontDecompressor fontDecompressor;
  static FontCacheManager fontCacheManager(renderer.getFontMap(), renderer.getSdCardFonts());
  if (!fontDecompressor.init()) {
    fprintf(stderr, "FontDecompressor::init() failed\n");
    return 1;
  }
  fontCacheManager.setFontDecompressor(&fontDecompressor);
  renderer.setFontCacheManager(&fontCacheManager);

  // Epub::load() writes its metadata cache into this directory but never
  // creates it itself; on a fresh machine (no leftover dir from a prior run)
  // that turns into a silent-looking "Could not begin writing content.opf
  // pass" failure. Same gap fixed on the iOS side via ensuredCacheDir().
  const char* cacheDir = "/tmp/epub_render_cache";
  ::mkdir(cacheDir, 0755);  // ignore EEXIST; HalStorage.cpp's own mkdir() does the same
  Epub epub(epubPath, cacheDir);
  if (!epub.load()) {
    fprintf(stderr, "Epub::load() failed for %s\n", epubPath.c_str());
    return 1;
  }
  fprintf(stderr, "Title: %s\nAuthor: %s\nSpine items: %d\n", epub.getTitle().c_str(), epub.getAuthor().c_str(),
         epub.getSpineItemsCount());

  if (targetSpineIndex >= epub.getSpineItemsCount()) {
    fprintf(stderr, "spine index %d out of range (%d items)\n", targetSpineIndex, epub.getSpineItemsCount());
    return 1;
  }
  const auto spineEntry = epub.getSpineItem(targetSpineIndex);
  const std::string extractedPath = "/tmp/epub_render_chapter.xhtml";
  if (!epub.extractItemToFile(spineEntry.href, extractedPath)) {
    fprintf(stderr, "extractItemToFile failed for %s\n", spineEntry.href.c_str());
    return 1;
  }

  auto epubPtr = std::shared_ptr<Epub>(&epub, [](Epub*) {});  // non-owning; epub outlives the parser here
  int pageCount = 0;
  const int marginX = 24;
  const int marginY = 24;
  const int viewportWidth = renderer.getScreenWidth() - 2 * marginX;
  const int viewportHeight = renderer.getScreenHeight() - 2 * marginY;

  ChapterHtmlSlimParser parser(
      epubPtr, extractedPath, renderer, NOTOSERIF_14_FONT_ID, /*lineCompression=*/1.0f,
      /*extraParagraphSpacing=*/false, /*paragraphAlignment=*/0, viewportWidth, viewportHeight,
      /*hyphenationEnabled=*/true, /*focusReadingEnabled=*/false,
      [&](std::unique_ptr<Page> page, uint16_t, uint16_t, uint32_t) {
        renderer.clearScreen(0xFF);
        page->render(renderer, NOTOSERIF_14_FONT_ID, marginX, marginY);
        char path[512];
        snprintf(path, sizeof(path), "%s_%d.bmp", outPrefix.c_str(), pageCount);
        // The framebuffer's raw bytes are always laid out in the panel's
        // native PHYSICAL orientation (800x480 landscape); Portrait is a
        // logical coordinate rotation GfxRenderer applies when drawing, not
        // a different physical buffer layout. Dump physical dims here and
        // rotate the image afterward, rather than reverse-engineering the
        // rotation direction in this writer.
        writeBmp1Bit(path, renderer.getFrameBuffer(), renderer.getDisplayWidth(), renderer.getDisplayHeight(),
                     renderer.getDisplayWidthBytes());
        // sips ships with macOS; this tool is a local dev aid, not something
        // shipped anywhere, so shelling out for the rotate+convert is fine.
        char pngPath[512];
        snprintf(pngPath, sizeof(pngPath), "%s_%d.png", outPrefix.c_str(), pageCount);
        char cmd[1200];
        snprintf(cmd, sizeof(cmd), "sips -r 90 -s format png '%s' --out '%s' >/dev/null 2>&1", path, pngPath);
        system(cmd);
        fprintf(stderr, "Wrote %s and %s\n", path, pngPath);
        pageCount++;
      },
      /*embeddedStyle=*/true, /*contentBase=*/"", /*imageBasePath=*/"");

  if (!parser.beginParse()) {
    fprintf(stderr, "beginParse() failed\n");
    return 1;
  }
  ChapterHtmlSlimParser::ParseStatus status;
  do {
    status = parser.parseStep();
  } while (status == ChapterHtmlSlimParser::ParseStatus::More);
  if (status == ChapterHtmlSlimParser::ParseStatus::Error) {
    fprintf(stderr, "parseStep() reported Error\n");
    parser.abortParse();
    return 1;
  }
  parser.finishParse();

  fprintf(stderr, "Rendered %d page(s).\n", pageCount);
  return 0;
}
