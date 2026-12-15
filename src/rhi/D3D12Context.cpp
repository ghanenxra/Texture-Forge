#include "rhi/D3D12Context.hpp"

#include "core/Log.hpp"
#include "rhi/D3D12Check.hpp"

#include <dxgidebug.h>

#include <algorithm>
#include <cctype>
#include <format>

namespace tf::rhi {

namespace {

std::string wide_to_utf8(const wchar_t* wide) {
    if (!wide) {
        return {};
    }
    const int needed = ::WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1) {
        return {};
    }
    std::string out(static_cast<std::size_t>(needed - 1), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, wide, -1, out.data(), needed, nullptr, nullptr);
    return out;
}

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

void transition_resource(
    ID3D12GraphicsCommandList* cmd,
    ID3D12Resource* res,
    D3D12_RESOURCE_STATES before,
    D3D12_RESOURCE_STATES after) {
    if (before == after) {
        return;
    }
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = res;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    cmd->ResourceBarrier(1, &barrier);
}

} // namespace

D3D12Context::~D3D12Context() {
    wait_idle();
    release_swapchain_targets();
    cmd_list_.Reset();
    for (auto& f : frames_) {
        f.allocator.Reset();
    }
    swapchain_.Reset();
    fence_.Reset();
    if (fence_event_) {
        ::CloseHandle(fence_event_);
        fence_event_ = nullptr;
    }
    queue_.Reset();
    device_.Reset();
    factory_.Reset();
    if (debug_enabled_) {
        report_live_objects();
    }
}

void D3D12Context::report_live_objects() {
    Microsoft::WRL::ComPtr<IDXGIDebug1> dxgi_debug;
    if (SUCCEEDED(::DXGIGetDebugInterface1(0, IID_PPV_ARGS(&dxgi_debug)))) {
        dxgi_debug->ReportLiveObjects(
            DXGI_DEBUG_ALL,
            static_cast<DXGI_DEBUG_RLO_FLAGS>(DXGI_DEBUG_RLO_SUMMARY | DXGI_DEBUG_RLO_IGNORE_INTERNAL));
    }
}

core::Result<std::unique_ptr<D3D12Context>> D3D12Context::create(
    const DeviceDesc& desc,
    HWND hwnd,
    std::uint32_t width,
    std::uint32_t height) {
    auto ctx = std::unique_ptr<D3D12Context>(new D3D12Context());
    ctx->width_ = std::max(1u, width);
    ctx->height_ = std::max(1u, height);

    UINT factory_flags = 0;
    if (desc.debug_layer) {
        Microsoft::WRL::ComPtr<ID3D12Debug> debug_ctrl;
        if (SUCCEEDED(::D3D12GetDebugInterface(IID_PPV_ARGS(&debug_ctrl)))) {
            debug_ctrl->EnableDebugLayer();
            ctx->debug_enabled_ = true;
            factory_flags |= DXGI_CREATE_FACTORY_DEBUG;
            if (desc.gpu_validation) {
                Microsoft::WRL::ComPtr<ID3D12Debug1> debug1;
                if (SUCCEEDED(debug_ctrl.As(&debug1))) {
                    debug1->SetEnableGPUBasedValidation(TRUE);
                }
            }
        } else {
            core::log_warn(
                "D3D12 Debug Layer requested but Graphics Tools are not installed; continuing without debug layer.");
        }
    }

    TF_D3D12_TRY(::CreateDXGIFactory2(factory_flags, IID_PPV_ARGS(&ctx->factory_)), "CreateDXGIFactory2");

    BOOL tearing_support = FALSE;
    if (SUCCEEDED(ctx->factory_->CheckFeatureSupport(
            DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearing_support, sizeof(tearing_support)))) {
        ctx->allow_tearing_ = (tearing_support == TRUE);
    }

    Microsoft::WRL::ComPtr<IDXGIAdapter1> chosen_adapter;
    DXGI_ADAPTER_DESC1 chosen_desc{};

    if (desc.warp) {
        TF_D3D12_TRY(ctx->factory_->EnumWarpAdapter(IID_PPV_ARGS(&chosen_adapter)), "EnumWarpAdapter");
        chosen_adapter->GetDesc1(&chosen_desc);
    } else {
        const std::string filter = to_lower(desc.adapter_name);
        Microsoft::WRL::ComPtr<IDXGIAdapter1> candidate;
        for (UINT idx = 0;
             ctx->factory_->EnumAdapterByGpuPreference(
                 idx, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&candidate)) !=
             DXGI_ERROR_NOT_FOUND;
             ++idx) {
            DXGI_ADAPTER_DESC1 ad{};
            candidate->GetDesc1(&ad);
            if (ad.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) {
                candidate.Reset();
                continue;
            }
            if (desc.adapter_index.has_value() && idx != *desc.adapter_index) {
                candidate.Reset();
                continue;
            }
            const std::string name_utf8 = wide_to_utf8(ad.Description);
            if (!filter.empty() && to_lower(name_utf8).find(filter) == std::string::npos) {
                candidate.Reset();
                continue;
            }
            if (SUCCEEDED(::D3D12CreateDevice(candidate.Get(), D3D_FEATURE_LEVEL_12_0, _uuidof(ID3D12Device), nullptr))) {
                chosen_adapter = candidate;
                chosen_desc = ad;
                break;
            }
            candidate.Reset();
        }

        if (!chosen_adapter) {
            core::log_warn("No matching hardware FL 12_0 adapter found; falling back to D3D12 WARP.");
            TF_D3D12_TRY(ctx->factory_->EnumWarpAdapter(IID_PPV_ARGS(&chosen_adapter)), "EnumWarpAdapter");
            chosen_adapter->GetDesc1(&chosen_desc);
        }
    }

    TF_D3D12_TRY(
        ::D3D12CreateDevice(chosen_adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&ctx->device_)),
        "D3D12CreateDevice");

    ctx->adapter_info_.name = wide_to_utf8(chosen_desc.Description);
    ctx->adapter_info_.dedicated_vram_mb = chosen_desc.DedicatedVideoMemory / (1024ull * 1024ull);
    ctx->adapter_info_.is_warp = (chosen_desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0;
    ctx->adapter_info_.debug_layer_active = ctx->debug_enabled_;

    D3D12_FEATURE_DATA_SHADER_MODEL sm{D3D_SHADER_MODEL_6_6};
    if (SUCCEEDED(ctx->device_->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &sm, sizeof(sm)))) {
        ctx->adapter_info_.shader_model_6_6 = (sm.HighestShaderModel >= D3D_SHADER_MODEL_6_6);
    }

    const D3D_FEATURE_LEVEL fl_candidates[] = {
        D3D_FEATURE_LEVEL_12_2, D3D_FEATURE_LEVEL_12_1, D3D_FEATURE_LEVEL_12_0};
    D3D12_FEATURE_DATA_FEATURE_LEVELS fl_data{};
    fl_data.NumFeatureLevels = static_cast<UINT>(std::size(fl_candidates));
    fl_data.pFeatureLevelsRequested = fl_candidates;
    if (SUCCEEDED(ctx->device_->CheckFeatureSupport(D3D12_FEATURE_FEATURE_LEVELS, &fl_data, sizeof(fl_data)))) {
        ctx->adapter_info_.feature_level = fl_data.MaxSupportedFeatureLevel;
    }

    if (ctx->debug_enabled_) {
        Microsoft::WRL::ComPtr<ID3D12InfoQueue> info_queue;
        if (SUCCEEDED(ctx->device_.As(&info_queue))) {
            info_queue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, TRUE);
            info_queue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, TRUE);
        }
    }

    D3D12_COMMAND_QUEUE_DESC qdesc{};
    qdesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    qdesc.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL;
    TF_D3D12_TRY(ctx->device_->CreateCommandQueue(&qdesc, IID_PPV_ARGS(&ctx->queue_)), "CreateCommandQueue");

    TF_D3D12_TRY(
        ctx->device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&ctx->fence_)), "CreateFence");
    ctx->fence_event_ = ::CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!ctx->fence_event_) {
        return core::make_error("CreateEventW failed for D3D12 fence");
    }

    for (std::uint32_t i = 0; i < kFramesInFlight; ++i) {
        TF_D3D12_TRY(
            ctx->device_->CreateCommandAllocator(
                D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&ctx->frames_[i].allocator)),
            "CreateCommandAllocator");
    }

    TF_D3D12_TRY(
        ctx->device_->CreateCommandList(
            0, D3D12_COMMAND_LIST_TYPE_DIRECT, ctx->frames_[0].allocator.Get(), nullptr,
            IID_PPV_ARGS(&ctx->cmd_list_)),
        "CreateCommandList");
    TF_D3D12_TRY(ctx->cmd_list_->Close(), "Close initial CommandList");

    auto srv_res = DescriptorHeap::create(ctx->device_.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 256, true);
    if (!srv_res) {
        return srv_res.error();
    }
    ctx->srv_heap_ = std::move(srv_res.value());

    if (hwnd) {
        auto rtv_res = DescriptorHeap::create(ctx->device_.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 32, false);
        if (!rtv_res) {
            return rtv_res.error();
        }
        ctx->rtv_heap_ = std::move(rtv_res.value());

        DXGI_SWAP_CHAIN_DESC1 sc_desc{};
        sc_desc.Width = ctx->width_;
        sc_desc.Height = ctx->height_;
        sc_desc.Format = ctx->swapchain_format_;
        sc_desc.SampleDesc.Count = 1;
        sc_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sc_desc.BufferCount = kFramesInFlight;
        sc_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        sc_desc.Flags = ctx->allow_tearing_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u;

        Microsoft::WRL::ComPtr<IDXGISwapChain1> sc1;
        TF_D3D12_TRY(
            ctx->factory_->CreateSwapChainForHwnd(ctx->queue_.Get(), hwnd, &sc_desc, nullptr, nullptr, &sc1),
            "CreateSwapChainForHwnd");
        ctx->factory_->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
        TF_D3D12_TRY(sc1.As(&ctx->swapchain_), "QueryInterface IDXGISwapChain4");
        ctx->has_swapchain_ = true;

        auto targets_res = ctx->create_swapchain_targets(ctx->width_, ctx->height_);
        if (!targets_res) {
            return targets_res.error();
        }
        ctx->frame_index_ = ctx->swapchain_->GetCurrentBackBufferIndex();
    }

    core::log_info(std::format(
        "D3D12 Ready: {} ({} MB VRAM, WARP={}, SM6.6={}, DebugLayer={})",
        ctx->adapter_info_.name,
        ctx->adapter_info_.dedicated_vram_mb,
        ctx->adapter_info_.is_warp,
        ctx->adapter_info_.shader_model_6_6,
        ctx->adapter_info_.debug_layer_active));

    return ctx;
}

core::Result<void> D3D12Context::create_swapchain_targets(std::uint32_t width, std::uint32_t height) {
    width_ = width;
    height_ = height;
    for (std::uint32_t i = 0; i < kFramesInFlight; ++i) {
        TF_D3D12_TRY(swapchain_->GetBuffer(i, IID_PPV_ARGS(&backbuffers_[i])), "SwapChain::GetBuffer");
        if (!rtv_handles_[i].valid()) {
            auto h = rtv_heap_.allocate();
            if (!h) {
                return h.error();
            }
            rtv_handles_[i] = h.value();
        }
        device_->CreateRenderTargetView(backbuffers_[i].Get(), nullptr, rtv_handles_[i].cpu);
    }
    return core::Result<void>::success();
}

void D3D12Context::release_swapchain_targets() {
    for (std::uint32_t i = 0; i < kFramesInFlight; ++i) {
        backbuffers_[i].Reset();
    }
}

void D3D12Context::wait_for_fence(std::uint64_t target_value) {
    if (!fence_ || target_value == 0) {
        return;
    }
    if (fence_->GetCompletedValue() < target_value) {
        fence_->SetEventOnCompletion(target_value, fence_event_);
        ::WaitForSingleObject(fence_event_, INFINITE);
    }
}

void D3D12Context::wait_idle() {
    if (!queue_ || !fence_) {
        return;
    }
    const std::uint64_t val = next_fence_value_++;
    if (SUCCEEDED(queue_->Signal(fence_.Get(), val))) {
        wait_for_fence(val);
    }
}

core::Result<void> D3D12Context::resize_swapchain(std::uint32_t width, std::uint32_t height) {
    if (!has_swapchain_ || width == 0 || height == 0) {
        return core::Result<void>::success();
    }
    wait_idle();
    release_swapchain_targets();
    const UINT flags = allow_tearing_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u;
    TF_D3D12_TRY(
        swapchain_->ResizeBuffers(kFramesInFlight, width, height, swapchain_format_, flags),
        "ResizeBuffers");
    auto res = create_swapchain_targets(width, height);
    if (!res) {
        return res;
    }
    frame_index_ = swapchain_->GetCurrentBackBufferIndex();
    return core::Result<void>::success();
}

core::Result<void> D3D12Context::begin_frame(const float clear_rgba[4]) {
    if (!has_swapchain_) {
        return core::make_error("begin_frame called on headless D3D12Context");
    }
    frame_index_ = swapchain_->GetCurrentBackBufferIndex();
    auto& frame = frames_[frame_index_];
    wait_for_fence(frame.fence_value);

    TF_D3D12_TRY(frame.allocator->Reset(), "CommandAllocator::Reset");
    TF_D3D12_TRY(cmd_list_->Reset(frame.allocator.Get(), nullptr), "CommandList::Reset");

    transition_resource(
        cmd_list_.Get(),
        backbuffers_[frame_index_].Get(),
        D3D12_RESOURCE_STATE_PRESENT,
        D3D12_RESOURCE_STATE_RENDER_TARGET);

    const D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtv_handles_[frame_index_].cpu;
    cmd_list_->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    cmd_list_->ClearRenderTargetView(rtv, clear_rgba, 0, nullptr);

    ID3D12DescriptorHeap* heaps[] = {srv_heap_.native()};
    cmd_list_->SetDescriptorHeaps(1, heaps);
    return core::Result<void>::success();
}

core::Result<void> D3D12Context::end_frame_and_present(bool vsync) {
    if (!has_swapchain_) {
        return core::make_error("end_frame_and_present called on headless D3D12Context");
    }
    transition_resource(
        cmd_list_.Get(),
        backbuffers_[frame_index_].Get(),
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PRESENT);

    TF_D3D12_TRY(cmd_list_->Close(), "CommandList::Close");
    ID3D12CommandList* lists[] = {cmd_list_.Get()};
    queue_->ExecuteCommandLists(1, lists);

    const UINT sync_interval = vsync ? 1u : 0u;
    const UINT present_flags = (!vsync && allow_tearing_) ? DXGI_PRESENT_ALLOW_TEARING : 0u;
    TF_D3D12_TRY(swapchain_->Present(sync_interval, present_flags), "SwapChain::Present");

    const std::uint64_t signal_val = next_fence_value_++;
    TF_D3D12_TRY(queue_->Signal(fence_.Get(), signal_val), "Queue::Signal");
    frames_[frame_index_].fence_value = signal_val;
    return core::Result<void>::success();
}

core::Result<void> D3D12Context::execute_immediate_raw(
    ImmediateRecordFn record_fn,
    void* user_data) {
    if (!record_fn) {
        return core::make_error("D3D12Context::execute_immediate_raw called with null callback");
    }
    wait_idle();
    auto& alloc = frames_[0].allocator;
    TF_D3D12_TRY(alloc->Reset(), "CommandAllocator::Reset (immediate)");
    TF_D3D12_TRY(cmd_list_->Reset(alloc.Get(), nullptr), "CommandList::Reset (immediate)");

    record_fn(cmd_list_.Get(), user_data);

    TF_D3D12_TRY(cmd_list_->Close(), "CommandList::Close (immediate)");
    ID3D12CommandList* lists[] = {cmd_list_.Get()};
    queue_->ExecuteCommandLists(1, lists);
    wait_idle();
    return core::Result<void>::success();
}

} // namespace tf::rhi
