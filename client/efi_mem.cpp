// efi_mem.cpp — UEFI runtime-driver client (skeeza). protocol: write a MemoryCommand to a
// UEFI variable; the driver's SetVariable hook runs it via MmCopyVirtualMemory
// (pid 4 = System -> CopyMem = arbitrary kernel read, used to resolve ntoskrnl exports).
#include "efi_mem.h"
#include <winternl.h>
#include <vector>
#include <cstring>
#include <cstdio>

#ifndef NT_SUCCESS
#define NT_SUCCESS(x) (((NTSTATUS)(x)) >= 0)
#endif

#define BASE_OP     0x12824
#define CMD_MAGIC   ((int)(BASE_OP * 0x54642))
#define OP_INIT     (BASE_OP * 0x612)
#define OP_RW       (BASE_OP * 0x823)
#define OP_BASE     (BASE_OP * 0x289)

typedef struct { int magic; int operation; unsigned long long data[6]; } MemoryCommand;

typedef NTSTATUS(NTAPI* RtlAdjustPrivilege_t)(ULONG, BOOLEAN, BOOLEAN, PBOOLEAN);
typedef NTSTATUS(NTAPI* NtSetSystemEnvironmentValueEx_t)(PUNICODE_STRING, GUID*, PVOID, ULONG, ULONG);

static RtlAdjustPrivilege_t pRtlAdjust = nullptr;
static NtSetSystemEnvironmentValueEx_t pSetEnv = nullptr;
static uint64_t g_psLookup = 0, g_psPeb = 0, g_mmCopy = 0;
static bool g_ready = false;
static const wchar_t* g_varname = L"Alex";

static bool send_cmd(MemoryCommand* cmd) {
    UNICODE_STRING name;
    name.Buffer = (wchar_t*)g_varname;
    name.Length = (USHORT)(wcslen(g_varname) * sizeof(wchar_t));
    name.MaximumLength = name.Length + sizeof(wchar_t);
    GUID g = { 0 };
    NTSTATUS s = pSetEnv(&name, &g, cmd, sizeof(MemoryCommand), 0x7);
    return NT_SUCCESS(s);
}

// kernel read through pid 4 -> CopyMem
static bool read_kernel(uint64_t addr, void* out, size_t size) {
    MemoryCommand cmd = {};
    cmd.magic = CMD_MAGIC;
    cmd.operation = OP_RW;
    cmd.data[0] = 4;
    cmd.data[1] = addr;
    cmd.data[2] = GetCurrentProcessId();
    cmd.data[3] = (unsigned long long)out;
    cmd.data[4] = size;
    return send_cmd(&cmd);
}

// send INIT and return the driver's ack (1 = hook matched and ran)
static int send_init(uint64_t psLookup, uint64_t psPeb, uint64_t mmCopy) {
    int result = 0;
    MemoryCommand cmd = {};
    cmd.magic = CMD_MAGIC;
    cmd.operation = OP_INIT;
    cmd.data[0] = psLookup;
    cmd.data[1] = psPeb;
    cmd.data[2] = mmCopy;
    cmd.data[3] = (unsigned long long)&result;
    send_cmd(&cmd);
    return result;
}

bool Mem::open(const wchar_t*) {
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    pRtlAdjust = (RtlAdjustPrivilege_t)GetProcAddress(ntdll, "RtlAdjustPrivilege");
    pSetEnv = (NtSetSystemEnvironmentValueEx_t)GetProcAddress(ntdll, "NtSetSystemEnvironmentValueEx");
    if (!pRtlAdjust || !pSetEnv) { printf("[efi] ntdll exports missing\n"); return false; }
    BOOLEAN was = FALSE;
    pRtlAdjust(22, TRUE, FALSE, &was);   // SeSystemEnvironmentPrivilege

    HMODULE psapi = GetModuleHandleW(L"psapi.dll");
    if (!psapi) psapi = LoadLibraryW(L"psapi.dll");
    typedef BOOL(WINAPI* EDD_t)(LPVOID*, DWORD, LPDWORD);
    typedef DWORD(WINAPI* GDB_t)(LPVOID, LPWSTR, DWORD);
    EDD_t EnumDeviceDrivers_ = (EDD_t)GetProcAddress(psapi, "EnumDeviceDrivers");
    GDB_t GetDeviceDriverBaseNameW_ = (GDB_t)GetProcAddress(psapi, "GetDeviceDriverBaseNameW");
    if (!EnumDeviceDrivers_ || !GetDeviceDriverBaseNameW_) { printf("[efi] psapi exports missing\n"); return false; }

    DWORD needed = 0;
    EnumDeviceDrivers_(nullptr, 0, &needed);
    if (!needed) { printf("[efi] EnumDeviceDrivers size=0\n"); return false; }
    std::vector<LPVOID> bases(needed / sizeof(LPVOID));
    if (!EnumDeviceDrivers_(bases.data(), needed, &needed)) { printf("[efi] EnumDeviceDrivers failed\n"); return false; }
    uint64_t ntos = 0;
    for (size_t i = 0; i < needed / sizeof(LPVOID); i++) {
        wchar_t name[64] = { 0 };
        GetDeviceDriverBaseNameW_(bases[i], name, 64);
        if (_wcsicmp(name, L"ntoskrnl.exe") == 0) { ntos = (uint64_t)bases[i]; break; }
    }
    if (!ntos) { printf("[efi] ntoskrnl.exe base not found\n"); return false; }
    printf("[efi] ntoskrnl base = 0x%llX\n", ntos);

    // 1. probe which variable name the loaded driver accepts (INIT needs no kernel read)
    const wchar_t* candidates[] = { L"Alex", L"FastBootOption", L"nigctl", L"WinKernelInterface", L"memory", L"Memory", L"nigctl.sys" };
    bool matched = false;
    for (const wchar_t* n : candidates) {
        g_varname = n;
        int r = send_init(0, 0, 0);
        printf("[efi] probe '%ls' -> init result=%d\n", n, r);
        if (r == 1) { matched = true; break; }
    }
    if (!matched) {
        printf("[efi] no variable name matched -> driver protocol is obfuscated/different\n");
        return false;
    }
    printf("[efi] variable name matched: %ls\n", g_varname);

    // 2. resolve ntoskrnl exports through the kernel-read primitive
    IMAGE_DOS_HEADER dos;
    if (!read_kernel(ntos, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE) {
        printf("[efi] ntos DOS read failed (magic=%04X)\n", (unsigned)dos.e_magic);
        return false;
    }
    IMAGE_NT_HEADERS64 nt;
    if (!read_kernel(ntos + dos.e_lfanew, &nt, sizeof(nt)) || nt.Signature != IMAGE_NT_SIGNATURE) {
        printf("[efi] ntos NT header read failed\n");
        return false;
    }
    auto& ed = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (!ed.VirtualAddress) { printf("[efi] no export dir\n"); return false; }
    std::vector<unsigned char> exp(ed.Size);
    if (!read_kernel(ntos + ed.VirtualAddress, exp.data(), ed.Size)) { printf("[efi] export read failed\n"); return false; }
    auto* e = (IMAGE_EXPORT_DIRECTORY*)exp.data();
    uint64_t delta = (uint64_t)exp.data() - ed.VirtualAddress;
    auto names = (uint32_t*)(e->AddressOfNames + delta);
    auto ords = (uint16_t*)(e->AddressOfNameOrdinals + delta);
    auto funcs = (uint32_t*)(e->AddressOfFunctions + delta);
    for (uint32_t i = 0; i < e->NumberOfNames; i++) {
        const char* n = (const char*)(names[i] + delta);
        if (_stricmp(n, "PsLookupProcessByProcessId") == 0) g_psLookup = ntos + funcs[ords[i]];
        else if (_stricmp(n, "PsGetProcessPeb") == 0) g_psPeb = ntos + funcs[ords[i]];
        else if (_stricmp(n, "MmCopyVirtualMemory") == 0) g_mmCopy = ntos + funcs[ords[i]];
    }
    printf("[efi] exports: psLookup=0x%llX psPeb=0x%llX mmCopy=0x%llX\n", g_psLookup, g_psPeb, g_mmCopy);
    if (!g_psLookup || !g_psPeb || !g_mmCopy) return false;

    // 3. re-init with the real function pointers
    int r = send_init(g_psLookup, g_psPeb, g_mmCopy);
    printf("[efi] re-init result=%d\n", r);
    g_ready = (r == 1);
    return g_ready;
}

static bool rw(uint64_t src_pid, uint64_t src_addr, uint64_t dst_pid, uint64_t dst_addr, size_t size) {
    uint64_t result = 0;
    MemoryCommand cmd = {};
    cmd.magic = CMD_MAGIC;
    cmd.operation = OP_RW;
    cmd.data[0] = src_pid;
    cmd.data[1] = src_addr;
    cmd.data[2] = dst_pid;
    cmd.data[3] = dst_addr;
    cmd.data[4] = size;
    cmd.data[5] = (unsigned long long)&result;
    return send_cmd(&cmd);
}

bool Mem::read(uint64_t pid, uint64_t addr, void* out, size_t size) {
    if (!g_ready) return false;
    return rw(pid, addr, GetCurrentProcessId(), (uint64_t)out, size);
}
bool Mem::write(uint64_t pid, uint64_t addr, const void* in, size_t size) {
    if (!g_ready) return false;
    return rw(GetCurrentProcessId(), (uint64_t)in, pid, addr, size);
}

// GameAssembly.dll base via PEB -> LDR -> InLoadOrderModuleList (all read through the driver)
bool Mem::module(uint64_t pid, const wchar_t* name, uint64_t& base, uint64_t& size) {
    if (!g_ready) return false;
    uint64_t peb = 0;
    {
        MemoryCommand cmd = {};
        cmd.magic = CMD_MAGIC;
        cmd.operation = OP_BASE;
        cmd.data[0] = pid;
        cmd.data[1] = (unsigned long long)&peb;
        send_cmd(&cmd);
    }
    if (!peb) return false;
    uint64_t ldr = 0;
    if (!read(pid, peb + 0x18, &ldr, 8) || !ldr) return false;
    uint64_t head = 0;
    if (!read(pid, ldr + 0x10, &head, 8)) return false;
    uint64_t headAddr = ldr + 0x10;
    uint64_t entry = head;
    for (int i = 0; i < 2048 && entry != headAddr; i++) {
        uint64_t dllBase = 0;
        uint32_t imgSize = 0;
        USHORT nameLen = 0;
        uint64_t nameBuf = 0;
        if (!read(pid, entry + 0x30, &dllBase, 8)) break;
        read(pid, entry + 0x40, &imgSize, 4);
        read(pid, entry + 0x58, &nameLen, 2);
        read(pid, entry + 0x60, &nameBuf, 8);
        if (nameLen >= 2 && nameLen < 128 && nameBuf) {
            wchar_t buf[64] = { 0 };
            read(pid, nameBuf, buf, nameLen);
            if (_wcsicmp(buf, name) == 0) { base = dllBase; size = imgSize; return true; }
        }
        uint64_t next = 0;
        if (!read(pid, entry, &next, 8)) break;
        entry = next;
    }
    return false;
}
