#include "rhi/tf_rhi_dx12.h"

#include "core/tf_log.h"
#include "rhi/rhi_helpers.h"

#include <dxgidebug.h>

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define TF_RTV_HEAP_CAP 16u
#define TF_SRV_HEAP_CAP 1024u

typedef struct tf_desc_heap_pool {
    ID3D12DescriptorHeap* heap;
    D3D12_CPU_DESCRIPTOR_HANDLE cpu_start;
    D3D12_GPU_DESCRIPTOR_HANDLE gpu_start;
    uint32_t stride;
    uint32_t capacity;
    bool shader_visible;
    uint32_t* free_stack;
    uint32_t free_top;
    uint32_t next_fresh;
    SRWLOCK lock;
    const tf_allocator* alloc;
} tf_desc_heap_pool;

struct tf_rhi {
    const tf_allocator* alloc;
    IDXGIFactory6* factory;
    ID3D12Device* device;
    ID3D12CommandQueue* queue;
    IDXGISwapChain4* swapchain;
    ID3D12GraphicsCommandList* cmd_list;
    ID3D12Fence* fence;
    HANDLE fence_event;
    uint64_t next_fence;

    ID3D12CommandAllocator* frame_allocs[TF_RHI_FRAMES_IN_FLIGHT];
    uint64_t frame_fences[TF_RHI_FRAMES_IN_FLIGHT];
    ID3D12Resource* backbuffers[TF_RHI_FRAMES_IN_FLIGHT];
    tf_rhi_desc_handle rtv_handles[TF_RHI_FRAMES_IN_FLIGHT];

    tf_desc_heap_pool rtv_pool;
    tf_desc_heap_pool srv_pool;

    uint32_t width;
    uint32_t height;
    uint32_t frame_index;
    DXGI_FORMAT swapchain_format;
    bool has_window;
    bool allow_tearing;
    tf_rhi_adapter_info adapter_info;
};

static const GUID TF_DXGI_DEBUG_ALL = {
    0xe48ae283, 0xda80, 0x490b, {0x87, 0xe6, 0x43, 0xe9, 0xa9, 0xcf, 0xda, 0x08}};

static const IID TF_IID_IDXGIDebug = {
    0x119e7452, 0xde9e, 0x40fe, {0x88, 0x06, 0x88, 0xf9, 0x0c, 0x12, 0xb4, 0x41}};

static void wide_to_utf8(const wchar_t* src, char* dst, size_t dst_cap) {
    if (!dst || dst_cap == 0u) {
        return;
    }
    dst[0] = '\0';
    if (!src) {
        return;
    }
    (void)WideCharToMultiByte(CP_UTF8, 0u, src, -1, dst, (int)dst_cap, NULL, NULL);
    dst[dst_cap - 1u] = '\0';
}

static bool ascii_contains_icase(const char* haystack, const char* needle) {
    if (!needle || needle[0] == '\0') {
        return true;
    }
    if (!haystack) {
        return false;
    }
    const size_t nlen = strlen(needle);
    const size_t hlen = strlen(haystack);
    if (nlen > hlen) {
        return false;
    }
    for (size_t i = 0u; i + nlen <= hlen; ++i) {
        bool match = true;
        for (size_t j = 0u; j < nlen; ++j) {
            if (tolower((unsigned char)haystack[i + j]) != tolower((unsigned char)needle[j])) {
                match = false;
                break;
            }
        }
        if (match) {
            return true;
        }
    }
    return false;
}

static tf_result desc_pool_init(tf_desc_heap_pool* pool, const tf_allocator* alloc,
                                ID3D12Device* dev, D3D12_DESCRIPTOR_HEAP_TYPE type,
                                uint32_t capacity, bool shader_visible) {
    memset(pool, 0, sizeof(*pool));
    pool->alloc = alloc;
    pool->capacity = capacity;
    pool->shader_visible = shader_visible;
    InitializeSRWLock(&pool->lock);

    size_t stack_bytes = 0u;
    if (tf_mul_overflow_sz((size_t)capacity, sizeof(uint32_t), &stack_bytes) != TF_OK) {
        TF_FAIL(TF_ERR_OVERFLOW, "Descriptor free stack overflow");
    }
    pool->free_stack = (uint32_t*)TF_ALLOC(alloc, stack_bytes);
    if (!pool->free_stack) {
        TF_FAIL(TF_ERR_OUT_OF_MEMORY, "Failed to allocate descriptor free stack");
    }

    D3D12_DESCRIPTOR_HEAP_DESC hd = {
        .Type = type,
        .NumDescriptors = capacity,
        .Flags = shader_visible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE
                                : D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
        .NodeMask = 0u,
    };
    const HRESULT hr =
        ID3D12Device_CreateDescriptorHeap(dev, &hd, &IID_ID3D12DescriptorHeap, (void**)&pool->heap);
    if (FAILED(hr)) {
        TF_FREE(alloc, pool->free_stack);
        TF_FAIL(TF_ERR_D3D12, "CreateDescriptorHeap failed (hr=0x%08lx)", (unsigned long)hr);
    }

    pool->stride = ID3D12Device_GetDescriptorHandleIncrementSize(dev, type);
    /* Always call GetCPU/GPUDescriptorHandleForHeapStart through canonical c_abi.h wrappers. */
    pool->cpu_start = tf_d3d12_heap_cpu_start(pool->heap);
    if (shader_visible) {
        pool->gpu_start = tf_d3d12_heap_gpu_start(pool->heap);
    }
    return TF_OK;
}

static void desc_pool_destroy(tf_desc_heap_pool* pool) {
    if (!pool) {
        return;
    }
    TF_RELEASE(pool->heap);
    if (pool->free_stack && pool->alloc) {
        TF_FREE(pool->alloc, pool->free_stack);
    }
    memset(pool, 0, sizeof(*pool));
}

static tf_result desc_pool_alloc(tf_desc_heap_pool* pool, tf_rhi_desc_handle* out) {
    if (!pool || !out) {
        TF_FAIL(TF_ERR_INVALID_ARG, "desc_pool_alloc invalid args");
    }
    memset(out, 0, sizeof(*out));
    AcquireSRWLockExclusive(&pool->lock);
    uint32_t idx = 0u;
    if (pool->free_top > 0u) {
        idx = pool->free_stack[--pool->free_top];
    } else if (pool->next_fresh < pool->capacity) {
        idx = pool->next_fresh++;
    } else {
        ReleaseSRWLockExclusive(&pool->lock);
        TF_FAIL(TF_ERR_OUT_OF_MEMORY, "Descriptor heap exhausted (cap=%u)", pool->capacity);
    }
    ReleaseSRWLockExclusive(&pool->lock);

    out->cpu = tf_d3d12_cpu_offset(pool->cpu_start, idx, pool->stride);
    if (pool->shader_visible) {
        out->gpu = tf_d3d12_gpu_offset(pool->gpu_start, idx, pool->stride);
    }
    out->index = idx;
    out->valid = true;
    return TF_OK;
}

static void desc_pool_free(tf_desc_heap_pool* pool, uint32_t idx) {
    if (!pool || idx >= pool->capacity) {
        return;
    }
    AcquireSRWLockExclusive(&pool->lock);
    if (pool->free_top < pool->capacity) {
        pool->free_stack[pool->free_top++] = idx;
    }
    ReleaseSRWLockExclusive(&pool->lock);
}

static void wait_for_fence(tf_rhi* rhi, uint64_t target) {
    if (!rhi || !rhi->fence || target == 0u) {
        return;
    }
    if (ID3D12Fence_GetCompletedValue(rhi->fence) < target) {
        if (SUCCEEDED(ID3D12Fence_SetEventOnCompletion(rhi->fence, target, rhi->fence_event))) {
            WaitForSingleObject(rhi->fence_event, INFINITE);
        }
    }
}

static void release_swapchain_targets(tf_rhi* rhi) {
    for (uint32_t i = 0u; i < TF_RHI_FRAMES_IN_FLIGHT; ++i) {
        TF_RELEASE(rhi->backbuffers[i]);
        if (rhi->rtv_handles[i].valid) {
            desc_pool_free(&rhi->rtv_pool, rhi->rtv_handles[i].index);
            rhi->rtv_handles[i].valid = false;
        }
    }
}

static tf_result create_swapchain_targets(tf_rhi* rhi) {
    for (uint32_t i = 0u; i < TF_RHI_FRAMES_IN_FLIGHT; ++i) {
        const HRESULT hr = IDXGISwapChain4_GetBuffer(rhi->swapchain, i, &IID_ID3D12Resource,
                                                     (void**)&rhi->backbuffers[i]);
        if (FAILED(hr)) {
            TF_FAIL(TF_ERR_D3D12, "IDXGISwapChain4::GetBuffer(%u) failed", i);
        }
        const tf_result ar = desc_pool_alloc(&rhi->rtv_pool, &rhi->rtv_handles[i]);
        if (ar != TF_OK) {
            return ar;
        }
        ID3D12Device_CreateRenderTargetView(rhi->device, rhi->backbuffers[i], NULL,
                                            rhi->rtv_handles[i].cpu);
    }
    return TF_OK;
}

static void report_dxgi_live_objects(void) {
    HMODULE dbg_dll = GetModuleHandleW(L"dxgidebug.dll");
    bool loaded_here = false;
    if (!dbg_dll) {
        dbg_dll = LoadLibraryW(L"dxgidebug.dll");
        loaded_here = (dbg_dll != NULL);
    }
    if (!dbg_dll) {
        return;
    }
    typedef HRESULT(WINAPI * dxgi_get_dbg_fn)(REFIID, void**);
    FARPROC raw = GetProcAddress(dbg_dll, "DXGIGetDebugInterface");
    if (raw) {
        dxgi_get_dbg_fn get_dbg = NULL;
        memcpy(&get_dbg, &raw, sizeof(get_dbg));
        IDXGIDebug* dxgi_dbg = NULL;
        if (SUCCEEDED(get_dbg(&TF_IID_IDXGIDebug, (void**)&dxgi_dbg)) && dxgi_dbg) {
            (void)IDXGIDebug_ReportLiveObjects(
                dxgi_dbg, TF_DXGI_DEBUG_ALL,
                (DXGI_DEBUG_RLO_FLAGS)(DXGI_DEBUG_RLO_SUMMARY | DXGI_DEBUG_RLO_IGNORE_INTERNAL));
            TF_RELEASE(dxgi_dbg);
        }
    }
    if (loaded_here) {
        FreeLibrary(dbg_dll);
    }
}

TF_NODISCARD tf_result tf_rhi_create(const tf_allocator* alloc, const tf_rhi_device_desc* desc,
                                     HWND hwnd, uint32_t width, uint32_t height, tf_rhi** out_rhi) {
    if (!desc || !out_rhi) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_rhi_create invalid args");
    }
    *out_rhi = NULL;

    const tf_allocator* a = alloc ? alloc : tf_mem_default_allocator();
    tf_result res = TF_OK;
    tf_rhi* rhi = (tf_rhi*)TF_ALLOC(a, sizeof(tf_rhi));
    if (!rhi) {
        TF_FAIL(TF_ERR_OUT_OF_MEMORY, "Failed to allocate tf_rhi");
    }
    memset(rhi, 0, sizeof(*rhi));
    rhi->alloc = a;
    rhi->width = width > 0u ? width : 64u;
    rhi->height = height > 0u ? height : 64u;
    rhi->has_window = (hwnd != NULL);
    rhi->swapchain_format = DXGI_FORMAT_R8G8B8A8_UNORM;
    rhi->next_fence = 1u;

    UINT dxgi_flags = 0u;
    if (desc->debug_layer) {
        ID3D12Debug* debug0 = NULL;
        if (SUCCEEDED(D3D12GetDebugInterface(&IID_ID3D12Debug, (void**)&debug0)) && debug0) {
            ID3D12Debug_EnableDebugLayer(debug0);
            rhi->adapter_info.debug_layer_active = true;
            dxgi_flags |= DXGI_CREATE_FACTORY_DEBUG;
            if (desc->gpu_validation) {
                ID3D12Debug1* debug1 = NULL;
                if (SUCCEEDED(
                        ID3D12Debug_QueryInterface(debug0, &IID_ID3D12Debug1, (void**)&debug1)) &&
                    debug1) {
                    ID3D12Debug1_SetEnableGPUBasedValidation(debug1, TRUE);
                    TF_RELEASE(debug1);
                }
            }
            TF_RELEASE(debug0);
        } else {
            tf_log_warn(
                "D3D12 debug layer requested but d3d12SDKLayers.dll is absent on this host");
        }
    }

    HRESULT hr = CreateDXGIFactory2(dxgi_flags, &IID_IDXGIFactory6, (void**)&rhi->factory);
    if (FAILED(hr) && (dxgi_flags & DXGI_CREATE_FACTORY_DEBUG) != 0u) {
        hr = CreateDXGIFactory2(0u, &IID_IDXGIFactory6, (void**)&rhi->factory);
    }
    if (FAILED(hr) || !rhi->factory) {
        TF_SET_ERROR(res, TF_ERR_D3D12, "CreateDXGIFactory2 failed (hr=0x%08lx)",
                     (unsigned long)hr);
        goto cleanup;
    }

    BOOL tearing = FALSE;
    if (SUCCEEDED(IDXGIFactory6_CheckFeatureSupport(
            rhi->factory, DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearing, sizeof(tearing)))) {
        rhi->allow_tearing = (tearing == TRUE);
    }

    IDXGIAdapter1* chosen = NULL;
    if (desc->warp) {
        hr = IDXGIFactory6_EnumWarpAdapter(rhi->factory, &IID_IDXGIAdapter1, (void**)&chosen);
        if (FAILED(hr) || !chosen) {
            TF_SET_ERROR(res, TF_ERR_D3D12, "EnumWarpAdapter failed (hr=0x%08lx)",
                         (unsigned long)hr);
            goto cleanup;
        }
    } else if (desc->has_adapter_index) {
        hr = IDXGIFactory6_EnumAdapters1(rhi->factory, desc->adapter_index, &chosen);
        if (FAILED(hr) || !chosen) {
            TF_SET_ERROR(res, TF_ERR_NOT_FOUND, "Adapter index %u not found", desc->adapter_index);
            goto cleanup;
        }
    } else {
        for (UINT idx = 0u;; ++idx) {
            IDXGIAdapter1* cand = NULL;
            if (FAILED(IDXGIFactory6_EnumAdapterByGpuPreference(
                    rhi->factory, idx, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, &IID_IDXGIAdapter1,
                    (void**)&cand))) {
                break;
            }
            DXGI_ADAPTER_DESC1 ad = {0};
            (void)IDXGIAdapter1_GetDesc1(cand, &ad);
            if ((ad.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0u) {
                TF_RELEASE(cand);
                continue;
            }
            char utf8_name[128];
            wide_to_utf8(ad.Description, utf8_name, sizeof(utf8_name));
            if (desc->adapter_name && !ascii_contains_icase(utf8_name, desc->adapter_name)) {
                TF_RELEASE(cand);
                continue;
            }
            if (SUCCEEDED(D3D12CreateDevice((IUnknown*)cand, D3D_FEATURE_LEVEL_12_0,
                                            &IID_ID3D12Device, (void**)&rhi->device))) {
                chosen = cand;
                break;
            }
            TF_RELEASE(cand);
        }
        if (!chosen) {
            tf_log_warn("No hardware FL12_0 adapter matched; falling back to D3D12 WARP");
            hr = IDXGIFactory6_EnumWarpAdapter(rhi->factory, &IID_IDXGIAdapter1, (void**)&chosen);
            if (FAILED(hr) || !chosen) {
                TF_SET_ERROR(res, TF_ERR_D3D12, "Fallback EnumWarpAdapter failed");
                goto cleanup;
            }
        }
    }

    if (!rhi->device) {
        hr = D3D12CreateDevice((IUnknown*)chosen, D3D_FEATURE_LEVEL_12_0, &IID_ID3D12Device,
                               (void**)&rhi->device);
        if (FAILED(hr) || !rhi->device) {
            TF_RELEASE(chosen);
            TF_SET_ERROR(res, TF_ERR_D3D12, "D3D12CreateDevice FL12_0 failed (hr=0x%08lx)",
                         (unsigned long)hr);
            goto cleanup;
        }
    }

    DXGI_ADAPTER_DESC1 chosen_desc = {0};
    (void)IDXGIAdapter1_GetDesc1(chosen, &chosen_desc);
    wide_to_utf8(chosen_desc.Description, rhi->adapter_info.name, sizeof(rhi->adapter_info.name));
    rhi->adapter_info.dedicated_vram_mb =
        (uint64_t)chosen_desc.DedicatedVideoMemory / (1024ULL * 1024ULL);
    rhi->adapter_info.is_warp = (chosen_desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0u;
    TF_RELEASE(chosen);

    D3D12_FEATURE_DATA_SHADER_MODEL sm = {.HighestShaderModel = D3D_SHADER_MODEL_6_6};
    if (SUCCEEDED(ID3D12Device_CheckFeatureSupport(rhi->device, D3D12_FEATURE_SHADER_MODEL, &sm,
                                                   sizeof(sm)))) {
        rhi->adapter_info.shader_model_6_6 = (sm.HighestShaderModel >= D3D_SHADER_MODEL_6_6);
    }

    D3D12_COMMAND_QUEUE_DESC qd = {
        .Type = D3D12_COMMAND_LIST_TYPE_DIRECT,
        .Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL,
        .Flags = D3D12_COMMAND_QUEUE_FLAG_NONE,
        .NodeMask = 0u,
    };
    hr = ID3D12Device_CreateCommandQueue(rhi->device, &qd, &IID_ID3D12CommandQueue,
                                         (void**)&rhi->queue);
    if (FAILED(hr)) {
        TF_SET_ERROR(res, TF_ERR_D3D12, "CreateCommandQueue failed");
        goto cleanup;
    }

    for (uint32_t i = 0u; i < TF_RHI_FRAMES_IN_FLIGHT; ++i) {
        hr = ID3D12Device_CreateCommandAllocator(rhi->device, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                                 &IID_ID3D12CommandAllocator,
                                                 (void**)&rhi->frame_allocs[i]);
        if (FAILED(hr)) {
            TF_SET_ERROR(res, TF_ERR_D3D12, "CreateCommandAllocator[%u] failed", i);
            goto cleanup;
        }
    }

    hr = ID3D12Device_CreateCommandList(rhi->device, 0u, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                        rhi->frame_allocs[0], NULL, &IID_ID3D12GraphicsCommandList,
                                        (void**)&rhi->cmd_list);
    if (FAILED(hr)) {
        TF_SET_ERROR(res, TF_ERR_D3D12, "CreateCommandList failed");
        goto cleanup;
    }
    (void)ID3D12GraphicsCommandList_Close(rhi->cmd_list);

    hr = ID3D12Device_CreateFence(rhi->device, 0u, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence,
                                  (void**)&rhi->fence);
    if (FAILED(hr)) {
        TF_SET_ERROR(res, TF_ERR_D3D12, "CreateFence failed");
        goto cleanup;
    }
    rhi->fence_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!rhi->fence_event) {
        TF_SET_ERROR(res, TF_ERR_PLATFORM, "CreateEventW failed");
        goto cleanup;
    }

    res = desc_pool_init(&rhi->srv_pool, a, rhi->device, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
                         TF_SRV_HEAP_CAP, true);
    if (res != TF_OK) {
        goto cleanup;
    }

    if (rhi->has_window) {
        res = desc_pool_init(&rhi->rtv_pool, a, rhi->device, D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
                             TF_RTV_HEAP_CAP, false);
        if (res != TF_OK) {
            goto cleanup;
        }

        DXGI_SWAP_CHAIN_DESC1 scd = {
            .Width = rhi->width,
            .Height = rhi->height,
            .Format = rhi->swapchain_format,
            .Stereo = FALSE,
            .SampleDesc = {.Count = 1u, .Quality = 0u},
            .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
            .BufferCount = TF_RHI_FRAMES_IN_FLIGHT,
            .Scaling = DXGI_SCALING_NONE,
            .SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
            .AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED,
            .Flags = rhi->allow_tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u,
        };
        IDXGISwapChain1* sc1 = NULL;
        hr = IDXGIFactory6_CreateSwapChainForHwnd(rhi->factory, (IUnknown*)rhi->queue, hwnd, &scd,
                                                  NULL, NULL, &sc1);
        if (FAILED(hr) || !sc1) {
            TF_SET_ERROR(res, TF_ERR_D3D12, "CreateSwapChainForHwnd failed (hr=0x%08lx)",
                         (unsigned long)hr);
            goto cleanup;
        }
        hr = IDXGISwapChain1_QueryInterface(sc1, &IID_IDXGISwapChain4, (void**)&rhi->swapchain);
        TF_RELEASE(sc1);
        if (FAILED(hr) || !rhi->swapchain) {
            TF_SET_ERROR(res, TF_ERR_D3D12, "QueryInterface IDXGISwapChain4 failed");
            goto cleanup;
        }
        (void)IDXGIFactory6_MakeWindowAssociation(rhi->factory, hwnd, DXGI_MWA_NO_ALT_ENTER);
        rhi->frame_index = IDXGISwapChain4_GetCurrentBackBufferIndex(rhi->swapchain);

        res = create_swapchain_targets(rhi);
        if (res != TF_OK) {
            goto cleanup;
        }
    }

    tf_log_info("D3D12 adapter: %s (%llu MB VRAM, WARP=%d, SM6.6=%d)", rhi->adapter_info.name,
                (unsigned long long)rhi->adapter_info.dedicated_vram_mb,
                rhi->adapter_info.is_warp ? 1 : 0, rhi->adapter_info.shader_model_6_6 ? 1 : 0);

    *out_rhi = rhi;
    return TF_OK;

cleanup:
    tf_rhi_destroy(rhi);
    return res;
}

void tf_rhi_destroy(tf_rhi* rhi) {
    if (!rhi) {
        return;
    }
    const bool dbg_active = rhi->adapter_info.debug_layer_active;
    tf_rhi_wait_idle(rhi);

    release_swapchain_targets(rhi);
    desc_pool_destroy(&rhi->rtv_pool);
    desc_pool_destroy(&rhi->srv_pool);

    TF_RELEASE(rhi->swapchain);
    TF_RELEASE(rhi->cmd_list);
    for (uint32_t i = 0u; i < TF_RHI_FRAMES_IN_FLIGHT; ++i) {
        TF_RELEASE(rhi->frame_allocs[i]);
    }
    TF_RELEASE(rhi->fence);
    if (rhi->fence_event) {
        CloseHandle(rhi->fence_event);
        rhi->fence_event = NULL;
    }
    TF_RELEASE(rhi->queue);
    TF_RELEASE(rhi->device);
    TF_RELEASE(rhi->factory);

    const tf_allocator* a = rhi->alloc;
    TF_FREE(a, rhi);

    if (dbg_active) {
        report_dxgi_live_objects();
    }
}

void tf_rhi_wait_idle(tf_rhi* rhi) {
    if (!rhi || !rhi->queue || !rhi->fence) {
        return;
    }
    const uint64_t val = rhi->next_fence++;
    if (SUCCEEDED(ID3D12CommandQueue_Signal(rhi->queue, rhi->fence, val))) {
        wait_for_fence(rhi, val);
    }
}

TF_NODISCARD tf_result tf_rhi_begin_frame(tf_rhi* rhi, const float clear_rgba[4]) {
    if (!rhi || !rhi->swapchain || !clear_rgba) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_rhi_begin_frame requires active swapchain");
    }
    rhi->frame_index = IDXGISwapChain4_GetCurrentBackBufferIndex(rhi->swapchain);
    wait_for_fence(rhi, rhi->frame_fences[rhi->frame_index]);

    ID3D12CommandAllocator* fa = rhi->frame_allocs[rhi->frame_index];
    HRESULT hr = ID3D12CommandAllocator_Reset(fa);
    if (FAILED(hr)) {
        TF_FAIL(TF_ERR_D3D12, "CommandAllocator::Reset failed");
    }
    hr = ID3D12GraphicsCommandList_Reset(rhi->cmd_list, fa, NULL);
    if (FAILED(hr)) {
        TF_FAIL(TF_ERR_D3D12, "CommandList::Reset failed");
    }

    const D3D12_RESOURCE_BARRIER to_rtv = tf_d3d12_barrier_transition(
        rhi->backbuffers[rhi->frame_index], D3D12_RESOURCE_STATE_PRESENT,
        D3D12_RESOURCE_STATE_RENDER_TARGET);
    ID3D12GraphicsCommandList_ResourceBarrier(rhi->cmd_list, 1u, &to_rtv);

    const D3D12_CPU_DESCRIPTOR_HANDLE rtv = rhi->rtv_handles[rhi->frame_index].cpu;
    ID3D12GraphicsCommandList_OMSetRenderTargets(rhi->cmd_list, 1u, &rtv, FALSE, NULL);
    ID3D12GraphicsCommandList_ClearRenderTargetView(rhi->cmd_list, rtv, clear_rgba, 0u, NULL);

    ID3D12DescriptorHeap* heaps[1] = {rhi->srv_pool.heap};
    ID3D12GraphicsCommandList_SetDescriptorHeaps(rhi->cmd_list, 1u, heaps);
    return TF_OK;
}

TF_NODISCARD tf_result tf_rhi_end_frame_and_present(tf_rhi* rhi, bool vsync) {
    if (!rhi || !rhi->swapchain) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_rhi_end_frame_and_present invalid state");
    }
    const D3D12_RESOURCE_BARRIER to_present = tf_d3d12_barrier_transition(
        rhi->backbuffers[rhi->frame_index], D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PRESENT);
    ID3D12GraphicsCommandList_ResourceBarrier(rhi->cmd_list, 1u, &to_present);

    HRESULT hr = ID3D12GraphicsCommandList_Close(rhi->cmd_list);
    if (FAILED(hr)) {
        TF_FAIL(TF_ERR_D3D12, "CommandList::Close failed");
    }

    ID3D12CommandList* lists[1] = {(ID3D12CommandList*)rhi->cmd_list};
    ID3D12CommandQueue_ExecuteCommandLists(rhi->queue, 1u, lists);

    const UINT interval = vsync ? 1u : 0u;
    const UINT flags = (!vsync && rhi->allow_tearing) ? DXGI_PRESENT_ALLOW_TEARING : 0u;
    hr = IDXGISwapChain4_Present(rhi->swapchain, interval, flags);
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
        TF_FAIL(TF_ERR_DEVICE_LOST, "SwapChain::Present returned device lost (hr=0x%08lx)",
                (unsigned long)hr);
    }
    if (FAILED(hr)) {
        TF_FAIL(TF_ERR_D3D12, "SwapChain::Present failed (hr=0x%08lx)", (unsigned long)hr);
    }

    const uint64_t val = rhi->next_fence++;
    hr = ID3D12CommandQueue_Signal(rhi->queue, rhi->fence, val);
    if (FAILED(hr)) {
        TF_FAIL(TF_ERR_D3D12, "CommandQueue::Signal failed");
    }
    rhi->frame_fences[rhi->frame_index] = val;
    return TF_OK;
}

TF_NODISCARD tf_result tf_rhi_resize_swapchain(tf_rhi* rhi, uint32_t width, uint32_t height) {
    if (!rhi || !rhi->swapchain || width == 0u || height == 0u) {
        return TF_OK;
    }
    if (width == rhi->width && height == rhi->height) {
        return TF_OK;
    }
    tf_rhi_wait_idle(rhi);
    release_swapchain_targets(rhi);

    const UINT flags = rhi->allow_tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u;
    const HRESULT hr = IDXGISwapChain4_ResizeBuffers(rhi->swapchain, TF_RHI_FRAMES_IN_FLIGHT, width,
                                                     height, rhi->swapchain_format, flags);
    if (FAILED(hr)) {
        TF_FAIL(TF_ERR_D3D12, "SwapChain::ResizeBuffers failed (hr=0x%08lx)", (unsigned long)hr);
    }
    rhi->width = width;
    rhi->height = height;
    rhi->frame_index = IDXGISwapChain4_GetCurrentBackBufferIndex(rhi->swapchain);
    return create_swapchain_targets(rhi);
}

TF_NODISCARD tf_result tf_rhi_execute_immediate(tf_rhi* rhi, tf_rhi_record_fn record_fn,
                                                void* user_data) {
    if (!rhi || !record_fn) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_rhi_execute_immediate invalid args");
    }
    tf_rhi_wait_idle(rhi);

    ID3D12CommandAllocator* fa = rhi->frame_allocs[0];
    HRESULT hr = ID3D12CommandAllocator_Reset(fa);
    if (FAILED(hr)) {
        TF_FAIL(TF_ERR_D3D12, "Immediate CommandAllocator::Reset failed");
    }
    hr = ID3D12GraphicsCommandList_Reset(rhi->cmd_list, fa, NULL);
    if (FAILED(hr)) {
        TF_FAIL(TF_ERR_D3D12, "Immediate CommandList::Reset failed");
    }

    record_fn(rhi->cmd_list, user_data);

    hr = ID3D12GraphicsCommandList_Close(rhi->cmd_list);
    if (FAILED(hr)) {
        TF_FAIL(TF_ERR_D3D12, "Immediate CommandList::Close failed");
    }
    ID3D12CommandList* lists[1] = {(ID3D12CommandList*)rhi->cmd_list};
    ID3D12CommandQueue_ExecuteCommandLists(rhi->queue, 1u, lists);
    tf_rhi_wait_idle(rhi);
    return TF_OK;
}

TF_NODISCARD tf_result tf_rhi_alloc_srv(tf_rhi* rhi, tf_rhi_desc_handle* out_handle) {
    if (!rhi) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_rhi_alloc_srv null rhi");
    }
    return desc_pool_alloc(&rhi->srv_pool, out_handle);
}

void tf_rhi_free_srv_index(tf_rhi* rhi, uint32_t index) {
    if (rhi) {
        desc_pool_free(&rhi->srv_pool, index);
    }
}

void tf_rhi_free_srv_cpu(tf_rhi* rhi, D3D12_CPU_DESCRIPTOR_HANDLE cpu_handle) {
    if (!rhi || rhi->srv_pool.stride == 0u || cpu_handle.ptr < rhi->srv_pool.cpu_start.ptr) {
        return;
    }
    const uint32_t idx =
        (uint32_t)((cpu_handle.ptr - rhi->srv_pool.cpu_start.ptr) / rhi->srv_pool.stride);
    desc_pool_free(&rhi->srv_pool, idx);
}

ID3D12Device* tf_rhi_device(const tf_rhi* rhi) { return rhi ? rhi->device : NULL; }

ID3D12CommandQueue* tf_rhi_queue(const tf_rhi* rhi) { return rhi ? rhi->queue : NULL; }

ID3D12GraphicsCommandList* tf_rhi_cmd_list(const tf_rhi* rhi) { return rhi ? rhi->cmd_list : NULL; }

ID3D12DescriptorHeap* tf_rhi_srv_heap(const tf_rhi* rhi) { return rhi ? rhi->srv_pool.heap : NULL; }

DXGI_FORMAT tf_rhi_swapchain_format(const tf_rhi* rhi) {
    return rhi ? rhi->swapchain_format : DXGI_FORMAT_UNKNOWN;
}

const tf_rhi_adapter_info* tf_rhi_get_adapter_info(const tf_rhi* rhi) {
    return rhi ? &rhi->adapter_info : NULL;
}

uint32_t tf_rhi_srv_descriptor_size(const tf_rhi* rhi) { return rhi ? rhi->srv_pool.stride : 0u; }
