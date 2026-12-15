#pragma once

#include "core/Result.hpp"
#include "rhi/D3D12Context.hpp"

#include <directx/d3d12.h>
#include <wrl/client.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>

namespace tf::gpu {

// Mirrors ConstantBuffer<ClearParams> in shaders/m0_clear.hlsl.
struct alignas(16) ClearParams {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t seed = 0;
    float time_or_mix = 0.0f;
    std::array<float, 4> color{0.0f, 0.0f, 0.0f, 1.0f};
};

static_assert(sizeof(ClearParams) == 32, "ClearParams size must match HLSL cbuffer (2x float4)");
static_assert(offsetof(ClearParams, width) == 0);
static_assert(offsetof(ClearParams, height) == 4);
static_assert(offsetof(ClearParams, seed) == 8);
static_assert(offsetof(ClearParams, time_or_mix) == 12);
static_assert(offsetof(ClearParams, color) == 16);

class ClearPass {
public:
    [[nodiscard]] static core::Result<ClearPass> create(
        ID3D12Device* device,
        const std::filesystem::path& shader_cso_path);

    void dispatch(
        ID3D12GraphicsCommandList* cmd,
        D3D12_GPU_DESCRIPTOR_HANDLE output_uav,
        const ClearParams& params) const;

private:
    Microsoft::WRL::ComPtr<ID3D12RootSignature> root_sig_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pso_;
};

} // namespace tf::gpu
