#pragma once

// TODO(M5): Cook-Torrance GGX + prefiltered IBL PBR scene & Assimp mesh importer.
namespace tf::scene {

class PbrScene {
public:
    [[nodiscard]] bool has_mesh() const noexcept { return false; }
};

} // namespace tf::scene
