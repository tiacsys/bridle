/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <lua.h>
#include <lua_limits.h>

#include "lobject.h"
#include "lstate.h"

bool lua_function_has_text(lua_State *L, const char *text)
{
	const struct TValue *top = s2v(L->top.p - 1);
	const struct Proto *p;

	if (!ttisLclosure(top)) {
		return false;
	}

	p = clLvalue(top)->p;
	for (int i = 0; i < p->sizek; i++) {
		if (ttisstring(&p->k[i]) && strcmp(getstr(tsvalue(&p->k[i])), text) == 0) {
			return true;
		}
	}

	return false;
}
