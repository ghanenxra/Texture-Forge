#ifndef TF_UI_H
#define TF_UI_H

#include "core/tf_mem.h"
#include "core/tf_result.h"
#include "rhi/tf_rhi_dx12.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct tf_ui_frame_stats {
    double fps;
    double delta_ms;
    uint64_t frame_count;
} tf_ui_frame_stats;

typedef struct tf_ui tf_ui;

TF_NODISCARD tf_result tf_ui_create(const tf_allocator* alloc, HWND hwnd, tf_rhi* rhi,
                                    tf_ui** out_ui);

void tf_ui_destroy(tf_ui* ui);
void tf_ui_begin_frame(tf_ui* ui);
void tf_ui_draw_workstation(tf_ui* ui, const tf_rhi_adapter_info* adapter,
                            const tf_ui_frame_stats* stats, uint32_t simd_isa,
                            size_t embedded_shader_count);
void tf_ui_end_frame_and_render(tf_ui* ui, ID3D12GraphicsCommandList* cmd);
bool tf_ui_handle_win32_message(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

#endif /* TF_UI_H */
