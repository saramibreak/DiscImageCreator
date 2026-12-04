#pragma once

// OS-specific IOCTL aliases and SCSI pass-through wrapper.
// Internal compatibility header; use defineForLinux.h as the public entry point.

// Preserve existing Unix dispatch codes. Do not send native Windows IOCTL values.
#undef IOCTL_SCSI_PASS_THROUGH_DIRECT
#undef IOCTL_DISK_GET_DRIVE_GEOMETRY
#undef IOCTL_DISK_GET_MEDIA_TYPES
#undef IOCTL_SCSI_GET_ADDRESS
#undef IOCTL_STORAGE_QUERY_PROPERTY
#undef IOCTL_STORAGE_GET_MEDIA_TYPES_EX
#undef IOCTL_DISK_GET_DRIVE_GEOMETRY_EX

#if defined(__linux__)
#define IOCTL_SCSI_PASS_THROUGH_DIRECT	SG_IO
#define IOCTL_DISK_GET_DRIVE_GEOMETRY	SG_IO
#define IOCTL_DISK_GET_MEDIA_TYPES		SG_IO
#define IOCTL_SCSI_GET_ADDRESS			SG_IO
#define IOCTL_STORAGE_QUERY_PROPERTY	SG_IO
#define IOCTL_STORAGE_GET_MEDIA_TYPES_EX	SG_IO
#define IOCTL_DISK_GET_DRIVE_GEOMETRY_EX	SG_IO
#elif defined(__APPLE__) && defined(__MACH__)
#define IOCTL_SCSI_PASS_THROUGH_DIRECT	0
#define IOCTL_DISK_GET_DRIVE_GEOMETRY	0
#define IOCTL_DISK_GET_MEDIA_TYPES		0
#define IOCTL_SCSI_GET_ADDRESS			0
#define IOCTL_STORAGE_QUERY_PROPERTY	0
#define IOCTL_STORAGE_GET_MEDIA_TYPES_EX	0
#define IOCTL_DISK_GET_DRIVE_GEOMETRY_EX	0
#endif

typedef struct _SCSI_PASS_THROUGH_DIRECT_WITH_BUFFER {
#if defined(__linux__)
	sg_io_hdr_t io_hdr;
	unsigned char Dummy[18];
#elif defined(__APPLE__) && defined(__MACH__)
	SCSITaskStatus taskStatus;
	SCSITaskInterface** task;
	UInt64 transferCount;
	SCSI_Sense_Data tmpSenseData;
#endif
	SENSE_DATA SenseData;
} SCSI_PASS_THROUGH_DIRECT_WITH_BUFFER, *PSCSI_PASS_THROUGH_DIRECT_WITH_BUFFER;

