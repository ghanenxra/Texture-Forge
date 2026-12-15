#pragma once

// TODO(M6): DirectXTex async multi-format exporter (PNG 8/16, TGA, JPG, BC7/BC5 DDS).
namespace tf::io {

class TextureExporter {
public:
    [[nodiscard]] bool is_ready() const noexcept { return true; }
};

} // namespace tf::io
