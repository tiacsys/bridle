/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The build includes this header before lstrlib.c. It adds checks to the loops of
 * that file that can take much longer than one pass over a string.
 */

#ifndef BRIDLE_LSTRLIB_LIMITS_H_
#define BRIDLE_LSTRLIB_LIMITS_H_

#include <string.h>

#include <lua.h>
#include <lauxlib.h>
#include <lua_limits.h>

#include "llimits.h"

/* lstrlib.c uses this only to find errors, also at each step of a match. */
#undef l_unlikely
#define l_unlikely(x) (lua_pattern_must_end() || (x))

#ifdef CONFIG_LUA_INTERRUPT

/*
 * The first token of the arguments shows if the text is the definition of a
 * function or a call. An unknown first token gives an error of the compiler, for
 * example after an update of Lua.
 *
 * singlematch() compares one character. For a set, it reads the complete set.
 */
#define singlematch(ms, s, p, ep) SINGLEMATCH_##ms, s, p, ep)
#define SINGLEMATCH_MatchState    singlematch_unchecked(MatchState
#define SINGLEMATCH_ms            (lua_count_steps(ms->L, ep - p), singlematch_unchecked)(ms

/*
 * lmemfind() cannot raise an error, because it does not know the Lua state.
 * Thus lua_find_text() replaces it.
 */
#pragma GCC diagnostic ignored "-Wunused-function"
#define lmemfind(s, ls, p, lp) LMEMFIND_##s, ls, p, lp)
#define LMEMFIND_const         lmemfind_unused(const
#define LMEMFIND_s             lua_find_text(L, s

static const char *lua_find_text(lua_State *L, const char *s, size_t ls, const char *p, size_t lp)
{
	const char *end = s + ls;

	if (lp == 0) {
		return s;
	}

	while ((size_t)(end - s) >= lp) {
		const char *hit = memchr(s, p[0], end - s - lp + 1);

		if (hit == NULL) {
			break;
		}
		lua_count_steps(L, hit - s + lp);
		if (memcmp(hit, p, lp) == 0) {
			return hit;
		}
		s = hit + 1;
	}

	return NULL;
}

#endif /* CONFIG_LUA_INTERRUPT */

#endif /* BRIDLE_LSTRLIB_LIMITS_H_ */
