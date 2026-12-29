/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The build includes this header before lvm.c. The comparison of two texts and the
 * start of a loop with texts as limits are one instruction each, but read the
 * complete texts. Thus they check first if the script must end.
 */

#ifndef BRIDLE_LVM_LIMITS_H_
#define BRIDLE_LVM_LIMITS_H_

#include "call_limits.h"

#include "lstring.h"

/*
 * The first token of the arguments shows if the text is the definition of a
 * function or a call, see lstrlib_limits.h.
 */
#define forprep(state, ra) FORPREP_##state, ra)
#define FORPREP_lua_State  forprep_unchecked(lua_State
#define FORPREP_L          (end_if_interrupted(L), forprep_unchecked)(L

#define l_strcmp(a, b)      L_STRCMP_##a, b)
#define L_STRCMP_const      l_strcmp_unchecked(const
#define L_STRCMP_tsvalue(o) (end_if_interrupted(L), l_strcmp_unchecked)(tsvalue(o)

/* The state is NULL in a call from lua_rawequal(). */
#define luaS_eqstr(a, b) ((L != NULL ? end_if_interrupted(L) : (void)0), luaS_eqstr(a, b))

#endif /* BRIDLE_LVM_LIMITS_H_ */
