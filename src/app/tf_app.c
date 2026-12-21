#include "app/tf_app.h"

#include "core/tf_job.h"
#include "core/tf_log.h"
#include "core/tf_math.h"
#include "core/tf_mem.h"
#include "gfx/tf_graph.h"
#include "gpu/tf_clear_pass.h"
#include "io/tf_io.h"
#include "platform/tf_timer.h"
#include "platform/tf_window.h"
#include "rhi/tf_rhi_dx12.h"
#include "scene/tf_scene.h"
#include "tf_embedded_shaders.h"
#include "ui/tf_ui.h"

#include <stdio.h>
#include <string.h>

static bool parse_u64_strict(const char* s, uint64_t* out) {
    if (!s || s[0] == '\0' || !out) {
        return false;
    }

    uint64_t value = 0u;
    for (const unsigned char* digit = (const unsigned char*)s; *digit != '\0'; ++digit) {
        if (*digit < (unsigned char)'0' || *digit > (unsigned char)'9') {
            return false;
        }

        const uint64_t next = (uint64_t)(*digit - (unsigned char)'0');
        if (value > (UINT64_MAX - next) / 10u) {
            return false;
        }
        value = (value * 10u) + next;
    }

    *out = value;
    return true;
}

tf_launch_options tf_app_parse_launch_options(int argc, const char* const* argv) {
    tf_launch_options opts;
    memset(&opts, 0, sizeof(opts));
#ifndef NDEBUG
    opts.debug_layer = true;
#endif
    if (!argv || argc <= 0) {
        return opts;
    }

    for (int i = 0; i < argc; ++i) {
        const char* arg = argv[i];
        if (!arg) {
            continue;
        }
        if (strcmp(arg, "--warp") == 0) {
            opts.warp = true;
        } else if (strcmp(arg, "--debug-layer") == 0) {
            opts.debug_layer = true;
        } else if (strcmp(arg, "--gpu-validation") == 0) {
            opts.debug_layer = true;
            opts.gpu_validation = true;
        } else if (strcmp(arg, "--adapter") == 0 && i + 1 < argc) {
            const char* val = argv[++i];
            uint64_t idx = 0u;
            if (parse_u64_strict(val, &idx) && idx <= UINT32_MAX) {
                opts.has_adapter_index = true;
                opts.adapter_index = (uint32_t)idx;
            } else if (val) {
                (void)snprintf(opts.adapter_name, sizeof(opts.adapter_name), "%s", val);
            }
        } else if (strcmp(arg, "--smoke-frames") == 0 && i + 1 < argc) {
            uint64_t n = 0u;
            if (parse_u64_strict(argv[++i], &n)) {
                opts.smoke_frames = n;
            }
        }
    }
    return opts;
}

static bool app_wndproc_hook(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam, void* user_data) {
    (void)user_data;
    if (msg == WM_KEYDOWN && wparam == VK_F1) {
        return false;
    }
    return tf_ui_handle_win32_message(hwnd, msg, wparam, lparam);
}

TF_NODISCARD tf_result tf_app_run(const tf_launch_options* opts) {
    if (!opts) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_app_run requires non-null options");
    }

    tf_log_init(false);
    const tf_allocator* alloc = tf_mem_default_allocator();

    tf_result res = TF_OK;
    tf_job_sys* jobs = NULL;
    tf_window* win = NULL;
    tf_rhi* rhi = NULL;
    tf_clear_pass* clear_pass = NULL;
    tf_ui* ui = NULL;
    tf_gfx_graph graph = {0};
    tf_scene scene = {0};
    tf_io_ctx io_ctx = {0};

    res = tf_job_sys_create(alloc, 0u, 256u, &jobs);
    if (res != TF_OK) {
        goto cleanup;
    }
    res = tf_gfx_graph_init(&graph);
    if (res != TF_OK) {
        goto cleanup;
    }
    res = tf_scene_init(&scene);
    if (res != TF_OK) {
        goto cleanup;
    }
    res = tf_io_init(&io_ctx);
    if (res != TF_OK) {
        goto cleanup;
    }

    const tf_window_desc wdesc = {
        .title =
            opts->warp ? L"TextureForge C17 (DirectX 12 - WARP)" : L"TextureForge C17 (DirectX 12)",
        .width = 1440u,
        .height = 900u,
    };
    res = tf_window_create(alloc, &wdesc, &win);
    if (res != TF_OK) {
        goto cleanup;
    }

    const tf_rhi_device_desc rdesc = {
        .warp = opts->warp,
        .has_adapter_index = opts->has_adapter_index,
        .adapter_index = opts->adapter_index,
        .adapter_name = opts->adapter_name[0] ? opts->adapter_name : NULL,
        .debug_layer = opts->debug_layer,
        .gpu_validation = opts->gpu_validation,
    };
    res = tf_rhi_create(alloc, &rdesc, tf_window_hwnd(win), tf_window_width(win),
                        tf_window_height(win), &rhi);
    if (res != TF_OK) {
        goto cleanup;
    }

    res = tf_clear_pass_create(alloc, tf_rhi_device(rhi), &clear_pass);
    if (res != TF_OK) {
        goto cleanup;
    }

    res = tf_ui_create(alloc, tf_window_hwnd(win), rhi, &ui);
    if (res != TF_OK) {
        goto cleanup;
    }
    tf_window_set_wndproc_hook(win, app_wndproc_hook, ui);

    const uint32_t simd_isa = (uint32_t)tf_math_detect_simd();
    size_t shader_count = 0u;
    (void)tf_shader_registry_all(&shader_count);

    tf_timer timer;
    tf_timer_init(&timer);
    tf_ui_frame_stats stats = {0};
    const float clear_color[4] = {0.067f, 0.078f, 0.098f, 1.0f};
    tf_pointer_sample ptr_scratch[64];

    while (tf_window_pump_messages(win)) {
        uint32_t new_w = 0u;
        uint32_t new_h = 0u;
        if (tf_window_take_resize(win, &new_w, &new_h)) {
            res = tf_rhi_resize_swapchain(rhi, new_w, new_h);
            if (res != TF_OK) {
                goto cleanup;
            }
        }

        /* Coalesced pointer queue drained cleanly; full stroke brush arrives in M8. */
        (void)tf_window_take_pointer_samples(win, ptr_scratch, 64u);

        if (tf_window_is_minimized(win)) {
            Sleep(16u);
            if (opts->smoke_frames > 0u) {
                ++stats.frame_count;
                if (stats.frame_count >= opts->smoke_frames) {
                    tf_window_request_close(win);
                    break;
                }
            }
            continue;
        }

        double dt = tf_timer_tick_sec(&timer);
        if (dt < 0.0001) {
            dt = 0.0001;
        }
        stats.delta_ms = dt * 1000.0;
        stats.fps = 1.0 / dt;
        ++stats.frame_count;

        res = tf_rhi_begin_frame(rhi, clear_color);
        if (res != TF_OK) {
            goto cleanup;
        }

        tf_ui_begin_frame(ui);
        tf_ui_draw_workstation(ui, tf_rhi_get_adapter_info(rhi), &stats, simd_isa, shader_count);
        tf_ui_end_frame_and_render(ui, tf_rhi_cmd_list(rhi));

        res = tf_rhi_end_frame_and_present(rhi, true);
        if (res != TF_OK) {
            goto cleanup;
        }

        if (opts->smoke_frames > 0u && stats.frame_count >= opts->smoke_frames) {
            tf_window_request_close(win);
            break;
        }
    }

cleanup:
    if (rhi) {
        tf_rhi_wait_idle(rhi);
    }
    tf_ui_destroy(ui);
    tf_clear_pass_destroy(clear_pass);
    tf_rhi_destroy(rhi);
    tf_window_destroy(win);
    tf_io_shutdown(&io_ctx);
    tf_scene_shutdown(&scene);
    tf_gfx_graph_shutdown(&graph);
    tf_job_sys_destroy(jobs);

    const size_t leaks = tf_mem_report_leaks();
    if (leaks > 0u) {
        tf_log_error("Detected %zu unfreed allocations on shutdown!", leaks);
    }
    return res;
}
