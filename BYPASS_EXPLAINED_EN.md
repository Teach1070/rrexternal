# No driver? No problem.
### A UEFI-based bypass for EAC when you don't have a signed driver

---

## Before you read the doc

I found a way to bypass EAC **without a driver at all**.

Boot a tiny **UEFI runtime driver** from a USB stick; it runs *before* Windows, so EAC's
driver blocklist, DSE and handle stripping never see it — it's not a Windows driver, not
signed, and never opens a handle. You then talk to it through
`NtSetSystemEnvironmentValueEx`, a completely normal Windows API.

**No driver to sign. No driver to map. No handle to strip. Just a USB stick.**

The rest of this doc explains how it works, why each EAC layer fails to fire, and the
honest limits (behavioural bans still get you).

---

## TL;DR

**You don't need a driver at all.**

Booting a tiny **UEFI runtime driver** from a USB stick puts the memory-reading code
*before* Windows starts. EAC's driver blocklist, DSE, and handle stripping never see it,
because it isn't a Windows driver, isn't signed, and never opens a handle.

You then talk to it through a normal, documented Windows API call.

> No driver to sign. No driver to map. No handle to strip. Just a USB stick.

---

## Who this is for

People who hit this wall:

- "I can't load my driver — **EAC's blocklist rejects it**."
- "I don't have an **EV certificate** and I'm not paying $400/year just to sign one."
- "`kdmapper` / vulnerable-driver routes are **blocked on current Windows**."
- "I need an external cheat but **`OpenProcess` gets stripped** instantly."

If that's you, this route sidesteps all of it.

---

## The problem: EAC defends four layers at once

| EAC protection | what it normally does | why it stops you |
|---|---|---|
| **Driver blocklist** | refuses to load unsigned / known-vulnerable drivers | your mapped driver is rejected |
| **DSE** (Driver Signature Enforcement) | only signed drivers load | you have no signing certificate |
| **Handle stripping** | removes `OpenProcess` handles on the game | `ReadProcessMemory` dies instantly |
| **Anti-injection** | detects DLLs, manual maps, hooks | internal cheats get caught |

Every classic path — external reader, kernel driver, DLL injection — is blocked or
heavily watched.

**The key realisation:** *all four of those defences live inside Windows.* EAC is a
Windows service plus a Windows kernel driver. Anything running **below** Windows is out
of its reach.

---

## The idea: own the memory before Windows boots

The UEFI firmware runs **before** the OS. With Secure Boot off, you can boot a USB
stick, run your own EFI application from the UEFI shell, and have it stay resident as a
**UEFI runtime driver** while Windows starts on top of it.

Layout on the stick:

```
USB:\EFI\Boot\bootx64.efi     <- UEFI shell
USB:\startup.nsh              <- executed automatically by the shell
USB:\memory.efi               <- our UEFI runtime driver
```

`startup.nsh`:

```
@echo -off
load memory.efi
```

The shell `load`s the driver, it registers for runtime services, control passes to
Windows **without** unloading it.

Analogy: EAC is the bouncer at the front door with a list. We didn't try to sneak past
him — we came in through the **cellar**, which isn't on his list because drivers don't
live there.

---

## The plumbing: how user mode talks to it

A UEFI runtime driver keeps its runtime services alive after `ExitBootServices`, and
Windows itself still calls `SetVariable` / `GetVariable` (it stores things in NVRAM).
So the driver **hooks `SetVariable`**: when the variable name matches ours, instead of
writing NVRAM it treats the payload as a command buffer.

```
user mode (our overlay)
   │   NtSetSystemEnvironmentValueEx(L"Alex", &guid, cmd, sizeof(cmd), ...)
   ▼
firmware: SetVariable  ──►  memory.efi  (our hook)
                               │
                               ├─ resolves kernel exports via a pid-4 read
                               │   (PsLookupProcessByProcessId, PsGetProcessPeb,
                               │    MmCopyVirtualMemory)
                               │
                               └─ MmCopyVirtualMemory(pid, addr, ...)
                                   writes the result back into the same buffer

   ▲   GetVariable(L"Alex")  ──►  reply
   │
user mode reads the command buffer back
```

**Why `PsLookupProcessByProcessId` matters:** it returns the `EPROCESS` for a PID
**without opening a handle**. No handle means nothing for EAC's handle callbacks to
strip and nothing to log.

The command buffer is a small struct: operation id (`init` / `read` / `write`), target
PID, address, size, and an inline data area. Fields are scrambled with a magic constant
so a casual dump of NVRAM doesn't look like a cheat protocol.

`NtSetSystemEnvironmentValueEx` is an ordinary, legitimate Windows API — every driver
installer and firmware updater calls the same function.

---

## Why this gets past each EAC layer

| EAC layer | why it does not fire |
|---|---|
| Driver blocklist | **no Windows driver is loaded** — nothing to block |
| DSE | **nothing to sign** — again, no Windows driver |
| Handle stripping | **no handle is ever opened** — we resolve by PID inside the kernel call |
| Anti-injection | **no code is injected** — the game process is untouched |
| User-mode process scan | we are an ordinary process calling a documented API |

EAC sees: a normal process making a normal API call. The code doing the actual memory
copy lives in firmware, which EAC does not police.

---

## What this does *not* protect you from

Be honest about the limits:

1. **Behavioural bans.** Reports, replays, impossible aim. By far the #1 ban reason, and
   no memory technique helps you here.
2. **The EFI channel is theoretically observable.** A kernel anti-cheat *could* hook
   `NtSetSystemEnvironmentValueEx` / `SetVariable` and spot a variable named `Alex`.
   Rare for small titles — do not assume it holds for big ones.
3. **Firmware-level inspection.** Anti-cheats that load extremely early (especially
   ring-0-with-hypervisor designs like Vanguard) are actively hunting exactly this class
   of trick. Expect this route to be unreliable there.
4. **Secure Boot / boot order.** Booting the stick usually means disabling Secure Boot or
   changing boot order — itself a signal a careful AC can notice.
5. **The overlay is on screen.** Screenshots and streams are a manual ban.

> TL;DR — this defeats the *driver / handle / injection* detection class, which covers a
> lot of small and mid-size titles. It is not a universal key, and it does nothing about
> getting banned for how you play.

---

## Building your own

- You need the **EDK2** UEFI SDK to build a `.efi`.
- `MmCopyVirtualMemory` is **not** a UEFI primitive — it's a **Windows** kernel export.
  Resolve it from `ntoskrnl.exe` by walking the PE export table with your pid-4 read
  primitive once Windows is up.
- Bootstrap: `EnumDeviceDrivers` gives you `ntoskrnl.exe`'s base from user mode; then
  read the PE headers through **pid 4** (the `System` process).
- Keep the runtime driver **tiny**. It lives in firmware memory until reboot and every
  bug is a boot hang.
- Change the variable name / GUID / magic constant. There is no reason to reuse `Alex`.
- **Test on a throwaway Windows install.** A bad runtime driver can brick the boot until
  you clear NVRAM or boot into recovery.

---

## In this repo

| file | role |
|---|---|
| `client\efi_mem.cpp` / `efi_mem.h` | user-mode side of the protocol |
| `usb_efi\` | stick contents (`memory.efi`, `startup.nsh`, shell) |
| `format_usb.bat` | prepares the stick |
| `rr_esp.exe` | the overlay that uses the primitive |

The technique (UEFI runtime driver + `SetVariable` hook + `MmCopyVirtualMemory`) is well
documented in the public cheating community; this is one concrete implementation of it.
Game-specific offsets are intentionally **not** included — they change every patch.