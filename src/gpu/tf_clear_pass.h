#ifndef TF_GPU_CLEAR_PASS_H
#define TF_GPU_CLEAR_PASS_H

#include "core/tf_mem.h"
#include "core/tf_result.h"
#include "m0_clear_abi.h"
#include "rhi/c_abi.h"

typedef struct tf_clear_pass tf_clear_pass;

TF_NODISCARD tf_result tf_clear_pass_create(const tf_allocator* alloc, ID3D12Device* device,
                                            tf_clear_pass** out_pass);

void tf_clear_pass_destroy(tf_clear_pass* pass);

void tf_clear_pass_dispatch(const tf_clear_pass* pass, ID3D12GraphicsCommandList* cmd,
                            D3D12_GPU_DESCRIPTOR_HANDLE uav_gpu, const TF_M0ClearParams* params);

#endif /* TF_GPU_CLEAR_PASS_H */
