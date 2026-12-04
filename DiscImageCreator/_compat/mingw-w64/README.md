# MinGW-w64-derived headers for DiscImageCreator

## 1. Source and scope

- **Upstream repository:** https://github.com/mingw-w64/mingw-w64
- **Location in DiscImageCreator:** `_compat/mingw-w64/`
- **Entry point:** `_compat/winCompat.h` (native Linux/macOS compatibility layer).

Eight upstream source headers supply thirteen selected-declaration headers; `winbase.h` was also reviewed but is not imported. These files are subsets, not complete Windows target headers. Existing ReactOS-derived declarations retain priority where applicable.

## 2. License and attribution

`basetsd.h`, `winnt.h`, `winnls.h`, `guiddef.h` and `handleapi.h` refer to `DISCLAIMER` (ZPL-2.1). `setupapi.h`, `tchar.h` and `winver.h` explicitly declare Public Domain status and refer to `DISCLAIMER.PD`. The supplied `DISCLAIMER`, `DISCLAIMER.PD` and `AUTHORS` are included byte-for-byte. The derived headers retain their respective original notices and modification-date comments; they are not relicensed under DiscImageCreator's Apache-2.0 license. Verify the corresponding upstream revision before redistribution.

## 3. Common adaptations

- Extract selected declarations and macros from the existing DiscImageCreator compatibility layer, using `#pragma once` instead of importing full Windows SDK dependency trees.
- Use native pointer-width tests and `long long` in place of MinGW-specific `__int64` where appropriate; use `UINT`/`INT` for affected 32-bit on-disk fields while retaining the existing native base aliases.
- Keep the existing native `WCHAR` and ANSI generic-text mappings. No global Windows target macro is introduced by these extracts.
- Preserve legacy layout and callback conventions where explicitly noted below. These choices are not guarantees of native Windows ABI compatibility.

## 4. Header-by-header changes

### `basetsd_types.h`

- **Source:** [`basetsd.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/basetsd.h)
- **Scope:** Selected fixed-width and pointer-sized integer typedefs.
- **Changes from the original:**
  - Extracts `INT8/16/32/64`, `UINT8/16/32/64` and pointer aliases, `INT_PTR`, `UINT_PTR`, `LONG_PTR`, `ULONG_PTR`, `DWORD_PTR` and 64-bit long/DWORD aliases.
  - Replaces MinGW `__int64` and `__MINGW_EXTENSION` in these typedefs with `long long` or `unsigned long long`. Uses `__SIZEOF_POINTER__ == 8` in place of `_WIN64`.
  - Retains the existing DIC `__int3264` macro: `__int64` on 64-bit and `__int32` on 32-bit (upstream uses `int` on 32-bit). Omits pointer annotation, conversion helper and other unused declarations.

### `guiddef_types.h`

- **Source:** [`guiddef.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/guiddef.h)
- **Scope:** Selected GUID structure.
- **Changes from the original:**
  - Extracts the ordinary non-WIDL `GUID` structure under `GUID_DEFINED`; changes the `Data1` type from `unsigned __LONG32` to `unsigned int`. Retains the two 16-bit fields and eight-byte `Data4` array.
  - Omits WIDL branches, `_mingw.h`, GUID declaration/comparison helpers and other aliases.

### `handleapi_values.h`

- **Source:** [`handleapi.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/handleapi.h)
- **Scope:** One handle constant.
- **Changes from the original:**
  - Extracts `INVALID_HANDLE_VALUE` as `((HANDLE) (LONG_PTR)-1)` without changing its replacement text. Omits the API declarations and target-specific includes.

### `setupapi_cabinet.h`

- **Source:** [`setupapi.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/setupapi.h)
- **Scope:** Selected ANSI CAB callback constants and structures.
- **Changes from the original:**
  - Expresses the selected `SPFILENOTIFY_*` and `FILEOP_*` macros as enums, preserving the existing DIC callback conventions.
  - Retains legacy `SPFILENOTIFY_FILEEXTRACTED = 0x12` and `SPFILENOTIFY_NEEDNEWCABINET = 0x13`; the upstream values are reversed (`0x13` and `0x12` respectively).
  - Extracts `FILE_IN_CABINET_INFO_A` and `FILEPATHS_A`; uses `_MAX_PATH` instead of `MAX_PATH` for `FullTargetName`, retains native `DWORD` fields and upstream `UINT Win32Error` in `FILEPATHS_A`. Generic aliases are defined in `../win_setupapi.h`. Omits the wide variants and other SetupAPI declarations.

### `tchar_ansi_extra.h`

- **Source:** [`tchar.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/crt/tchar.h)
- **Scope:** 94 selected narrow-character macro definitions and `_TCHAR`.
- **Changes from the original:**
  - Extracts additional narrow-character mappings, including secure CRT forms, preserving the original replacement text apart from whitespace; retains selected `_DEBUG` conditions.
  - Extracts `typedef char _TCHAR;`. Omits wide/MBCS branches and CRT dependencies. Complements ReactOS `tchar_ansi.h`; remaining legacy mappings are kept in `../win_tchar.h`. The presence of a macro does not guarantee its target CRT function is implemented on Unix.

### `winnls_codes.h`

- **Source:** [`winnls.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/winnls.h)
- **Scope:** Seven code-page constants.
- **Changes from the original:**
  - Extracts `CP_ACP`, `CP_OEMCP`, `CP_MACCP`, `CP_THREAD_ACP`, `CP_SYMBOL`, `CP_UTF7` and `CP_UTF8` unchanged; omits NLS structures and function declarations. Supported conversion code pages are determined by the local implementation in `../winCompat.cpp`, not by the presence of these constants.

### `winnt_ansi_types.h`

- **Source:** [`winnt.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/winnt.h)
- **Scope:** Selected ANSI generic-text and integer pointer aliases.
- **Changes from the original:**
  - Selects the narrow branch even when `UNICODE` is defined; retains DIC's `typedef LPCH LPTCH, PTCH` in place of the upstream `LPSTR` source alias (both are native `char*` here).
  - Extracts the selected `PTSTR`/`LPTSTR` and related pointer aliases, `TEXT`/`__TEXT`, `PSHORT` and `PLONG`; omits the wide branch and other aliases such as `PZPTSTR`.

### `winnt_integer.h`

- **Source:** [`winnt.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/winnt.h)
- **Scope:** Selected 64-bit integer types, unions and Boolean aliases.
- **Changes from the original:**
  - Uses `long long` and `unsigned long long` for `LONGLONG` and `ULONGLONG` instead of MinGW-specific `__int64` declarations.
  - Extracts `LARGE_INTEGER` and `ULARGE_INTEGER`, retaining the `MIDL_PASS` condition and named/anonymous member forms. Changes the 32-bit halves to `UINT`/`INT` (both unsigned halves use `UINT` in `ULARGE_INTEGER`); retains 64-bit `QuadPart`.
  - Extracts `PLARGE_INTEGER`, `PULARGE_INTEGER`, `BOOLEAN` and `PBOOLEAN`; omits other WinNT integer declarations.

### `winnt_memory.h`

- **Source:** [`winnt.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/winnt.h)
- **Scope:** Two selected memory macros.
- **Changes from the original:**
  - Extracts `RtlFillMemory` and `RtlZeroMemory` using `memset`, with their original replacement text. Other memory operations are not imported; `FillMemory` and `ZeroMemory` aliases are supplied in `../win_macros.h`.

### `winnt_names.h`

- **Source:** [`winnt.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/winnt.h)
- **Scope:** Selected anonymous union/structure naming macros.
- **Changes from the original:**
  - Extracts `DUMMYUNIONNAME` through `DUMMYUNIONNAME9` and `DUMMYSTRUCTNAME` through `DUMMYSTRUCTNAME5`; retains the `NONAMELESSUNION` branches and individual outer guards. Omits other WinNT compiler configuration declarations.

### `winnt_pe.h`

- **Source:** [`winnt.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/winnt.h)
- **Scope:** 16 selected PE-related structure declarations and 135 macros.
- **Changes from the original:**
  - Extracts DOS/OS2/VXD, COFF, PE32 optional/NT, section, export, import, 32-/64-bit thunk and resource directory/data declarations; omits the remaining WinNT/PE declarations.
  - Changes affected `DWORD` and `LONG` fields and bit-fields to `UINT` and `INT`. Removes MinGW-only `__C89_NAMELESS` annotations in the import/resource unions; retains the `DUMMY*` names.
  - Retains the local `BYTE Name[1]` in `IMAGE_IMPORT_BY_NAME` instead of upstream `CHAR Name[1]`.
  - Retains the local integer literal/expression forms of `IMAGE_ORDINAL_FLAG64` (`0x8000000000000000`) and `IMAGE_ORDINAL64` (`Ordinal & 0xffff`) instead of the upstream `ull` suffixes. The other 133 macro definitions match the original apart from whitespace.
  - Does not import upstream packing helper scopes; preserves the pre-existing native DiscImageCreator alignment. This is not a comprehensive PE wire-layout audit.

### `winnt_string_types.h`

- **Source:** [`winnt.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/winnt.h)
- **Scope:** Selected narrow/wide string-pointer aliases.
- **Changes from the original:**
  - Extracts selected `PWCHAR`, `LPWCH`, `LPCWSTR`, `LPCH`, `LPSTR`, `LPCSTR` and related terminated/non-terminated string aliases. Omits SDK annotation and unused aliases.
  - Uses existing `CHAR` and native `WCHAR` definitions from `../win_types.h`; a wide pointer therefore refers to native `wchar_t`, not necessarily 16-bit data.

### `winver_fixed.h`

- **Source:** [`winver.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/winver.h)
- **Scope:** Selected fixed version-information structure.
- **Changes from the original:**
  - Extracts `VS_FIXEDFILEINFO` and replaces all thirteen `DWORD` fields with `UINT`, retaining field names and order for the 52-byte data layout. Omits other version API declarations.

### `winbase.h` (reviewed, not imported)

- **Source:** [`winbase.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/winbase.h)
- **Scope:** Comparison only; no derived file.
- **Changes from the original:**
  - `FILE_BEGIN` remains `SEEK_SET` in `../win_file.h` rather than copying the upstream literal `0`.
  - `MOVEFILE_REPLACE_EXISTING` remains the DIC native value `0`, rather than upstream `0x00000001`, pending a separate review of the wrapper semantics.

## 5. Source fingerprints

SHA-256 values are calculated from the unmodified supplied files, including their original line endings. They are not hashes of the adapted headers or of the current `master` branch.

| Original file | SHA-256 | Derived file(s) / use |
|---|---|---|
| [`AUTHORS`](https://github.com/mingw-w64/mingw-w64/blob/master/AUTHORS) | `53795250c26a455cbb3cf537b4a523e465edb8d76f1321a80b4c59aef3c3ee67` | Original attribution list, unchanged |
| [`basetsd.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/basetsd.h) | `4533ac67c98846fb464bfdaddc1edbd082459131ec575d8ee321749a59563abd` | `basetsd_types.h` |
| [`DISCLAIMER`](https://github.com/mingw-w64/mingw-w64/blob/master/DISCLAIMER) | `84db291f8e4654556fd6de6ca888d9891c414154ddc20deda82265dacf10d236` | Original notice, unchanged |
| [`DISCLAIMER.PD`](https://github.com/mingw-w64/mingw-w64/blob/master/DISCLAIMER.PD) | `eeaedac30a7d17b46f42b0b0ec618457af07546c45225f121114eb5fa4d8f1f0` | Original notice, unchanged |
| [`guiddef.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/guiddef.h) | `25932b1dea9e504634385fa26ca5d6476f1c9554604cad2750139cf5b7479c9e` | `guiddef_types.h` |
| [`handleapi.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/handleapi.h) | `2b5ca66180f3b071207094b40a241a6d8674182586f805b2dedbd15db66d9bd3` | `handleapi_values.h` |
| [`setupapi.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/setupapi.h) | `8d498dc1e6821c7211d4788b5866b6c884327db17c1c2fff908f937760d26bcd` | `setupapi_cabinet.h` |
| [`tchar.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/crt/tchar.h) | `4887bc6b4b18bf83dd148633b17f2d638348337d6e2f5fa8a5998e85ca6efd54` | `tchar_ansi_extra.h` |
| [`winbase.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/winbase.h) | `9c8477fa580b6d881fb2f1f4b47b23899f3f4282fefbbd40363f2a5450716234` | Reviewed only; not imported |
| [`winnls.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/winnls.h) | `bf3d1d0081f254d343093817eb415604d645100018f54f9b540bf94d1f1047fb` | `winnls_codes.h` |
| [`winnt.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/winnt.h) | `be492c21313d537afeb5b15f8fbf91bb159b57d5019883f66fd64eb97a75fd75` | `winnt_ansi_types.h`, `winnt_integer.h`, `winnt_memory.h`, `winnt_names.h`, `winnt_pe.h`, `winnt_string_types.h` |
| [`winver.h`](https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-headers/include/winver.h) | `9ac96a64f7080f7a243f3d2bce613400b8e53dae116cd2ea347cbf941be69f40` | `winver_fixed.h` |

## 6. Compatibility notes and limitations

- The `setupapi_cabinet.h` notification-value reversal is intentional legacy compatibility, not an upstream correction. Reconcile it with the callback implementation in a separate change.
- The existing native `DWORD`, `ULONG`, `LONG` and `WCHAR` aliases remain in place. Unrelated local definitions are not claimed to have been relicensed or audited.
- The entry point is now `../winCompat.h`; native API implementations (including character-code conversion) are in `../winCompat.cpp`. This README describes header differences, not the behavior of every API implementation.
- This README does not certify all structure layouts, compiler configurations or runtime behavior. The exact upstream revision remains to be established.
