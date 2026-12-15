#include "core/tf_file.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include <string.h>

TF_NODISCARD tf_result tf_file_read_all_w(const wchar_t* path, const tf_allocator* alloc,
                                          tf_byte_buf* out_buf) {
    if (!path || !out_buf) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_file_read_all_w invalid args");
    }
    memset(out_buf, 0, sizeof(*out_buf));
    const tf_allocator* a = alloc ? alloc : tf_mem_default_allocator();

    tf_result res = TF_OK;
    HANDLE hf = INVALID_HANDLE_VALUE;
    uint8_t* data = NULL;
    LARGE_INTEGER li_size = {0};

    hf = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                     FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (hf == INVALID_HANDLE_VALUE) {
        TF_SET_ERROR(res, TF_ERR_NOT_FOUND, "Failed to open file (win32=%lu)",
                     (unsigned long)GetLastError());
        goto cleanup;
    }

    if (!GetFileSizeEx(hf, &li_size) || li_size.QuadPart < 0) {
        TF_SET_ERROR(res, TF_ERR_IO, "GetFileSizeEx failed (win32=%lu)",
                     (unsigned long)GetLastError());
        goto cleanup;
    }

#if SIZE_MAX < UINT64_MAX
    if ((uint64_t)li_size.QuadPart > (uint64_t)SIZE_MAX) {
        TF_SET_ERROR(res, TF_ERR_OVERFLOW, "File too large for address space");
        goto cleanup;
    }
#endif

    const size_t total = (size_t)li_size.QuadPart;
    data = (uint8_t*)TF_ALLOC_ALIGNED(a, total > 0u ? total : 1u, 16u);
    if (!data) {
        TF_SET_ERROR(res, TF_ERR_OUT_OF_MEMORY, "Failed to allocate %zu bytes for file", total);
        goto cleanup;
    }

    size_t offset = 0u;
    while (offset < total) {
        const size_t rem = total - offset;
        const DWORD chunk = rem > 0x40000000u ? 0x40000000u : (DWORD)rem;
        DWORD bytes_read = 0u;
        if (!ReadFile(hf, data + offset, chunk, &bytes_read, NULL)) {
            TF_SET_ERROR(res, TF_ERR_IO, "ReadFile failed (win32=%lu)",
                         (unsigned long)GetLastError());
            goto cleanup;
        }
        if (bytes_read == 0u) {
            TF_SET_ERROR(res, TF_ERR_IO, "Unexpected EOF during ReadFile");
            goto cleanup;
        }
        offset += (size_t)bytes_read;
    }

    out_buf->data = data;
    out_buf->size = total;
    out_buf->alloc = a;
    data = NULL;

cleanup:
    if (data) {
        TF_FREE(a, data);
    }
    if (hf != INVALID_HANDLE_VALUE) {
        CloseHandle(hf);
    }
    return res;
}

TF_NODISCARD tf_result tf_file_write_all_w(const wchar_t* path, const void* data, size_t size) {
    if (!path || (!data && size > 0u)) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_file_write_all_w invalid args");
    }
    tf_result res = TF_OK;
    HANDLE hf =
        CreateFileW(path, GENERIC_WRITE, 0u, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) {
        TF_SET_ERROR(res, TF_ERR_IO, "CreateFileW write failed (win32=%lu)",
                     (unsigned long)GetLastError());
        goto cleanup;
    }

    const uint8_t* ptr = (const uint8_t*)data;
    size_t offset = 0u;
    while (offset < size) {
        const size_t rem = size - offset;
        const DWORD chunk = rem > 0x40000000u ? 0x40000000u : (DWORD)rem;
        DWORD written = 0u;
        if (!WriteFile(hf, ptr + offset, chunk, &written, NULL) || written != chunk) {
            TF_SET_ERROR(res, TF_ERR_IO, "WriteFile failed (win32=%lu)",
                         (unsigned long)GetLastError());
            goto cleanup;
        }
        offset += (size_t)written;
    }

cleanup:
    if (hf != INVALID_HANDLE_VALUE) {
        CloseHandle(hf);
    }
    return res;
}

void tf_byte_buf_destroy(tf_byte_buf* buf) {
    if (!buf) {
        return;
    }
    if (buf->data && buf->alloc) {
        TF_FREE(buf->alloc, buf->data);
    }
    buf->data = NULL;
    buf->size = 0u;
    buf->alloc = NULL;
}

bool tf_file_exists_w(const wchar_t* path) {
    if (!path) {
        return false;
    }
    const DWORD attrs = GetFileAttributesW(path);
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0u;
}
