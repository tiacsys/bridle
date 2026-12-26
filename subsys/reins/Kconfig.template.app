# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

# Usage:
# This template defines the options that every Reins app needs, also in other
# modules:
#
#	app := BAKE
#	app-str := Bake
#	source "$(ZEPHYR_BRIDLE_MODULE_DIR)/subsys/reins/Kconfig.template.app"
#
# The following arguments are mandatory:
#	- app:
#		Name of the switch, without CONFIG_.
#		Example: "BAKE"
#	- app-str:
#		Name of the app in prompts.
#		Example: "Bake"
#
# The following options are defined:
#	- $(app)
#	- $(app)_ORDER
#	- $(app)_HIDDEN
#	- $(app)_LOG_LEVEL, and the choice that sets it
#
# To use another default, define the option with only a "default" line before
# the template is included. Put it inside "if $(app)", otherwise the option also
# exists when the app is disabled.
#
# If the app needs something else, put the template inside an "if" of that. A
# "depends on" in another definition of the switch has no effect: Kconfig only
# asks for the dependencies of one of the definitions.
#
# The template sets the variables "module" and "module-str".

config $(app)
	bool "$(app-str)"
	default y
	depends on REINS
	help
	  Add this app to the image.

if $(app)

config $(app)_ORDER
	int "$(app-str) position in the launcher"
	default 100
	range 0 65535
	help
	  Apps with a lower number come first. Apps with the same number are
	  sorted by name.

config $(app)_HIDDEN
	bool "Hide $(app-str) in the launcher"
	help
	  The app is part of the image and can be opened by other apps, but the
	  launcher does not show it.

module := $(app)
module-str := $(app-str)
source "subsys/logging/Kconfig.template.log_config"

endif # $(app)
