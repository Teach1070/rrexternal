# Read process memory without a driver — UEFI runtime driver tutorial

A step-by-step tutorial for building a **memory read/write primitive** that works on a
process you have no handle to and no Windows driver for. It is written from scratch, so
you can reproduce it on your own project.

**What you get:** arbitrary read/write on any process (given its PID) from user mode,
with no driver loaded, no handle opened, and no code injected.

**Why you'd want it:** kernel anti-cheats block unsigned drivers, strip handles and
detect injection. This technique does none of those three things.

---

## 0. Prerequisites

- **EDK2** (UEFI SDK) to build `.efi` binaries
- **Visual Studio** (or any MSVC toolchain) for the user-mode side
- a **USB stick** (any size, will be formatted FAT32)
- a machine where you can **disable Secure Boot** and change the boot order
- **a throwaway Windows install for testing** — a bad runtime driver can hang the boot

Test target for the examples: any process you own, e.g. `notepad.exe`. Never start with a
protected game.

---

## 1. Understand the three pieces

```
   ┌──────────────────────────┐
   │  user-mode client (.exe) │   "read 8 bytes at 0x1234 of pid 4242"
   └────────────┬─────────────┘
                │  NtSetSystemEnvironmentValueEx(variable = "MyVar", payload = command)
                ▼
   ┌──────────────────────────┐
   │  UEFI firmware           │   SetVariable  ── hook ──►  our handler
   │  (still alive at runtime)│
   └────────────┬─────────────┘
                │  MmCopyVirtualMemory(pid, ...)
                ▼
   ┌──────────────────────────┐
   │  target process memory   │
   └──────────────────────────┘
```

1. **A UEFI runtime driver** that stays resident after Windows boots and exposes a
   command interface.
2. **A command channel** — a fake EFI variable. Writing it calls our hook; reading it
   returns the result.
3. **A user-mode client** that speaks that protocol.

---

## 2. Write the UEFI runtime driver

Create an EDK2 application with one source file plus an INF. The skeleton:

```c
#include <Uefi.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>

static EFI_SET_VARIABLE        gOriginalSetVariable;
static EFI_GET_VARIABLE        gOriginalGetVariable;
static BOOLEAN                 gActive = TRUE;
static UINT8                   gReply[0x1000];

// your command struct
typedef struct {
    UINT32 Operation;     // 1 = init, 2 = read, 3 = write
    UINT32 Pid;
    UINT64 Address;
    UINT32 Size;
    UINT8  Data[0x400];
} COMMAND;

static EFI_STATUS EFIAPI HookSetVariable(
    CHAR16 *VariableName, EFI_GUID *VendorGuid,
    UINT32 Attributes, UINTN DataSize, VOID *Data)
{
    // is this our variable?
    if (StrCmp(VariableName, L"MyVariableName") == 0) {
        if (Data && DataSize >= sizeof(COMMAND)) {
            COMMAND *cmd = (COMMAND *)Data;
            HandleCommand(cmd);           // does the actual work
            // publish the answer where GetVariable can pick it up
            gReplySize = sizeof(COMMAND);
            CopyMem(gReply, cmd, sizeof(COMMAND));
        }
        return EFI_SUCCESS;               // pretend the write succeeded, don't touch NVRAM
    }
    return gOriginalSetVariable(VariableName, VendorGuid, Attributes, DataSize, Data);
}

EFI_STATUS EFIAPI UefiMain(EFI_HANDLE Image, EFI_SYSTEM_TABLE *Table)
{
    // save the originals, install our hooks, stay resident
    gOriginalSetVariable = gRT->SetVariable;
    gOriginalGetVariable = gRT->GetVariable;
    gRT->SetVariable     = HookSetVariable;
    gRT->GetVariable     = HookGetVariable;

    // register for runtime so we survive ExitBootServices
    gBS->CreateEventEx(EVT_NOTIFY_SIGNAL, TPL_NOTIFY, OnExitBootServices,
                       NULL, &gEfiEventExitBootServicesGuid, &gRuntimeEvent);
    return EFI_SUCCESS;   // do NOT unload
}
```

Key points:

- **Hook `SetVariable`** — it is the write path used by user mode and it still works at
  runtime.
- **Hook `GetVariable`** too, so user mode can read the answer back.
- **Never write real NVRAM.** Return `EFI_SUCCESS` without forwarding; this avoids filling
  the variable store and avoids leaving traces.
- **Call `SetVirtualAddressMap` handling.** Runtime code must convert pointers after
  `ExitBootServices`; register an `EvtSignalVirtualAddressChange` event and convert every
  stored pointer with `gRT->ConvertPointer`. Skipping this is the #1 cause of "works in
  the shell, crashes under Windows".

Example of the conversion:

```c
static VOID EFIAPI OnVirtualAddressChange(EFI_EVENT Event, VOID *Context)
{
    gRT->ConvertPointer(0, (VOID **)&gOriginalSetVariable);
    gRT->ConvertPointer(0, (VOID **)&gOriginalGetVariable);
}
```

Build it with EDK2 (`build -p ... -a X64 -t VS2019`), you get a small `.efi`.

---

## 3. Make Windows boot it

The driver has to be loaded **before** Windows starts, and stay resident.

```
USB:\EFI\Boot\bootx64.efi     <- UEFI shell (or your own loader)
USB:\startup.nsh              <- runs automatically
USB:\MyRuntimeDrv.efi         <- the driver you just built
```

`startup.nsh`:

```
@echo -off
load MyRuntimeDrv.efi
```

Boot order: firmware boots the stick → shell runs `startup.nsh` → driver loads and hooks
→ the shell then continues and boots Windows. The driver is still alive.

Make sure `bootx64.efi` is a shell that **chains to Windows** after `startup.nsh`
(default shell behaviour: it returns, the firmware continues to the next entry).

---

## 4. Get the kernel primitives

`MmCopyVirtualMemory` is a **Windows kernel export**, not a UEFI primitive. Your runtime
driver runs in a context where Windows is already up, so you resolve it from
`ntoskrnl.exe`'s export table.

Bootstrap, without any handle:

1. From **user mode**, `EnumDeviceDrivers()` gives you the loaded kernel base addresses;
   match `GetDeviceDriverBaseNameW == "ntoskrnl.exe"`.
2. Hand that base address to your driver.
3. Read the PE headers through **PID 4** (the `System` process) using the same primitive —
   `MmCopyVirtualMemory` on **pid 4 copies kernel memory**.
4. Walk `IMAGE_DIRECTORY_ENTRY_EXPORT` and find:

| export | use |
|---|---|
| `PsLookupProcessByProcessId` | get `EPROCESS` from a PID — **no handle involved** |
| `PsGetProcessPeb` | optional, to find the game's module list |
| `MmCopyVirtualMemory` | the actual copy |

`PsLookupProcessByProcessId` is the important one: it is the handle-free way to name a
process, which is exactly what makes EAC's handle stripping irrelevant.

Pseudo-code for the read operation:

```c
NTSTATUS DoRead(UINT32 Pid, UINT64 Address, VOID *Out, UINT32 Size)
{
    PEPROCESS Process = NULL;
    if (PsLookupProcessByProcessId((HANDLE)(UINT64)Pid, &Process) != STATUS_SUCCESS)
        return STATUS_NOT_FOUND;

    SIZE_T bytes = 0;
    NTSTATUS s = MmCopyVirtualMemory(Process, (PVOID)Address,
                                     PsGetCurrentProcess(), Out,
                                     Size, KernelMode, &bytes);
    ObDereferenceObject(Process);
    return s;
}
```

Write is the same call with source and destination swapped.

---

## 5. Write the user-mode client

User mode only needs `ntdll`:

```c
typedef NTSTATUS (NTAPI *pNtSetSystemEnvironmentValueEx)(
    PUNICODE_STRING VariableName, LPGUID VendorGuid,
    PVOID Value, ULONG ValueLength, ULONG Attributes);

static pNtSetSystemEnvironmentValueEx SetEnv =
    (pNtSetSystemEnvironmentValueEx)GetProcAddress(
        GetModuleHandleW(L"ntdll.dll"), "NtSetSystemEnvironmentValueEx");

bool Send(COMMAND *cmd)
{
    UNICODE_STRING name;
    RtlInitUnicodeString(&name, L"MyVariableName");
    GUID guid = {0};                          // null GUID: nothing is written to NVRAM anyway
    return SetEnv(&name, &guid, cmd, sizeof(*cmd), 0) >= 0;
}
```

Then reading is just:

```c
COMMAND c = {0};
c.Operation = 2;          // read
c.Pid       = targetPid;
c.Address   = 0x7FF700001234;
c.Size      = 8;
Send(&c);                 // driver wrote the 8 bytes into c.Data
uint64_t value; memcpy(&value, c.Data, 8);
```

**Obfuscate it a bit.** Multiply the operation ids and the magic fields by a constant, and
scramble the payload, so a raw NVRAM / API trace does not obviously read as a cheat
protocol:

```c
c.Operation = 2 * 0x54642;
c.Magic     = 0x12824 * 0x54642;
```

---

## 6. Order of operations at runtime

The driver cannot resolve `ntoskrnl` exports until Windows is up, so sequence it:

1. Driver loads, hooks `SetVariable` / `GetVariable`, returns.
2. Windows boots.
3. Client calls `EnumDeviceDrivers`, gets `ntoskrnl` base.
4. Client sends `init` with that base → driver resolves the three exports.
5. Client sends `read` / `write` freely from then on.

If a call fails with "not initialised", just re-send `init`.

---

## 7. Testing safely

Work up in this order — each step isolates one failure:

1. **Shell only.** Does `load MyRuntimeDrv.efi` return success in the UEFI shell?
2. **Echo test.** From Windows, send a command and check the driver wrote it back into
   the buffer. No memory access yet.
3. **Self read.** Read 8 bytes at a known address of your own test process.
4. **Kernel read.** Read `ntoskrnl`'s DOS header (`MZ` = `0x5A4D`) through pid 4. If that
   works, the whole chain is correct.
5. **Target.** Only now point it at the real process.

If step 1–3 work but 4 fails, it's almost always a missed
`ConvertPointer` / virtual-address-map problem.

---

## 8. Limitations and risks

- **Secure Boot must be off** (or keyed by you). Changing boot order / disabling Secure
  Boot is itself visible to a careful anti-cheat.
- Firmware-level inspection can find this. Anti-cheats that load extremely early, or that
  run a hypervisor, are specifically hunting this class of trick.
- The channel is an ordinary API — but a hooked `NtSetSystemEnvironmentValueEx` would see
  it, so change the names and constants and do not assume it is invisible to everyone.
- **It does nothing about behavioural detection.** Reports, replays and impossible aim are
  the number one ban reason; this technique is irrelevant to that.
- A buggy runtime driver can hang the boot. Keep it tiny, test on a disposable install,
  and keep a recovery USB.

---

## 9. Summary

| layer of the usual detection | effect here |
|---|---|
| driver blocklist | nothing to block — no Windows driver |
| DSE | nothing to sign |
| handle stripping | no handle — `PsLookupProcessByProcessId` by PID |
| injection detection | no code in the target process |

You end up with a **memory read/write primitive** obtained below the OS, reachable from a
normal user-mode process through a documented API.