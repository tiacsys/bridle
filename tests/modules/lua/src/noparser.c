/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include "common.h"

ZTEST(lua, test_text_without_parser)
{
	zassert_equal(luaL_loadstring(L, "return 1"), LUA_ERRSYNTAX);
	zassert_str_equal(lua_tostring(L, -1), "cannot load source text: Lua has no parser");
}
