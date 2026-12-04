# ReactOS-derived headers for DiscImageCreator

## 1. Source and scope

- **Upstream repository:** https://github.com/reactos/reactos
- **Location in DiscImageCreator:** `_compat/reactos/`
- **Entry point:** `_compat/winCompat.h` (native Linux/macOS compatibility layer).

Eleven upstream source headers are used. Seven are retained in substantially full form; four are used as sources for selected declarations in five smaller headers. `dic_reactos_config.h` is local support code.

## 2. License and attribution

All eleven supplied originals explicitly declare Public Domain status. The original contributor, package and warranty notices are retained in the derived headers. Some originals refer to `DISCLAIMER` or `DISCLAIMER.PD`; those separate files were not supplied with the ReactOS snapshot and are not present in this directory. Obtain the applicable notices from the corresponding upstream revision before public redistribution. Do not assume that the notices for the separately supplied MinGW-w64 revision automatically cover these ReactOS files. The upstream-derived files are not relicensed under DiscImageCreator's Apache-2.0 license.

## 3. Common adaptations

- Adapt Windows 32-bit protocol/ABI fields from `ULONG`, `DWORD` and `LONG` to `UINT` or `INT`, and adjust affected pointer aliases, where needed for LP64 hosts. Do not globally redefine the existing native `ULONG`, `DWORD` or `LONG` aliases.
- Use private `DIC_ROS_*` constants to select Windows 7-era declarations instead of defining global Windows target macros. Host pointer width is tested with `__SIZEOF_POINTER__` in the affected declarations.
- Replace upstream packing helper includes with scoped `#pragma pack(push, 1)` / `#pragma pack(pop)` where the packed layout is retained. Additional packing/layout changes are described per header below; `DVD_READ_STRUCTURE` is a deliberate exception.
- Use native `wchar_t` for `WCHAR` in the compatibility layer, but use fixed-width units for the CD-TEXT wire representation.
- Use local compatibility definitions supplied by `dic_reactos_config.h` and the sibling headers rather than importing the full Windows SDK environment.

## 4. Header-by-header changes

### `dic_reactos_config.h`

- **Source:** DiscImageCreator-specific; no corresponding upstream header.
- **Scope:** Local configuration and annotation shims.
- **Changes from the original:**
  - Defines `DIC_ROS_WINNT` as `0x0601` and `DIC_ROS_NTDDI_VERSION` as `0x06010000`; supplies the private XP, WS03, Vista, Win8, WinBlue and Win10 version constants.
  - Provides anonymous structure/union markers, `ANYSIZE_ARRAY`, `C_ASSERT`, `DECLSPEC_ALIGN`, SAL no-op annotations, `FORCEINLINE` and `__MINGW_EXTENSION` for native GCC/Clang.
  - Provides `RTL_SIZEOF_THROUGH_FIELD` and `RTL_CONTAINS_FIELD` for the SCSI sense helpers. Does not define `_WIN32`, `_MSC_VER` or the global `NTDDI_VERSION`.

### `minwindef_macros.h`

- **Source:** [`minwindef.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/minwindef.h)
- **Scope:** Selected min/max and integer byte/word macros.
- **Changes from the original:**
  - Extracts `min`, `max`, `MAKEWORD`, `MAKELONG`, `LOWORD`, `HIWORD`, `LOBYTE` and `HIBYTE`; replaces the original outer guard with `#pragma once`.
  - Omits the upstream `NOMINMAX` wrapper but retains the individual `#ifndef` guards for `min` and `max`.
  - Changes the shifted intermediate in `MAKELONG` from `DWORD` to `UINT` for 32-bit arithmetic; retains the final `LONG` cast and the existing GCC diagnostic push/ignored `-Wconversion`/pop around that definition.

### `minwindef_types.h`

- **Source:** [`minwindef.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/minwindef.h)
- **Scope:** Selected fundamental types and constants.
- **Changes from the original:**
  - Extracts `TRUE`, `FALSE`, `far`, `near`, `CONST`, scalar types and pointer aliases, including `BOOL`, `BYTE`, `WORD`, `DWORD`, `INT`, `UINT` and `LPCVOID`.
  - Retains the native `unsigned long DWORD` and `long *LPLONG` alternatives without `__ROS_LONG64__` branching. `ULONG` is supplied by the surrounding native layer.
  - Omits Windows target macros, calling conventions, handle declarations, path limits and the `winnt.h` dependency; uses `#pragma once`.

### `ntddcdrm.h`

- **Source:** [`ntddcdrm.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/ntddcdrm.h)
- **Scope:** Substantially complete CD-ROM IOCTL header.
- **Changes from the original:**
  - Changes 32-bit `ULONG` fields to `UINT` in `CDROM_DISK_DATA`, `RAW_READ_INFO`, `CDROM_EXCLUSIVE_ACCESS`, `CDROM_SET_STREAMING` and `CDROM_PERFORMANCE_REQUEST` (including size/time/LBA fields).
  - Renames the ATIP descriptor's three-bit `Reserved6` field to `DiscSubType`, retaining its position and width.
  - Changes `CDROM_TOC_CD_TEXT_DATA_BLOCK.WText[6]` from `WCHAR` to `UINT16` and adds a one-byte packing scope around that structure and `CDROM_TOC_CD_TEXT_DATA`. The 12-byte text union and two-byte CRC remain in the wire layout; the pack is 18 bytes.

### `ntddcdvd.h`

- **Source:** [`ntddcdvd.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/ntddcdvd.h)
- **Scope:** Substantially complete DVD IOCTL header.
- **Changes from the original:**
  - Changes `DVD_SESSION_ID`, DVD copy-protection key length/flags, AACS layer numbers and AACS sector-count fields from `ULONG` to `UINT`. `CAACS_LAYER_NUMBER` is currently `const UINT`, preserving upstream const qualification.
  - Removes the upstream one-byte packing scope for `DVD_READ_STRUCTURE`, retaining the native DiscImageCreator request layout. This is not an assertion of Windows binary ABI compatibility.
  - For `DVD_LAYER_DESCRIPTOR`, replaces the upstream packing includes with local one-byte packing, changes the three sector-address fields to `UINT`, removes upstream `Reserved6` after the BCA flag, and adds a 17-byte `static_assert`. This models the 17-byte physical-format common prefix (MMC-6 rev. 2g, Table 32), rather than the original 18-byte packed declaration.
  - Extends `DVD_RPC_KEY` with a union exposing both `Reserved2[1]` and `Reserved02` at the same byte position.
  - The related local `../win_optical.h` contains `DVD_FULL_LAYER_DESCRIPTOR` with assertions for the 2048-byte payload and the media-specific data offset of 17.

### `ntdddisk.h`

- **Source:** [`ntdddisk.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/ntdddisk.h)
- **Scope:** Substantially complete disk IOCTL header.
- **Changes from the original:**
  - Changes affected 32-bit fields and pointer aliases in disk geometry, partition/layout, cache, SMART and other disk request declarations to `UINT`/`INT` and corresponding pointer types; retains 64-bit fields.
  - Replaces `_WIN32_WINNT` and `NTDDI_*` conditions with `DIC_ROS_*` equivalents, selecting the post-WS03 and Vista-era declarations where applicable (including extended disk geometry helpers).
  - Replaces `pshpack1.h`/`poppack.h` around `SENDCMDINPARAMS` and `SENDCMDOUTPARAMS` with matching local packing pragmas.

### `ntddmmc.h`

- **Source:** [`ntddmmc.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/ntddmmc.h)
- **Scope:** Substantially complete MMC feature/profile header.
- **Changes from the original:**
  - Changes `GET_CONFIGURATION_IOCTL_INPUT.RequestType` and the corresponding 32-bit variant to `UINT`.
  - Replaces the `_WIN64` guard with a native 64-bit pointer-width test. Uses `UINT32 Reserved[2]` in `GET_CONFIGURATION_IOCTL_INPUT32` instead of `VOID* UPOINTER_32 Reserved[2]` to preserve the explicit 32-bit slots.

### `ntddscsi.h`

- **Source:** [`ntddscsi.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/ntddscsi.h)
- **Scope:** Substantially complete SCSI pass-through IOCTL header.
- **Changes from the original:**
  - Changes affected `ULONG`/`LONG` fields and associated pointer aliases to `UINT`/`INT` in SCSI pass-through and related declarations; retains native pointers in native request structures.
  - Replaces three `_WIN64` guards with `__SIZEOF_POINTER__ == 8`. In the explicit 32-bit variants, changes `ULONG32` buffer offsets to `UINT32` and `VOID * POINTER_32` buffer pointers to `UINT32` slots, including separate input/output buffers in extended pass-through declarations.

### `ntddstor.h`

- **Source:** [`ntddstor.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/ntddstor.h)
- **Scope:** Substantially complete storage class IOCTL header.
- **Changes from the original:**
  - Changes affected 32-bit fields, pointer aliases, `DEVICE_DATA_MANAGEMENT_SET_ACTION` and storage bit-fields from `ULONG`/`LONG` to `UINT`/`INT` in storage descriptors, media, property and data-management declarations.
  - Replaces XP, Win8 and WinBlue `NTDDI_VERSION` conditions with private `DIC_ROS_*` equivalents. No native IOCTL dispatch implementation is added by this header.

### `scsi.h`

- **Source:** [`scsi.h`](https://github.com/reactos/reactos/blob/master/sdk/include/ddk/scsi.h)
- **Scope:** Substantially complete SCSI command, descriptor and sense header.
- **Changes from the original:**
  - Adds a one-byte packing scope for the `CDB` union; removes the extra `Reserved3` byte after `READ_CD_MSF.EndingF` so the command occupies 12 bytes. Converts `CDB.AsUlong[4]` to `UINT[4]`.
  - Removes nested struct tags in the LBA/MSF alternatives and seven LOG parameter alternatives for native GCC C++ anonymous-union compatibility; retains member names and fields.
  - Changes affected 32-bit fields to `UINT`, including capacity, LBA status, storage address, `FOUR_BYTE.AsULong` and `SCSI_SENSE_OPTIONS`; replaces the `_WIN64` guard and NTDDI version checks with native/private equivalents.
  - Replaces the packing helper includes for UNMAP, LOG and Win8 token declarations with local packing scopes.
  - Reimplements `REVERSE_BYTES_SHORT`, `REVERSE_BYTES` and `REVERSE_BYTES_QUAD` via `DicReverseScsiBytes(void*, const void*, size_t)`, using a temporary eight-byte array and byte-wise copies. The macro arguments are evaluated once; 2-, 4- and 8-byte reversals support unaligned and overlapping buffers. The helper is `static __attribute__((unused))`, without `inline`, to avoid unused-function and failed-inlining warnings. The supported counts are the three macro constants; the helper itself has no general count bound check.
  - In sense helpers, makes the existing range-checked byte-count conversions explicit, uses `size_t` for intermediate fixed-sense data and descriptor lengths, explicitly narrows the remaining descriptor-buffer length, and masks the output `SenseKey` with `0x0fU`. `TypeListCount` and its loop index use `UINT`.

### `tchar_ansi.h`

- **Source:** [`tchar.h`](https://github.com/reactos/reactos/blob/master/sdk/include/crt/tchar.h)
- **Scope:** 260 selected narrow-character macro definitions.
- **Changes from the original:**
  - Extracts the existing narrow mappings (including `_T`, formatted I/O and string macros), with replacement text matching the supplied original apart from whitespace.
  - Omits the full CRT include, wide-character/MBCS alternatives, and unused portions of the original. The remaining ANSI mappings are supplied by `../mingw-w64/tchar_ansi_extra.h` and `../win_tchar.h`; these mappings do not constitute a complete Unix CRT implementation.

### `windef_types.h`

- **Source:** [`windef.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/windef.h)
- **Scope:** One selected pointer typedef.
- **Changes from the original:**
  - Extracts `typedef unsigned int *LPUINT;` with its original comment; no other windowing or graphics declarations are imported. Uses `#pragma once`.

### `winioctl_device.h`

- **Source:** [`winioctl.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/winioctl.h)
- **Scope:** 97 selected device/control-code macro definitions (including the original guard).
- **Changes from the original:**
  - Extracts the `_DEVIOCTL_` block: device-type constants, access modes, transfer methods, `CTL_CODE` and `DEVICE_TYPE_FROM_CTL_CODE`. Macro definitions match the supplied original apart from whitespace.
  - Omits the remainder of the Windows IOCTL API. Retains `DEVICE_TYPE` as `DWORD`; native dispatch aliases in `../win_ioctl.h` override the relevant Windows IOCTL constants.

## 5. Source fingerprints

SHA-256 values are calculated from the unmodified supplied files, including their original line endings. They are not hashes of the adapted headers or of the current `master` branch.

| Original file | SHA-256 | Derived file(s) / use |
|---|---|---|
| [`minwindef.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/minwindef.h) | `6dc3f0d92e17a6f88026fc9838a1d91dd54032f972dc1259f3411b9e0260a804` | `minwindef_macros.h`, `minwindef_types.h` |
| [`ntddcdrm.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/ntddcdrm.h) | `4a055ed8c55926ef6c5b7e5ad54602a3395e5986abcd12a2bd652f2aa8bf9c6a` | `ntddcdrm.h` |
| [`ntddcdvd.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/ntddcdvd.h) | `bf8d430c876cf5c8c0e0105322d79d2a6613039cde3caa540c9296503c2d4b50` | `ntddcdvd.h` |
| [`ntdddisk.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/ntdddisk.h) | `02b671cf8cb438c439895c30a51d5ba48f9ae5a96732fa0b3cefef13f6bfeffb` | `ntdddisk.h` |
| [`ntddmmc.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/ntddmmc.h) | `d7ab63ff7a85e08496c5d4f723b1112de0a77f218ef8509fc3589aad168ca506` | `ntddmmc.h` |
| [`ntddscsi.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/ntddscsi.h) | `b359e7609c44e2a0329a2e18858665e873ef960293b5bec3bac38fb00db7c77c` | `ntddscsi.h` |
| [`ntddstor.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/ntddstor.h) | `c12635963d6df850c427eddb88cacf20773cd3e4bf9ed8ed4a34391737d88f47` | `ntddstor.h` |
| [`scsi.h`](https://github.com/reactos/reactos/blob/master/sdk/include/ddk/scsi.h) | `fe419857b69bf20869ac2c26209ebf3aae0cc481f4bae68ef33c2776d722ba2c` | `scsi.h` |
| [`tchar.h`](https://github.com/reactos/reactos/blob/master/sdk/include/crt/tchar.h) | `9b14463e75c5e3daa4eae98788db79d2316b8652f06defcab5442a15ee3f0664` | `tchar_ansi.h` |
| [`windef.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/windef.h) | `7bca7ab305268eff8879bb614e3be6d610eec899f5640a9e2f7b8eb2d76c6351` | `windef_types.h` |
| [`winioctl.h`](https://github.com/reactos/reactos/blob/master/sdk/include/psdk/winioctl.h) | `5cc2c278673a6bb92c40adb3c44266e7940e180d56b5cc0d3b99f6cfb4d70220` | `winioctl_device.h` |

## 6. Compatibility notes and limitations

- These are native compatibility headers, not an unmodified ReactOS SDK. Windows uses its SDK headers separately. The private version selection is not a claim that the host is Windows 7.
- The seven existing native IOCTL aliases remain in `../win_ioctl.h` (`SG_IO` on Linux, zero on macOS); the declarations do not imply that these requests are implemented individually.
- The other local `win_*.h` definitions, including the remaining optical declarations, are outside this upstream provenance mapping. They are not claimed to have been relicensed or fully audited.
- This README records source differences; it does not certify all structure layouts, compiler configurations or runtime behavior. The exact upstream revision and the missing ReactOS disclaimer files remain to be established.
