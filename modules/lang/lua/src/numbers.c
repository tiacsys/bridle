/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <ctype.h>
#include <stdlib.h>

#include <lua.h>

/* Skip digits, a point and more digits. */
static const char *skip_mantissa(const char *s, int (*is_digit)(int))
{
	while (is_digit((unsigned char)*s)) {
		s++;
	}

	if (*s == '.') {
		s++;
		while (is_digit((unsigned char)*s)) {
			s++;
		}
	}

	return s;
}

/*
 * The end of the number at the start of a text, by the grammar of strtod() in the
 * C standard. NULL if the text starts with no decimal and no hexadecimal number.
 */
static const char *number_end(const char *s)
{
	int (*is_digit)(int) = isdigit;
	int exponent = 'e';

	while (isspace((unsigned char)*s)) {
		s++;
	}

	if (*s == '+' || *s == '-') {
		s++;
	}

	/* "0x" starts a hexadecimal number only with a digit after it. */
	if (s[0] == '0' && tolower((unsigned char)s[1]) == 'x' &&
	    isxdigit((unsigned char)s[(s[2] == '.') ? 3 : 2])) {
		is_digit = isxdigit;
		exponent = 'p';
		s += 2;
	} else if (!isdigit((unsigned char)s[(s[0] == '.') ? 1 : 0])) {
		return NULL;
	}

	s = skip_mantissa(s, is_digit);

	/* An exponent counts only with at least one digit. */
	if (tolower((unsigned char)*s) == exponent) {
		const char *p = s + 1;

		if (*p == '+' || *p == '-') {
			p++;
		}

		if (isdigit((unsigned char)*p)) {
			for (s = p; isdigit((unsigned char)*s); s++) {
			}
		}
	}

	return s;
}

/*
 * Replaces strtof() or strtod() as the function of Lua that reads a float.
 *
 * picolibc 1.8.10 takes an "x" after digits that are all zero as the prefix of a
 * hexadecimal number, also a second time and without a digit after it. Thus it
 * reads "0x" as 0, "00x2" as 2 and "0x0x1" as 1. In all these texts, the number
 * ends before an "x", and its value is zero. This function finds the end of the
 * number itself. If the C library read more, it returns zero and that end.
 */
lua_Number lua_str2number_bridle(const char *s, char **endptr)
{
	const char *end = number_end(s);
	lua_Number value;
	char *read;

#ifdef CONFIG_LUA_FLOAT_64BIT
	value = strtod(s, &read);
#else
	value = strtof(s, &read);
#endif

	if (end != NULL && read > end) {
		while (isspace((unsigned char)*s)) {
			s++;
		}
		read = (char *)end;
		value = (*s == '-') ? -(lua_Number)0 : (lua_Number)0;
	}

	/* As for strtod(), Lua can pass NULL here. */
	if (endptr != NULL) {
		*endptr = read;
	}

	return value;
}
