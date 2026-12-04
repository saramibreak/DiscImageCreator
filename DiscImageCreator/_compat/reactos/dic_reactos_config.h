#pragma once
#include <stddef.h>
#include <string.h>
// DiscImageCreator native Unix adaptation, not a Windows SDK target.
#define DIC_ROS_WINNT 0x0601
#define DIC_ROS_NTDDI_VERSION 0x06010000
#define DIC_ROS_NTDDI_WINXP 0x05010000
#define DIC_ROS_NTDDI_WS03 0x05020000
#define DIC_ROS_NTDDI_VISTA 0x06000000
#define DIC_ROS_NTDDI_WIN8 0x06020000
#define DIC_ROS_NTDDI_WINBLUE 0x06030000
#define DIC_ROS_NTDDI_WIN10_RS1 0x0A000002
#define DIC_ROS_NTDDI_WIN10_RS3 0x0A000004
#define _ANONYMOUS_UNION
#define _ANONYMOUS_STRUCT
#define ANYSIZE_ARRAY 1
#define C_ASSERT(x) static_assert((x), #x)
#define DECLSPEC_ALIGN(n) __attribute__((aligned(n)))
#define _Field_range_(a,b)
#define _Field_size_bytes_(n)
#define _In_reads_(n)
#define _In_reads_bytes_(n)
#define _Out_writes_bytes_(n)
#define _Outptr_result_bytebuffer_(n)
#define _Struct_size_bytes_(n)
#define _Success_(n)

#define DIC_ROS_NTDDI_WIN2003 DIC_ROS_NTDDI_WS03
#define __MINGW_EXTENSION __extension__
#define FORCEINLINE inline
#define _In_
#define _Out_
#define _In_opt_
#define _Out_opt_
#define _Inout_
#define _Inout_opt_
#define _Outptr_
#define _Outptr_opt_
#define RTL_SIZEOF_THROUGH_FIELD(type, member) (offsetof(type, member) + sizeof(((type*)0)->member))

#define RTL_CONTAINS_FIELD(ptr, size, member) ((size) >= RTL_SIZEOF_THROUGH_FIELD(__typeof__(*(ptr)), member))
