#pragma once
// Host stand-in for lib/hal/HalDisplay.h. GfxRenderer only ever calls into
// this for the framebuffer allocation and for pushing the finished frame to
// the physical e-ink panel — this tool cares about the framebuffer bytes
// themselves (converted to a PNG afterward), never a real panel refresh, so
// every panel-refresh call is a no-op here.
#include <cstdint>
#include <cstdlib>
#include <cstring>

class HalDisplay {
 public:
  HalDisplay() = default;
  ~HalDisplay() { free(frameBuffer_); }

  enum RefreshMode { FULL_REFRESH, HALF_REFRESH, FAST_REFRESH };

  // X3 panel's NATIVE physical resolution is landscape 800x480 — GfxRenderer
  // swaps these for its logical getScreenWidth()/Height() when orientation
  // is Portrait (rotating coordinates in software), so getting this backwards
  // silently produces a skewed/rotated framebuffer dump, not a build error.
  static constexpr uint16_t DISPLAY_WIDTH = 800;
  static constexpr uint16_t DISPLAY_HEIGHT = 480;
  static constexpr uint16_t DISPLAY_WIDTH_BYTES = DISPLAY_WIDTH / 8;
  static constexpr uint32_t BUFFER_SIZE = DISPLAY_WIDTH_BYTES * DISPLAY_HEIGHT;

  void begin(bool = false) {
    if (!frameBuffer_) frameBuffer_ = static_cast<uint8_t*>(malloc(BUFFER_SIZE));
  }

  void clearScreen(uint8_t color = 0xFF) const {
    if (frameBuffer_) memset(frameBuffer_, color, BUFFER_SIZE);
  }
  void drawImage(const uint8_t*, uint16_t, uint16_t, uint16_t, uint16_t, bool = false) const {}
  void drawImageTransparent(const uint8_t*, uint16_t, uint16_t, uint16_t, uint16_t, bool = false) const {}

  void displayBuffer(RefreshMode = FAST_REFRESH, bool = false) {}
  void displayBufferAsync(RefreshMode = FAST_REFRESH) {}
  void waitRefreshComplete() {}
  bool supportsAsyncRefresh() const { return false; }
  void refreshDisplay(RefreshMode = FAST_REFRESH, bool = false) {}
  void deepSleep() {}

  uint8_t* getFrameBuffer() const { return frameBuffer_; }

  uint8_t* lendFrameBufferStorage(uint32_t* sizeOut) {
    if (sizeOut) *sizeOut = BUFFER_SIZE;
    return frameBuffer_;
  }
  void returnFrameBufferStorage() {}

  void preconditionGrayscale() {}
  void preconditionGrayscale(uint16_t, uint16_t, uint16_t, uint16_t) {}
  void displayGrayscaleBase(RefreshMode = HALF_REFRESH, bool = false) {}
  void copyGrayscaleBuffers(const uint8_t*, const uint8_t*) {}
  void copyGrayscaleLsbBuffers(const uint8_t*) {}
  void copyGrayscaleMsbBuffers(const uint8_t*) {}
  void cleanupGrayscaleBuffers(const uint8_t*) {}
  void displayGrayBuffer(bool = false) {}
  void writeGrayscalePlaneStrip(bool, const uint8_t*, uint16_t, uint16_t) {}
  bool supportsStripGrayscale() const { return false; }

  uint16_t getDisplayWidth() const { return DISPLAY_WIDTH; }
  uint16_t getDisplayHeight() const { return DISPLAY_HEIGHT; }
  uint16_t getDisplayWidthBytes() const { return DISPLAY_WIDTH_BYTES; }
  uint32_t getBufferSize() const { return BUFFER_SIZE; }

 private:
  uint8_t* frameBuffer_ = nullptr;
};

extern HalDisplay display;
