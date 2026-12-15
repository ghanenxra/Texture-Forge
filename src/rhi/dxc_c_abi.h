#ifndef TF_RHI_DXC_C_ABI_H
#define TF_RHI_DXC_C_ABI_H

/*
 * Pure C17 COM vtable declarations for dxcompiler.dll (IDxcUtils::CreateReflection),
 * verified against Windows SDK 10.0.26100.0 dxcapi.h without pulling any C++ headers.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <unknwn.h>
#include <Windows.h>

typedef struct tf_dxc_buffer {
    LPCVOID ptr;
    SIZE_T size;
    UINT encoding;
} tf_dxc_buffer;

typedef struct tf_idxc_utils tf_idxc_utils;

typedef struct tf_idxc_utils_vtbl {
    HRESULT(STDMETHODCALLTYPE* QueryInterface)(tf_idxc_utils* This, REFIID riid, void** ppvObject);
    ULONG(STDMETHODCALLTYPE* AddRef)(tf_idxc_utils* This);
    ULONG(STDMETHODCALLTYPE* Release)(tf_idxc_utils* This);
    HRESULT(STDMETHODCALLTYPE* CreateBlobFromBlob)(tf_idxc_utils* This, void* pBlob, UINT32 offset,
                                                   UINT32 length, void** ppResult);
    HRESULT(STDMETHODCALLTYPE* CreateBlobFromPinned)(tf_idxc_utils* This, LPCVOID pData,
                                                     UINT32 size, UINT32 codePage,
                                                     void** ppBlobEncoding);
    HRESULT(STDMETHODCALLTYPE* MoveToBlob)(tf_idxc_utils* This, LPCVOID pData, IMalloc* pIMalloc,
                                           UINT32 size, UINT32 codePage, void** ppBlobEncoding);
    HRESULT(STDMETHODCALLTYPE* CreateBlob)(tf_idxc_utils* This, LPCVOID pData, UINT32 size,
                                           UINT32 codePage, void** ppBlobEncoding);
    HRESULT(STDMETHODCALLTYPE* LoadFile)(tf_idxc_utils* This, LPCWSTR pFileName, UINT32* pCodePage,
                                         void** ppBlobEncoding);
    HRESULT(STDMETHODCALLTYPE* CreateReadOnlyStreamFromBlob)(tf_idxc_utils* This, void* pBlob,
                                                             IStream** ppStream);
    HRESULT(STDMETHODCALLTYPE* CreateDefaultIncludeHandler)(tf_idxc_utils* This, void** ppResult);
    HRESULT(STDMETHODCALLTYPE* GetBlobAsUtf8)(tf_idxc_utils* This, void* pBlob,
                                              void** ppBlobEncoding);
    HRESULT(STDMETHODCALLTYPE* GetBlobAsWide)(tf_idxc_utils* This, void* pBlob,
                                              void** ppBlobEncoding);
    HRESULT(STDMETHODCALLTYPE* GetDxilContainerPart)(tf_idxc_utils* This,
                                                     const tf_dxc_buffer* pShader, UINT32 DxcPart,
                                                     void** ppPartData, UINT32* pPartSizeInBytes);
    HRESULT(STDMETHODCALLTYPE* CreateReflection)(tf_idxc_utils* This, const tf_dxc_buffer* pData,
                                                 REFIID iid, void** ppvReflection);
} tf_idxc_utils_vtbl;

struct tf_idxc_utils {
    const tf_idxc_utils_vtbl* lpVtbl;
};

typedef HRESULT(__stdcall* tf_dxc_create_instance_fn)(REFCLSID rclsid, REFIID riid, LPVOID* ppv);

/* {6245D6AF-66E0-48FD-80B4-4D271796748C} */
static const CLSID TF_CLSID_DxcUtils = {
    0x6245d6af, 0x66e0, 0x48fd, {0x80, 0xb4, 0x4d, 0x27, 0x17, 0x96, 0x74, 0x8c}};

/* {4605C4CB-2019-492A-ADA4-65F20BB7D67F} */
static const IID TF_IID_IDxcUtils = {
    0x4605c4cb, 0x2019, 0x492a, {0xad, 0xa4, 0x65, 0xf2, 0x0b, 0xb7, 0xd6, 0x7f}};

/* {5A58797D-A72C-478D-8BA2-EFC6B0EFE88E} */
static const IID TF_IID_ID3D12ShaderReflection = {
    0x5a58797d, 0xa72c, 0x478d, {0x8b, 0xa2, 0xef, 0xc6, 0xb0, 0xef, 0xe8, 0x8e}};

#endif /* TF_RHI_DXC_C_ABI_H */
