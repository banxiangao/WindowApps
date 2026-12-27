#include "pch.h"
#include "VersionInfo.h"
#include "wm_common.h"
static const wchar_t *const DLL = L"C:\\fz\\version.dll";
void Setup() { FixedPlace(); }
static std::string Image(const std::string &data)           // a 64-bit DLL that only has a version resource with these bytes
{
    DWORD size = (DWORD)(0x58 + data.size()), raw = (size + 0x1ff) & ~0x1ffu, virt = (size + 0xfff) & ~0xfffu;
    std::string f(0x200 + raw, '\0');
    auto dos = (IMAGE_DOS_HEADER *)&f[0]; dos->e_magic = IMAGE_DOS_SIGNATURE; dos->e_lfanew = 0x40;
    auto nt = (IMAGE_NT_HEADERS64 *)&f[0x40]; nt->Signature = IMAGE_NT_SIGNATURE;
    nt->FileHeader.Machine = IMAGE_FILE_MACHINE_AMD64; nt->FileHeader.NumberOfSections = 1; nt->FileHeader.SizeOfOptionalHeader = sizeof(IMAGE_OPTIONAL_HEADER64); nt->FileHeader.Characteristics = IMAGE_FILE_EXECUTABLE_IMAGE | IMAGE_FILE_DLL | IMAGE_FILE_LARGE_ADDRESS_AWARE;
    auto &o = nt->OptionalHeader; o.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC; o.ImageBase = 0x180000000; o.SectionAlignment = 0x1000; o.FileAlignment = 0x200; o.MajorOperatingSystemVersion = o.MajorSubsystemVersion = 6; o.SizeOfInitializedData = raw;
    o.SizeOfImage = 0x1000 + virt; o.SizeOfHeaders = 0x200; o.Subsystem = IMAGE_SUBSYSTEM_WINDOWS_GUI; o.DllCharacteristics = IMAGE_DLLCHARACTERISTICS_NX_COMPAT | IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE; o.NumberOfRvaAndSizes = 16;
    o.DataDirectory[IMAGE_DIRECTORY_ENTRY_RESOURCE] = { 0x1000, size };
    auto s = IMAGE_FIRST_SECTION(nt); memcpy(s->Name, ".rsrc", 5); s->Misc.VirtualSize = size; s->VirtualAddress = 0x1000; s->SizeOfRawData = raw; s->PointerToRawData = 0x200; s->Characteristics = IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ;
    DWORD *d = (DWORD *)&f[0x200]; const DWORD id[3] = { 16, 1, 0x409 };        // type, name, language: three directories with one entry each
    for (int i = 0; i < 3; i++) { DWORD *q = d + i * 6; q[3] = 1u << 16; q[4] = id[i]; q[5] = i < 2 ? 0x80000000u | (i + 1) * 24 : 72; }
    d[18] = 0x1000 + 0x58; d[19] = (DWORD)data.size();
    memcpy(&f[0x200 + 0x58], data.data(), data.size());
    return f;
}
std::string Target(const std::vector<std::wstring> &in)
{
    Save(DLL, Image(Bytes(in.at(0))));
    CVersionInfo v(DLL); unsigned a = 0, b = 0; bool k = v.GetFixedFileVersion(a, b);
    return Num(k) + " " + Hex(a) + " " + Hex(b) + " " + Esc(v.GetFileVersion()) + Esc(v.GetCompanyName()) + Esc(v.GetFileDescription()) + Esc(v.GetInternalName()) + Esc(v.GetLegalCopyright()) + Esc(v.GetOriginalFilename()) + Esc(v.GetProductVersion()) + Esc(v.GetComments()) + Esc(v.GetSpecialBuild()) + Esc(v.GetPrivateBuild());
}
