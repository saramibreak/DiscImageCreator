/*
 * winioctl.h
 *
 * 32-Bit Windows Device I/O control codes.
 * Definitions extracted from various NT DDK headers.
 *
 * This file is part of the w32api package.
 *
 * Contributors:
 *   Created by Casper S. Hornstrup <chorns@users.sourceforge.net>
 *   Amine Khaldi <amine.khaldi@reactos.org>
 *   Pierre Schweitzer <pierre@reactos.org>
 *   Hermès Bélusca-Maïto <hermes.belusca-maito@reactos.org>
 *
 * THIS SOFTWARE IS NOT COPYRIGHTED
 *
 * This source code is offered for use in the public domain. You may
 * use, modify or distribute it freely.
 *
 * This code is distributed in the hope that it will be useful but
 * WITHOUT ANY WARRANTY. ALL WARRANTIES, EXPRESS OR IMPLIED ARE HEREBY
 * DISCLAIMED. This includes but is not limited to warranties of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 */

#pragma once
// Selected declarations from the supplied ReactOS winioctl.h.
#ifndef _DEVIOCTL_
#define _DEVIOCTL_

#define DEVICE_TYPE DWORD

#define FILE_DEVICE_BEEP              1
#define FILE_DEVICE_CD_ROM            2
#define FILE_DEVICE_CD_ROM_FILE_SYSTEM 3
#define FILE_DEVICE_CONTROLLER        4
#define FILE_DEVICE_DATALINK          5
#define FILE_DEVICE_DFS               6
#define FILE_DEVICE_DISK              7
#define FILE_DEVICE_DISK_FILE_SYSTEM  8
#define FILE_DEVICE_FILE_SYSTEM       9
#define FILE_DEVICE_INPORT_PORT       10
#define FILE_DEVICE_KEYBOARD          11
#define FILE_DEVICE_MAILSLOT          12
#define FILE_DEVICE_MIDI_IN           13
#define FILE_DEVICE_MIDI_OUT          14
#define FILE_DEVICE_MOUSE             15
#define FILE_DEVICE_MULTI_UNC_PROVIDER 16
#define FILE_DEVICE_NAMED_PIPE        17
#define FILE_DEVICE_NETWORK           18
#define FILE_DEVICE_NETWORK_BROWSER   19
#define FILE_DEVICE_NETWORK_FILE_SYSTEM 20
#define FILE_DEVICE_NULL              21
#define FILE_DEVICE_PARALLEL_PORT     22
#define FILE_DEVICE_PHYSICAL_NETCARD  23
#define FILE_DEVICE_PRINTER           24
#define FILE_DEVICE_SCANNER           25
#define FILE_DEVICE_SERIAL_MOUSE_PORT 26
#define FILE_DEVICE_SERIAL_PORT       27
#define FILE_DEVICE_SCREEN            28
#define FILE_DEVICE_SOUND             29
#define FILE_DEVICE_STREAMS           30
#define FILE_DEVICE_TAPE              31
#define FILE_DEVICE_TAPE_FILE_SYSTEM  32
#define FILE_DEVICE_TRANSPORT         33
#define FILE_DEVICE_UNKNOWN           34
#define FILE_DEVICE_VIDEO             35
#define FILE_DEVICE_VIRTUAL_DISK      36
#define FILE_DEVICE_WAVE_IN           37
#define FILE_DEVICE_WAVE_OUT          38
#define FILE_DEVICE_8042_PORT         39
#define FILE_DEVICE_NETWORK_REDIRECTOR 40
#define FILE_DEVICE_BATTERY           41
#define FILE_DEVICE_BUS_EXTENDER      42
#define FILE_DEVICE_MODEM             43
#define FILE_DEVICE_VDM               44
#define FILE_DEVICE_MASS_STORAGE      45
#define FILE_DEVICE_SMB               46
#define FILE_DEVICE_KS                47
#define FILE_DEVICE_CHANGER           48
#define FILE_DEVICE_SMARTCARD         49
#define FILE_DEVICE_ACPI              50
#define FILE_DEVICE_DVD               51
#define FILE_DEVICE_FULLSCREEN_VIDEO  52
#define FILE_DEVICE_DFS_FILE_SYSTEM   53
#define FILE_DEVICE_DFS_VOLUME        54
#define FILE_DEVICE_SERENUM           55
#define FILE_DEVICE_TERMSRV           56
#define FILE_DEVICE_KSEC              57
#define FILE_DEVICE_FIPS              58
#define FILE_DEVICE_INFINIBAND        59
#define FILE_DEVICE_VMBUS             62
#define FILE_DEVICE_CRYPT_PROVIDER    63
#define FILE_DEVICE_WPD               64
#define FILE_DEVICE_BLUETOOTH         65
#define FILE_DEVICE_MT_COMPOSITE      66
#define FILE_DEVICE_MT_TRANSPORT      67
#define FILE_DEVICE_BIOMETRIC         68
#define FILE_DEVICE_PMI               69
#define FILE_DEVICE_EHSTOR            70
#define FILE_DEVICE_DEVAPI            71
#define FILE_DEVICE_GPIO              72
#define FILE_DEVICE_USBEX             73
#define FILE_DEVICE_CONSOLE           80
#define FILE_DEVICE_NFP               81
#define FILE_DEVICE_SYSENV            82
#define FILE_DEVICE_VIRTUAL_BLOCK     83
#define FILE_DEVICE_POINT_OF_SERVICE  84
#define FILE_DEVICE_STORAGE_REPLICATION 85
#define FILE_DEVICE_TRUST_ENV         86
#define FILE_DEVICE_UCM               87
#define FILE_DEVICE_UCMTCPCI          88
#define FILE_DEVICE_PERSISTENT_MEMORY 89
#define FILE_DEVICE_NVDIMM            90
#define FILE_DEVICE_HOLOGRAPHIC       91
#define FILE_DEVICE_SDFXHCI           92
#define FILE_DEVICE_UCMUCSI           93

/*  Also in ddk/winddk.h */
#define FILE_ANY_ACCESS        0x00000000
#define FILE_SPECIAL_ACCESS    FILE_ANY_ACCESS
#define FILE_READ_ACCESS       0x00000001
#define FILE_WRITE_ACCESS      0x00000002

#define METHOD_BUFFERED               0
#define METHOD_IN_DIRECT              1
#define METHOD_OUT_DIRECT             2
#define METHOD_NEITHER                3

#define CTL_CODE(t,f,m,a)                (((t)<<16)|((a)<<14)|((f)<<2)|(m))
#define DEVICE_TYPE_FROM_CTL_CODE(c)     (((DWORD)((c)&0xffff0000))>>16)

#endif /* _DEVIOCTL_ */
