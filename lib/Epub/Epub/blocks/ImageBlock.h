#pragma once
#include <HalMemory.h>
#include <HalStorage.h>

#include <memory>
#include <string>

#include "Block.h"

class ImageBlock final : public Block {
 public:
  ImageBlock(const std::string& imagePath, const std::string& srcPath, int16_t width, int16_t height);
  ~ImageBlock() override = default;

  const std::string& getImagePath() const { return imagePath; }
  int16_t getWidth() const { return width; }
  int16_t getHeight() const { return height; }

  bool hasValidCache() const;
  bool needsDecode() const;
  void renderPlaceholder(GfxRenderer& renderer, int x, int y) const;
  static void clearRenderFailures();

  // A page render draws its image across grayscale planes; the first draw
  // caches the 2-bit pixel payload in RAM (PSRAM first, chunked heap fallback)
  // so subsequent passes skip SD entirely. Released when the page render ends.
  static void releaseRenderCache();

  // Lazy extraction hooks: the section build only header-probes images for their
  // dimensions; on first render the image is extracted directly into PSRAM (fast
  // path, zero intermediate SD I/O) or to imagePath on SD as fallback.
  using ExtractFn = bool (*)(void* ctx, const char* srcPath, const char* destPath);
  static void setExtractor(void* ctx, ExtractFn fn);
  using ExtractToPsramFn = HalMemory::PsramBuffer (*)(void* ctx, const char* srcPath, size_t* sizeOut);
  static void setPsramExtractor(void* ctx, ExtractToPsramFn fn);

  BlockType getType() override { return IMAGE_BLOCK; }
  bool isEmpty() override { return false; }

  void render(GfxRenderer& renderer, const int x, const int y);
  bool serialize(HalFile& file);
  static std::unique_ptr<ImageBlock> deserialize(HalFile& file);

 private:
  std::string imagePath;
  std::string srcPath;  // book-internal source href; empty once known-extracted
  int16_t width;
  int16_t height;

  static void* extractCtx;
  static ExtractFn extractFn;
  static void* psramExtractCtx;
  static ExtractToPsramFn psramExtractFn;
};
