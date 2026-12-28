/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/toolchain.h>

#include <lua.h>

#include "ldo.h"
#include "llex.h"
#include "lobject.h"
#include "lparser.h"

/*
 * These two functions are the only connection between the core of Lua and its
 * parser. They replace llex.c, lparser.c and lcode.c.
 */

void luaX_init(lua_State *L)
{
	ARG_UNUSED(L);
}

LClosure *luaY_parser(lua_State *L, ZIO *z, Table *anchor, Mbuffer *buff, Dyndata *dyd,
		      const char *name, int firstchar)
{
	ARG_UNUSED(z);
	ARG_UNUSED(anchor);
	ARG_UNUSED(buff);
	ARG_UNUSED(dyd);
	ARG_UNUSED(name);
	ARG_UNUSED(firstchar);

	luaO_pushfstring(L, "cannot load source text: Lua has no parser");
	luaD_throw(L, LUA_ERRSYNTAX);
}
