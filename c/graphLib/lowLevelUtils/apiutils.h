/*
Copyright (c) 1997-2026, John M. Boyer
All rights reserved.
See the LICENSE.TXT file for licensing information.
*/
#ifndef APIUTILS_H
#define APIUTILS_H

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>
#include <stdarg.h>
#include <errno.h>

#define MAXLINE 1024

// The string representation for an integer must account for: an optional '-/+', then
// 10 digits (max signed 32-bit int). Always add one to this for a null terminator.
#define MAXCHARSFOR32BITINT 11

#if defined(_MSC_VER) && !defined(__llvm__) && !defined(__INTEL_COMPILER)
// MSVC under Windows doesn't have unistd.h, but does define functions like getcwd and chdir
#include <direct.h>
#define getcwd _getcwd
#define chdir _chdir
#else
#include <unistd.h>
#endif

#if defined(_MSC_VER) && !defined(__llvm__) && !defined(__INTEL_COMPILER)
#define APPLY_FORMAT_ATTRIBUTE 0
#elif defined(__has_attribute)
#define APPLY_FORMAT_ATTRIBUTE __has_attribute(format)
#elif defined(__GNUC__) || defined(__clang__)
#define APPLY_FORMAT_ATTRIBUTE 1
#else
#define APPLY_FORMAT_ATTRIBUTE 0
#endif

#if APPLY_FORMAT_ATTRIBUTE
#if defined(__GNUC__) && !defined(__clang__)
#define FORMAT_PRINTF(formatIndex, firstArg) __attribute__((format(gnu_printf, formatIndex, firstArg)))
#else
#define FORMAT_PRINTF(formatIndex, firstArg) __attribute__((format(printf, formatIndex, firstArg)))
#endif
#else
#define FORMAT_PRINTF(formatIndex, firstArg)
#endif

    // These methods control whether gp_ErrorMessage() and gp_Message() calls
    // emit output or skip producing output (the default)
    unsigned gp_GetQuietMode(void);
    void gp_SetQuietMode(unsigned newQuietMode);

#define QUIETMODE_NONE 0
#define QUIETMODE_ERRORS 1
#define QUIETMODE_MESSAGES 2
#define QUIETMODE_ALL 0XFFFFFFFF

    // These methods get and set the flags that apply to the graphLib as a
    // whole, rather than to one graph. No library flag is set by default.
    int gp_GetLibraryFlags(void);
    void gp_SetLibraryFlags(int newLibraryFlags);

// LIBRARYFLAGS_UTF8_FILE_NAMES tells the graphLib that the file names it is
// given are encoded in UTF-8. On Windows, the graphLib then opens, and when
// needed removes, a named file through the wide character functions of the C
// runtime, and a file name that is not valid UTF-8 cannot be opened. Without
// the flag, a file name is given to fopen() as it is, and on Windows fopen()
// reads it in the active code page. On other systems, fopen() accepts UTF-8
// file names, so the flag changes nothing there.
#define LIBRARYFLAGS_UTF8_FILE_NAMES 1

    void gp_Message(const char *message, ...) FORMAT_PRINTF(1, 2);
    void gp_MessagePrompt(const char *message, ...) FORMAT_PRINTF(1, 2);

#define gp_ErrorMessage(...) (gp_LogErrorMessage(__LINE__, __FILE__, __VA_ARGS__))
    void gp_LogErrorMessage(int lineNum, const char *srcFileName, const char *message, ...) FORMAT_PRINTF(3, 4);

    int gp_GetRandomNumber(int NMin, int NMax);

#ifdef __cplusplus
}
#endif

#endif
