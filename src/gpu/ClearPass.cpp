#include "gpu/ClearPass.hpp"

#include "rhi/D3D12Check.hpp"

#include <fstream>
#include <vector>

namespace tf::gpu {

namespace {

core::Result<std::vector<std::uint8_t>> read_binary_file(const std::filesystem::path& path) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) {
        return core::make_error("Failed to open compiled shader CSO: " + path.string());
    }
    const auto sz = ifs.tellg();
    if (sz <= 0) {
        return core::make_error("Empty compiled shader CSO: " + path.string());
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(sz));
    ifs.seekg(0, std::ios::beg);
    if (!ifs.read(reinterpret_cast<char*>(bytes.data()), sz)) {
        return core::make_error("Failed reading shader CSO: " + path.string());
    }
    return bytes;
}

} // namespace

core::Result<ClearPass> ClearPass::create(
    ID3D12Device* device,
    const std::filesystem::path& shader_cso_path) {
    auto bytes_res = read_binary_file(shader_cso_path);
    if (!bytes_res) {
        return bytes_res.error();
    }
    const auto& bytecode = bytes_res.value();

    D3D12_DESCRIPTOR_RANGE1 uav_range{};
    uav_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
    uav_range.NumDescriptors = 1;
    uav_range.BaseShaderRegister = 0;
    uav_range.RegisterSpace = 0;
    uav_range.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    D3D12_ROOT_PARAMETER1 params[2]{};
    // Slot 0: 8 DWORD root constants matching ClearParams (b0)
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[0].Constants.ShaderRegister = 0;
    params[0].Constants.RegisterSpace = 0;
    params[0].Constants.Num32BitValues = sizeof(ClearParams) / 4;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // Slot 1: Descriptor table with 1 RWTexture2D (u0)
    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable.NumDescriptorRanges = 1;
    params[1].DescriptorTable.pDescriptorRanges = &uav_range;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_VERSIONED_ROOT_SIGNATURE_DESC rs_desc{};
    rs_desc.Version = D3D_ROOT_SIGNATURE_VERSION_1_1;
    rs_desc.Desc_1_1.NumParameters = 2;
    rs_desc.Desc_1_1.pParameters = params;
    rs_desc.Desc_1_1.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    Microsoft::WRL::ComPtr<ID3DBlob> sig_blob;
    Microsoft::WRL::ComPtr<ID3DBlob> err_blob;
    const HRESULT ser_hr = ::D3D12SerializeVersionedRootSignature(&rs_desc, &sig_blob, &err_blob);
    if (FAILED(ser_hr)) {
        const char* err_txt = err_blob ? static_cast<const char*>(err_blob->GetBufferPointer()) : "unknown";
        return core::make_error(std::string("Root signature serialization failed: ") + err_txt, ser_hr);
    }

    ClearPass out;
    TF_D3D12_TRY(
        device->CreateRootSignature(
            0, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(), IID_PPV_ARGS(&out.root_sig_)),
        "CreateRootSignature (ClearPass)");

    D3D12_COMPUTE_PIPELINE_STATE_DESC pso_desc{};
    pso_desc.pRootSignature = out.root_sig_.Get();
    pso_desc.CS.pShaderBytecode = bytecode.data();
    pso_desc.CS.BytecodeLength = bytecode.size();
    TF_D3D12_TRY(device->CreateComputePipelineState(&pso_desc, IID_PPV_ARGS(&out.pso_)), "CreateComputePipelineState");

    return out;
}

void ClearPass::dispatch(
    ID3D12GraphicsCommandList* cmd,
    D3D12_GPU_DESCRIPTOR_HANDLE output_uav,
    const ClearParams& params) const {
    cmd->SetComputeRootSignature(root_sig_.Get());
    cmd->SetPipelineState(pso_.Get());
    cmd->SetComputeRoot32BitConstants(0, sizeof(ClearParams) / 4, &params, 0);
    cmd->SetComputeRootDescriptorTable(1, output_uav);

    const UINT gx = (params.width + 7u) / 8u;
    const UINT gy = (params.height + 7u) / 8u;
    cmd->Dispatch(gx, gy, 1);
}

} // namespace tf::gpu
