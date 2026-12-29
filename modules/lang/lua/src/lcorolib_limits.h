/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The build includes this header before lcorolib.c. It corrects two cases in which a
 * coroutine can prevent the end of a script. This is only for applications that call Lua
 * directly, because the script engine does not offer this library.
 */

#ifndef BRIDLE_LCOROLIB_LIMITS_H_
#define BRIDLE_LCOROLIB_LIMITS_H_

#include <lua.h>

#include "call_limits.h"

#include "lstate.h"

/*
 * If a hook raises an error in a coroutine, Lua leaves the hooks of this coroutine off.
 * If the script then closes the coroutine, its __close functions run without hooks and
 * could run forever. Thus switch the hooks on again.
 */
static inline int closethread_with_hooks(lua_State *co, lua_State *from)
{
	if (co != from) {
		co->allowhook = 1;
	}

	return lua_closethread(co, from);
}

#define lua_closethread(co, from) closethread_with_hooks(co, from)

/*
 * If a coroutine cannot continue, lua_resume() creates a message with memory of this
 * coroutine. With a full heap, this raises an error outside of each protected call.
 * Then Lua closes the coroutine and leaves all other coroutines. Thus check here for
 * these cases, and create the message in the coroutine that runs. The macro
 * LUAI_MAXCCALLS needs the name L.
 */
static inline int resume_or_error(lua_State *co, lua_State *L, int count, int *results)
{
	int status = lua_status(co);
	const char *message = NULL;
	lua_Debug ar;

	end_if_interrupted(L);
	if (status == LUA_OK && (co == L || lua_getstack(co, 0, &ar))) {
		message = "cannot resume non-suspended coroutine";
	} else if (status != LUA_YIELD && (status != LUA_OK || lua_gettop(co) == count)) {
		message = "cannot resume dead coroutine";
	} else if (getCcalls(L) >= LUAI_MAXCCALLS) {
		message = "C stack overflow";
	}
	if (message == NULL) {
		return lua_resume(co, L, count, results);
	}

	lua_pushstring(L, message);
	if (co != L) {
		lua_pop(co, count);
		lua_xmove(L, co, 1);
	}

	return LUA_ERRRUN;
}

#define lua_resume(co, L, count, results) resume_or_error(co, L, count, results)

#endif /* BRIDLE_LCOROLIB_LIMITS_H_ */
