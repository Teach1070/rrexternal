// efi_mem.h — UEFI-driver memory client. talks to the "skeeza" EFI runtime driver via a UEFI variable.
// bypasses DSE, the driver blocklist and EAC: no Windows driver, no device, no handle.
#pragma once
#include <windows.h>
#include <cstdint>

class Mem {
public:
    bool open(const wchar_t* = nullptr);   // resolve ntoskrnl exports + init the EFI driver
    void close() {}
    bool read(uint64_t pid, uint64_t addr, void* out, size_t size);
    bool write(uint64_t pid, uint64_t addr, const void* in, size_t size);
    bool module(uint64_t pid, const wchar_t* name, uint64_t& base, uint64_t& size);

    template <typename T>
    bool read(uint64_t pid, uint64_t addr, T& out) { return read(pid, addr, &out, sizeof(T)); }
};
