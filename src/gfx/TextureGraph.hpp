#pragma once

// TODO(M2): Full texture-graph runtime, tile cache, and dirty-propagation engine.
namespace tf::gfx {

class TextureGraph {
public:
    void mark_dirty() noexcept { dirty_ = true; }
    [[nodiscard]] bool is_dirty() const noexcept { return dirty_; }

private:
    bool dirty_ = true;
};

} // namespace tf::gfx
