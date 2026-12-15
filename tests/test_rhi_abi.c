#include "core/tf_hash.h"
#include "core/tf_mem.h"
#include "gpu/tf_clear_pass.h"
#include "m0_clear_abi.h"
#include "rhi/c_abi.h"
#include "rhi/rhi_helpers.h"
#include "rhi/tf_dxc_reflect.h"
#include "rhi/tf_rhi_dx12.h"
#include "tf_embedded_shaders.h"
#include "utest.h"

#include <math.h>
#include <string.h>

#define WIDEN2(x) L##x
#define WIDEN(x) WIDEN2(x)

UTEST(rhi, embedded_bin2c_and_dxc_reflection_match_c_abi) {
    const tf_embedded_shader* sh = tf_shader_registry_find("m0_clear");
    ASSERT_TRUE(sh != NULL);
    ASSERT_TRUE(sh->data != NULL && sh->size > 16u);

    size_t total = 0u;
    const tf_embedded_shader* list = tf_shader_registry_all(&total);
    ASSERT_TRUE(list != NULL && total >= 1u);

    tf_shader_reflection_summary sum = {0};
    const tf_result r = tf_dxc_reflect_cs(sh->data, sh->size, WIDEN(TF_DXC_BIN_DIR), &sum);
    ASSERT_EQ(r, TF_OK);

    ASSERT_EQ(sum.threadgroup_x, TF_M0_CLEAR_THREADGROUP_X);
    ASSERT_EQ(sum.threadgroup_y, TF_M0_CLEAR_THREADGROUP_Y);
    ASSERT_EQ(sum.threadgroup_z, 1u);

    ASSERT_EQ(sum.cbuffer_count, 1u);
    ASSERT_EQ(sum.cbuffers[0].byte_size, (uint32_t)sizeof(TF_M0ClearParams));
    ASSERT_EQ(sum.cbuffers[0].variable_count, 5u);

    bool found_cb = false;
    bool found_uav = false;
    for (uint32_t i = 0u; i < sum.binding_count; ++i) {
        if (sum.bindings[i].type == (uint32_t)D3D_SIT_CBUFFER && sum.bindings[i].bind_point == 0u) {
            found_cb = true;
        }
        if (sum.bindings[i].type == (uint32_t)D3D_SIT_UAV_RWTYPED &&
            sum.bindings[i].bind_point == 0u) {
            found_uav = true;
        }
    }
    ASSERT_TRUE(found_cb);
    ASSERT_TRUE(found_uav);
}

UTEST(rhi, c_abi_struct_return_wrappers_on_warp) {
    const tf_allocator* alloc = tf_mem_default_allocator();
    const tf_rhi_device_desc ddesc = {.warp = true, .debug_layer = false};

    tf_rhi* rhi = NULL;
    ASSERT_EQ(tf_rhi_create(alloc, &ddesc, NULL, 64u, 64u, &rhi), TF_OK);

    ID3D12Device* dev = tf_rhi_device(rhi);
    ID3D12CommandQueue* q = tf_rhi_queue(rhi);
    ID3D12DescriptorHeap* srv_heap = tf_rhi_srv_heap(rhi);

    const D3D12_DESCRIPTOR_HEAP_DESC hd = tf_d3d12_heap_get_desc(srv_heap);
    ASSERT_EQ(hd.Type, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    ASSERT_EQ((uint32_t)hd.NumDescriptors, 1024u);

    const D3D12_CPU_DESCRIPTOR_HANDLE cpu0 = tf_d3d12_heap_cpu_start(srv_heap);
    const D3D12_GPU_DESCRIPTOR_HANDLE gpu0 = tf_d3d12_heap_gpu_start(srv_heap);
    ASSERT_NE(cpu0.ptr, (SIZE_T)0u);
    ASSERT_NE(gpu0.ptr, (UINT64)0u);

    const D3D12_COMMAND_QUEUE_DESC qd = tf_d3d12_queue_get_desc(q);
    ASSERT_EQ(qd.Type, D3D12_COMMAND_LIST_TYPE_DIRECT);

    const LUID luid = tf_d3d12_device_get_luid(dev);
    ASSERT_TRUE(luid.LowPart != 0u || luid.HighPart != 0);

    const D3D12_HEAP_PROPERTIES default_hp = tf_d3d12_heap_props(D3D12_HEAP_TYPE_DEFAULT);
    const D3D12_RESOURCE_DESC td = tf_d3d12_tex2d_desc(DXGI_FORMAT_R16G16B16A16_FLOAT, 32u, 16u,
                                                       D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);

    ID3D12Resource* tex = NULL;
    ASSERT_TRUE(SUCCEEDED(ID3D12Device_CreateCommittedResource(
        dev, &default_hp, D3D12_HEAP_FLAG_NONE, &td, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, NULL,
        &IID_ID3D12Resource, (void**)&tex)));

    const D3D12_RESOURCE_DESC actual = tf_d3d12_resource_get_desc(tex);
    ASSERT_EQ(actual.Width, (UINT64)32u);
    ASSERT_EQ(actual.Height, 16u);
    ASSERT_EQ(actual.Format, DXGI_FORMAT_R16G16B16A16_FLOAT);

    TF_RELEASE(tex);
    tf_rhi_destroy(rhi);
}

typedef struct warp_dispatch_ctx {
    tf_rhi* rhi;
    tf_clear_pass* pass;
    ID3D12Resource* uav_tex;
    ID3D12Resource* rb_buf;
    D3D12_GPU_DESCRIPTOR_HANDLE uav_gpu;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint;
    TF_M0ClearParams params;
} warp_dispatch_ctx;

static void record_m0_clear_and_copy(ID3D12GraphicsCommandList* cmd, void* user_data) {
    const warp_dispatch_ctx* ctx = (const warp_dispatch_ctx*)user_data;
    ID3D12DescriptorHeap* heaps[1] = {tf_rhi_srv_heap(ctx->rhi)};
    ID3D12GraphicsCommandList_SetDescriptorHeaps(cmd, 1u, heaps);

    tf_clear_pass_dispatch(ctx->pass, cmd, ctx->uav_gpu, &ctx->params);

    const D3D12_RESOURCE_BARRIER barriers[2] = {
        tf_d3d12_barrier_uav(ctx->uav_tex),
        tf_d3d12_barrier_transition(ctx->uav_tex, D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                                    D3D12_RESOURCE_STATE_COPY_SOURCE),
    };
    ID3D12GraphicsCommandList_ResourceBarrier(cmd, 2u, barriers);

    const D3D12_TEXTURE_COPY_LOCATION src_loc = {
        .pResource = ctx->uav_tex,
        .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
        .SubresourceIndex = 0u,
    };
    const D3D12_TEXTURE_COPY_LOCATION dst_loc = {
        .pResource = ctx->rb_buf,
        .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
        .PlacedFootprint = ctx->footprint,
    };
    ID3D12GraphicsCommandList_CopyTextureRegion(cmd, &dst_loc, 0u, 0u, 0u, &src_loc, NULL);
}

UTEST(rhi, warp_clear_pass_roundtrip_matches_c_hash_reference) {
    const tf_allocator* alloc = tf_mem_default_allocator();
    const tf_rhi_device_desc ddesc = {.warp = true, .debug_layer = false};

    tf_rhi* rhi = NULL;
    ASSERT_EQ(tf_rhi_create(alloc, &ddesc, NULL, 64u, 64u, &rhi), TF_OK);

    ID3D12Device* dev = tf_rhi_device(rhi);
    tf_clear_pass* pass = NULL;
    ASSERT_EQ(tf_clear_pass_create(alloc, dev, &pass), TF_OK);

    const uint32_t k_size = 16u;
    const D3D12_HEAP_PROPERTIES default_hp = tf_d3d12_heap_props(D3D12_HEAP_TYPE_DEFAULT);
    const D3D12_HEAP_PROPERTIES readback_hp = tf_d3d12_heap_props(D3D12_HEAP_TYPE_READBACK);
    const D3D12_RESOURCE_DESC td = tf_d3d12_tex2d_desc(
        DXGI_FORMAT_R32G32B32A32_FLOAT, k_size, k_size, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);

    ID3D12Resource* uav_tex = NULL;
    ASSERT_TRUE(SUCCEEDED(ID3D12Device_CreateCommittedResource(
        dev, &default_hp, D3D12_HEAP_FLAG_NONE, &td, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, NULL,
        &IID_ID3D12Resource, (void**)&uav_tex)));

    tf_rhi_desc_handle uav_h = {0};
    ASSERT_EQ(tf_rhi_alloc_srv(rhi, &uav_h), TF_OK);

    const D3D12_UNORDERED_ACCESS_VIEW_DESC uav_desc = {
        .Format = DXGI_FORMAT_R32G32B32A32_FLOAT,
        .ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D,
    };
    ID3D12Device_CreateUnorderedAccessView(dev, uav_tex, NULL, &uav_desc, uav_h.cpu);

    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {0};
    UINT num_rows = 0u;
    UINT64 row_bytes = 0u;
    UINT64 total_bytes = 0u;
    ID3D12Device_GetCopyableFootprints(dev, &td, 0u, 1u, 0u, &footprint, &num_rows, &row_bytes,
                                       &total_bytes);

    const D3D12_RESOURCE_DESC rb_desc = tf_d3d12_buf_desc(total_bytes, D3D12_RESOURCE_FLAG_NONE);
    ID3D12Resource* rb_buf = NULL;
    ASSERT_TRUE(SUCCEEDED(ID3D12Device_CreateCommittedResource(
        dev, &readback_hp, D3D12_HEAP_FLAG_NONE, &rb_desc, D3D12_RESOURCE_STATE_COPY_DEST, NULL,
        &IID_ID3D12Resource, (void**)&rb_buf)));

    warp_dispatch_ctx ctx = {
        .rhi = rhi,
        .pass = pass,
        .uav_tex = uav_tex,
        .rb_buf = rb_buf,
        .uav_gpu = uav_h.gpu,
        .footprint = footprint,
        .params =
            {
                .width = k_size,
                .height = k_size,
                .seed = 42u,
                .time_or_mix = 1.0f,
                .color = {0.1f, 0.2f, 0.3f, 0.75f},
            },
    };
    ASSERT_EQ(tf_rhi_execute_immediate(rhi, record_m0_clear_and_copy, &ctx), TF_OK);

    void* mapped = NULL;
    const D3D12_RANGE read_range = {0u, (SIZE_T)total_bytes};
    ASSERT_TRUE(SUCCEEDED(ID3D12Resource_Map(rb_buf, 0u, &read_range, &mapped)));

    const uint8_t* base = (const uint8_t*)mapped;
    for (uint32_t y = 0u; y < k_size; ++y) {
        const float* row =
            (const float*)(base + footprint.Offset + (SIZE_T)y * footprint.Footprint.RowPitch);
        for (uint32_t x = 0u; x < k_size; ++x) {
            const uint32_t hx = tf_pcg_hash2d(x, y, 42u);
            const uint32_t hy = tf_pcg_hash(hx ^ 0x9E3779B9u);
            const uint32_t hz = tf_pcg_hash(hy ^ 0x85EBCA6Bu);

            ASSERT_NEAR(row[x * 4u + 0u], tf_hash_to_unorm(hx), 1e-6f);
            ASSERT_NEAR(row[x * 4u + 1u], tf_hash_to_unorm(hy), 1e-6f);
            ASSERT_NEAR(row[x * 4u + 2u], tf_hash_to_unorm(hz), 1e-6f);
            ASSERT_NEAR(row[x * 4u + 3u], 1.0f, 1e-6f);
        }
    }

    const D3D12_RANGE zero_write = {0u, 0u};
    ID3D12Resource_Unmap(rb_buf, 0u, &zero_write);

    tf_rhi_free_srv_index(rhi, uav_h.index);
    TF_RELEASE(rb_buf);
    TF_RELEASE(uav_tex);
    tf_clear_pass_destroy(pass);
    tf_rhi_destroy(rhi);
}
