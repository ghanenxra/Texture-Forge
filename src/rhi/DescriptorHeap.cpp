#include "rhi/DescriptorHeap.hpp"

#include "rhi/D3D12Check.hpp"

namespace tf::rhi {

core::Result<DescriptorHeap> DescriptorHeap::create(
    ID3D12Device* device,
    D3D12_DESCRIPTOR_HEAP_TYPE type,
    std::uint32_t capacity,
    bool shader_visible) {
    if (!device || capacity == 0) {
        return core::make_error("Invalid DescriptorHeap arguments");
    }

    D3D12_DESCRIPTOR_HEAP_DESC desc{};
    desc.Type = type;
    desc.NumDescriptors = capacity;
    desc.Flags = shader_visible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    desc.NodeMask = 0;

    DescriptorHeap out;
    TF_D3D12_TRY(device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&out.heap_)), "CreateDescriptorHeap");
    out.cpu_start_ = out.heap_->GetCPUDescriptorHandleForHeapStart();
    if (shader_visible) {
        out.gpu_start_ = out.heap_->GetGPUDescriptorHandleForHeapStart();
    }
    out.increment_ = device->GetDescriptorHandleIncrementSize(type);
    out.capacity_ = capacity;
    out.shader_visible_ = shader_visible;
    return out;
}

core::Result<DescriptorHandle> DescriptorHeap::allocate() {
    std::uint32_t idx = UINT32_MAX;
    if (!free_list_.empty()) {
        idx = free_list_.back();
        free_list_.pop_back();
    } else if (next_free_ < capacity_) {
        idx = next_free_++;
    } else {
        return core::make_error("DescriptorHeap capacity exhausted");
    }

    ++used_;
    DescriptorHandle handle{};
    handle.index = idx;
    handle.cpu.ptr = cpu_start_.ptr + static_cast<SIZE_T>(idx) * increment_;
    if (shader_visible_) {
        handle.gpu.ptr = gpu_start_.ptr + static_cast<UINT64>(idx) * increment_;
    }
    return handle;
}

void DescriptorHeap::free(std::uint32_t index) {
    if (index < capacity_ && used_ > 0) {
        free_list_.push_back(index);
        --used_;
    }
}

} // namespace tf::rhi
