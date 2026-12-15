#pragma once

#include "core/Result.hpp"

#include <directx/d3d12.h>
#include <wrl/client.h>

#include <cstdint>
#include <vector>

namespace tf::rhi {

struct DescriptorHandle {
    D3D12_CPU_DESCRIPTOR_HANDLE cpu{};
    D3D12_GPU_DESCRIPTOR_HANDLE gpu{};
    std::uint32_t index = UINT32_MAX;

    [[nodiscard]] bool valid() const noexcept { return index != UINT32_MAX; }
};

class DescriptorHeap {
public:
    [[nodiscard]] static core::Result<DescriptorHeap> create(
        ID3D12Device* device,
        D3D12_DESCRIPTOR_HEAP_TYPE type,
        std::uint32_t capacity,
        bool shader_visible);

    [[nodiscard]] core::Result<DescriptorHandle> allocate();
    void free(std::uint32_t index);

    [[nodiscard]] ID3D12DescriptorHeap* native() const noexcept { return heap_.Get(); }
    [[nodiscard]] std::uint32_t descriptor_size() const noexcept { return increment_; }
    [[nodiscard]] std::uint32_t capacity() const noexcept { return capacity_; }
    [[nodiscard]] std::uint32_t used_count() const noexcept { return used_; }

private:
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> heap_;
    D3D12_CPU_DESCRIPTOR_HANDLE cpu_start_{};
    D3D12_GPU_DESCRIPTOR_HANDLE gpu_start_{};
    std::uint32_t increment_ = 0;
    std::uint32_t capacity_ = 0;
    std::uint32_t next_free_ = 0;
    std::uint32_t used_ = 0;
    bool shader_visible_ = false;
    std::vector<std::uint32_t> free_list_{};
};

} // namespace tf::rhi
