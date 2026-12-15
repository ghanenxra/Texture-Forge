#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/Hash.hpp"
#include "gpu/ClearPass.hpp"
#include "rhi/D3D12Context.hpp"

#include <wrl/client.h>

#include <cstring>
#include <filesystem>
#include <vector>

namespace {

std::filesystem::path find_m0_clear_cso() {
    std::filesystem::path p = std::filesystem::path(TF_SHADER_BUILD_DIR) / "m0_clear.cso";
    if (std::filesystem::exists(p)) {
        return p;
    }
    return std::filesystem::current_path() / "shaders" / "m0_clear.cso";
}

} // namespace

TEST_CASE("Headless D3D12 WARP device initializes and compiles/runs SM 6.6 ClearPass", "[rhi][warp]") {
    tf::rhi::DeviceDesc desc{};
    desc.warp = true;
    desc.debug_layer = false;

    auto ctx_res = tf::rhi::D3D12Context::create(desc, nullptr, 64, 64);
    REQUIRE(ctx_res.ok());
    auto ctx = std::move(ctx_res.value());
    REQUIRE(ctx->adapter_info().is_warp);
    REQUIRE(ctx->adapter_info().shader_model_6_6);

    const auto cso_path = find_m0_clear_cso();
    REQUIRE(std::filesystem::exists(cso_path));

    auto pass_res = tf::gpu::ClearPass::create(ctx->device(), cso_path);
    REQUIRE(pass_res.ok());
    auto pass = std::move(pass_res.value());

    constexpr std::uint32_t kSize = 16;
    D3D12_HEAP_PROPERTIES default_heap{};
    default_heap.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC tex_desc{};
    tex_desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    tex_desc.Width = kSize;
    tex_desc.Height = kSize;
    tex_desc.DepthOrArraySize = 1;
    tex_desc.MipLevels = 1;
    tex_desc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    tex_desc.SampleDesc.Count = 1;
    tex_desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

    Microsoft::WRL::ComPtr<ID3D12Resource> uav_tex;
    REQUIRE(SUCCEEDED(ctx->device()->CreateCommittedResource(
        &default_heap,
        D3D12_HEAP_FLAG_NONE,
        &tex_desc,
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
        nullptr,
        IID_PPV_ARGS(&uav_tex))));

    auto uav_handle = ctx->srv_heap().allocate();
    REQUIRE(uav_handle.ok());

    D3D12_UNORDERED_ACCESS_VIEW_DESC uav_desc{};
    uav_desc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    uav_desc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
    ctx->device()->CreateUnorderedAccessView(uav_tex.Get(), nullptr, &uav_desc, uav_handle.value().cpu);

    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT num_rows = 0;
    UINT64 row_size = 0;
    UINT64 total_bytes = 0;
    ctx->device()->GetCopyableFootprints(&tex_desc, 0, 1, 0, &footprint, &num_rows, &row_size, &total_bytes);

    D3D12_HEAP_PROPERTIES readback_heap{};
    readback_heap.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC rb_desc{};
    rb_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rb_desc.Width = total_bytes;
    rb_desc.Height = 1;
    rb_desc.DepthOrArraySize = 1;
    rb_desc.MipLevels = 1;
    rb_desc.SampleDesc.Count = 1;
    rb_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    Microsoft::WRL::ComPtr<ID3D12Resource> rb_buf;
    REQUIRE(SUCCEEDED(ctx->device()->CreateCommittedResource(
        &readback_heap,
        D3D12_HEAP_FLAG_NONE,
        &rb_desc,
        D3D12_RESOURCE_STATE_COPY_DEST,
        nullptr,
        IID_PPV_ARGS(&rb_buf))));

    tf::gpu::ClearParams params{};
    params.width = kSize;
    params.height = kSize;
    params.seed = 42u;
    params.time_or_mix = 1.0f; // Output pure deterministic PCG hash
    params.color = {0.1f, 0.2f, 0.3f, 0.75f};

    auto exec_res = ctx->execute_immediate([&](ID3D12GraphicsCommandList* cmd) {
        ID3D12DescriptorHeap* heaps[] = {ctx->srv_heap().native()};
        cmd->SetDescriptorHeaps(1, heaps);

        pass.dispatch(cmd, uav_handle.value().gpu, params);

        D3D12_RESOURCE_BARRIER barriers[2]{};
        barriers[0].Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
        barriers[0].UAV.pResource = uav_tex.Get();
        barriers[1].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barriers[1].Transition.pResource = uav_tex.Get();
        barriers[1].Transition.StateBefore = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        barriers[1].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
        barriers[1].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        cmd->ResourceBarrier(2, barriers);

        D3D12_TEXTURE_COPY_LOCATION src_loc{};
        src_loc.pResource = uav_tex.Get();
        src_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;

        D3D12_TEXTURE_COPY_LOCATION dst_loc{};
        dst_loc.pResource = rb_buf.Get();
        dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        dst_loc.PlacedFootprint = footprint;
        cmd->CopyTextureRegion(&dst_loc, 0, 0, 0, &src_loc, nullptr);
    });
    REQUIRE(exec_res.ok());

    void* mapped = nullptr;
    D3D12_RANGE read_range{0, static_cast<SIZE_T>(total_bytes)};
    REQUIRE(SUCCEEDED(rb_buf->Map(0, &read_range, &mapped)));
    const auto* base = static_cast<const std::uint8_t*>(mapped);
    for (std::uint32_t y = 0; y < kSize; ++y) {
        const auto* row = reinterpret_cast<const float*>(base + footprint.Offset + y * footprint.Footprint.RowPitch);
        for (std::uint32_t x = 0; x < kSize; ++x) {
            const float expected = tf::core::hash_unorm(x, y, params.seed);
            REQUIRE(row[x * 4 + 0] == Catch::Approx(expected).margin(1e-6f));
            REQUIRE(row[x * 4 + 3] == Catch::Approx(0.75f).margin(1e-6f));
        }
    }
    D3D12_RANGE empty_range{0, 0};
    rb_buf->Unmap(0, &empty_range);
}
