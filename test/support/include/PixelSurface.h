#pragma once

#include <span>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"

namespace lumalink::test
{

class PixelSurface
{
  public:
    explicit PixelSurface(size_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

    lw::PixelView<lw::Color>& view() { return view_; }

    const std::vector<lw::Color>& pixels() const { return pixels_; }

  private:
    lw::PixelView<lw::Color>::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

    std::span<lw::PixelView<lw::Color>::ChunkType> makeChunkSpan() { return {chunks_.data(), chunks_.size()}; }

    std::vector<lw::Color> pixels_{};
    std::vector<lw::PixelView<lw::Color>::ChunkType> chunks_{};
    lw::PixelView<lw::Color> view_;
};

} // namespace lumalink::test