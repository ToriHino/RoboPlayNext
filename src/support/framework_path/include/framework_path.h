#ifndef FRAMEWORK_PATH_H
#define FRAMEWORK_PATH_H

#include <stdbool.h>

/*
 * Builds "<directory of the running program>\<subdir><name>" into out.
 *
 *   out    must be at least DOS2_MAX_PATH_SIZE bytes
 *   subdir optional, e.g. "DATA\\" (include the trailing backslash), or NULL
 *   name   file name to append
 *
 * If the program directory can't be determined, the result is relative to
 * the current directory ("<subdir><name>").
 * Returns false if the result would not fit in a DOS2 path.
 */
bool framework_path_build(char *out, const char *subdir, const char *name);

#endif