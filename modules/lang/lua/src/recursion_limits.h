/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The build includes this header before some files of Lua. Each of them has a
 * function that calls itself for nested functions of a script and does not look
 * at the stack.
 */

#ifndef BRIDLE_RECURSION_LIMITS_H_
#define BRIDLE_RECURSION_LIMITS_H_

#include <lua_limits.h>

/*
 * The first token of the arguments shows if the text is the definition of a
 * function or a call. An unknown first token gives an error of the compiler, for
 * example after an update of Lua.
 */

/* ldump.c */
#define dumpProtos(D, f)     DUMPPROTOS_##D, f)
#define DUMPPROTOS_DumpState dumpProtos_unchecked(DumpState
#define DUMPPROTOS_D         (lua_check_c_stack(D->L), dumpProtos_unchecked)(D

/* lundump.c */
#define loadProtos(S, f)     LOADPROTOS_##S, f)
#define LOADPROTOS_LoadState loadProtos_unchecked(LoadState
#define LOADPROTOS_S         (lua_check_c_stack(S->L), loadProtos_unchecked)(S

/* lparser.c */
#define singlevaraux(fs, n, var, base) SINGLEVARAUX_##fs, n, var, base)
#define SINGLEVARAUX_FuncState         singlevaraux_unchecked(FuncState
#define SINGLEVARAUX_fs                (lua_check_c_stack(fs->ls->L), singlevaraux_unchecked)(fs

#endif /* BRIDLE_RECURSION_LIMITS_H_ */
