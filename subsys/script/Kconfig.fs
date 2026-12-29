# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

config SCRIPT_FS
	bool "Scripts from files"
	depends on FILE_SYSTEM
	help
	  Run also the scripts in one folder of a file system. A script of a
	  file has priority over a script of the firmware with the same name.
	  The application mounts the file system.

if SCRIPT_FS

config SCRIPT_FS_PATH
	string "Folder of the scripts"
	default "/lfs/scripts"
	help
	  Folder with the files of the scripts. It must be on a mounted file
	  system. The engine creates the last part of the path if necessary.

config SCRIPT_FS_EXTENSION
	string "Extension of a script file"
	help
	  A file is a script if its name ends with this text. The language of
	  the scripts sets the default.

config SCRIPT_FS_MAX_SIZE
	int "Maximum size of a script file"
	default 8192
	range 64 65536
	help
	  Size in bytes of the largest script file that the engine loads. The
	  engine has a buffer of this size. A script also needs memory in the
	  heap, so a large file can still fail.

config SCRIPT_MCUMGR
	bool "Receive scripts with MCUmgr"
	depends on MCUMGR
	select CRC
	# The command reads and writes a map with strings.
	select MCUMGR_SMP_CBOR_MIN_DECODING_LEVEL_2
	help
	  Answer the command "file upload" of MCUmgr for files in the folder of
	  the scripts. A script exists only after the complete file arrived.
	  This replaces the file system group of MCUmgr: there is no other
	  command, and no other file can be read or written. The build fails
	  with CONFIG_MCUMGR_GRP_FS.

config SCRIPT_MCUMGR_IDLE_TIMEOUT_MS
	int "Time without data until an upload ends"
	default 3000
	range 100 60000
	depends on SCRIPT_MCUMGR
	help
	  While an upload is active, no other upload can start. An upload ends
	  if no data arrives for this number of milliseconds. A slow line needs
	  a larger value than the time for one packet.

config SCRIPT_MCUMGR_NO_RESET
	bool "Refuse the reset command of MCUmgr"
	default y
	depends on SCRIPT_MCUMGR
	depends on MCUMGR_GRP_OS && REBOOT
	select MCUMGR_MGMT_NOTIFICATION_HOOKS
	select MCUMGR_GRP_OS_RESET_HOOK
	help
	  The MCUmgr group for the operating system has a command that resets
	  the device. The device answers it with "access denied". Other parts
	  of the firmware can still reset the device.

endif # SCRIPT_FS

# The first mount of a littlefs formats it, often in the main thread.
configdefault MAIN_STACK_SIZE
	default 2048 if SCRIPT_FS

# littlefs and the upload need more than the default.
configdefault MCUMGR_TRANSPORT_WORKQUEUE_STACK_SIZE
	default 3072 if SCRIPT_MCUMGR
