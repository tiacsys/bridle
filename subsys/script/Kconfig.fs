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

endif # SCRIPT_FS

# The first mount of a littlefs formats it, often in the main thread.
configdefault MAIN_STACK_SIZE
	default 2048 if SCRIPT_FS
