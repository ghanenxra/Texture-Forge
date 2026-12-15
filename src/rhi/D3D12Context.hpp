#pragma once

#include "core/Result.hpp"
#include "rhi/DescriptorHeap.hpp"

#include <Windows.h>
#include <directx/d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>

namespace tf::rhi {

inline constexpr std::uint32_t kFramesInFlight = 3;

struct DeviceDesc {
    bool warp = false;
    std::optional<std::uint32_t> adapter_index;
    std::string adapter_name;
    bool debug_layer = false;
    bool gpu_validation = false;
};

struct AdapterInfo {
    std::string name;
    std::uint64_t dedicated_vram_mb = 0;
    bool is_warp = false;
    D3D_FEATURE_LEVEL feature_level = D3D_FEATURE_LEVEL_12_0;
    bool shader_model_6_6 = false;
    bool debug_layer_active = false;
};

struct FrameContext {
    Microsoft::WRL::ComPtr<ID3D12CommandAllocator> allocator;
    std::uint64_t fence_value = 0;
};

class D3D12Context {
public:
    ~D3D12Context();
    D3D12Context(const D3D12Context&) = delete;
    D3D12Context& operator=(const D3D12Context&) = delete;
    D3D12Context(D3D12Context&&) = delete;
    D3D12Context& operator=(D3D12Context&&) = delete;

    [[nodiscard]] static core::Result<std::unique_ptr<D3D12Context>> create(
        const DeviceDesc& desc,
        HWND hwnd,
        std::uint32_t width,
        std::uint32_t height);

    [[nodiscard]] core::Result<void> begin_frame(const float clear_rgba[4]);
    [[nodiscard]] core::Result<void> end_frame_and_present(bool vsync = true);
    [[nodiscard]] core::Result<void> resize_swapchain(std::uint32_t width, std::uint32_t height);

    using ImmediateRecordFn = void (*)(ID3D12GraphicsCommandList* cmd, void* user_data);

    // Execute a single-shot command list synchronously with zero heap allocation.
    [[nodiscard]] core::Result<void> execute_immediate_raw(
        ImmediateRecordFn record_fn,
        void* user_data);

    template <typename Fn>
    [[nodiscard]] core::Result<void> execute_immediate(Fn&& record_fn) {
        auto* fn_ptr = &record_fn;
        return execute_immediate_raw(
            [](ID3D12GraphicsCommandList* cmd, void* ctx) {
                (*static_cast<std::remove_reference_t<Fn>*>(ctx))(cmd);
            },
            fn_ptr);
    }

    void wait_idle();

    [[nodiscard]] ID3D12Device* device() const noexcept { return device_.Get(); }
    [[nodiscard]] ID3D12CommandQueue* queue() const noexcept { return queue_.Get(); }
    [[nodiscard]] ID3D12GraphicsCommandList* cmd_list() const noexcept { return cmd_list_.Get(); }
    [[nodiscard]] DescriptorHeap& srv_heap() noexcept { return srv_heap_; }
    [[nodiscard]] const AdapterInfo& adapter_info() const noexcept { return adapter_info_; }
    [[nodiscard]] DXGI_FORMAT swapchain_format() const noexcept { return swapchain_format_; }
    [[nodiscard]] std::uint32_t backbuffer_width() const noexcept { return width_; }
    [[nodiscard]] std::uint32_t backbuffer_height() const noexcept { return height_; }
    [[nodiscard]] std::uint32_t frame_index() const noexcept { return frame_index_; }

private:
    D3D12Context() = default;
    core::Result<void> create_swapchain_targets(std::uint32_t width, std::uint32_t height);
    void release_swapchain_targets();
    void wait_for_fence(std::uint64_t target_value);
    static void report_live_objects();

    Microsoft::WRL::ComPtr<IDXGIFactory6> factory_;
    Microsoft::WRL::ComPtr<ID3D12Device> device_;
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue_;
    Microsoft::WRL::ComPtr<IDXGISwapChain4> swapchain_;
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> cmd_list_;
    Microsoft::WRL::ComPtr<ID3D12Fence> fence_;
    HANDLE fence_event_ = nullptr;
    std::uint64_t next_fence_value_ = 1;

    std::array<FrameContext, kFramesInFlight> frames_{};
    std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, kFramesInFlight> backbuffers_{};
    std::array<DescriptorHandle, kFramesInFlight> rtv_handles_{};

    DescriptorHeap rtv_heap_{};
    DescriptorHeap srv_heap_{};

    AdapterInfo adapter_info_{};
    DXGI_FORMAT swapchain_format_ = DXGI_FORMAT_R8G8B8A8_UNORM;
    std::uint32_t width_ = 0;
    std::uint32_t height_ = 0;
    std::uint32_t frame_index_ = 0;
    bool has_swapchain_ = false;
    bool allow_tearing_ = false;
    bool debug_enabled_ = false;
};

} // namespace tf::rhi
