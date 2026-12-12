/*
Copyright (c) 1997-2026, John M. Boyer
All rights reserved.
See the LICENSE.TXT file for licensing information.
*/

#include "appconst.h"

#include "apiutils.h"
#include "apiutils.private.h"

#ifdef WINDOWS
// For converting a UTF-8 file name to wide characters in _gp_OpenFile() and
// _gp_RemoveFile(). Included here only, to keep its macros out of the headers.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>
#endif

// The graphLib gp_ErrorMessage() and gp_Message() calls are suppressed by
// default, but an application can turn them on if desired.
static unsigned quietMode = QUIETMODE_ALL;

unsigned gp_GetQuietMode(void)
{
    return quietMode;
}

void gp_SetQuietMode(unsigned newQuietMode)
{
    quietMode = newQuietMode;
}

// The flags that apply to the graphLib as a whole. None is set by default.
static int graphLibFlags = 0;

int gp_GetLibraryFlags(void)
{
    return graphLibFlags;
}

void gp_SetLibraryFlags(int newLibraryFlags)
{
    graphLibFlags = newLibraryFlags;
}

#ifdef WINDOWS
/********************************************************************
 _gp_WidenUtf8String()

 Returns an allocated wide character copy of a string encoded in UTF-8,
 for the caller to free, or NULL if the string is not valid UTF-8 or the
 copy cannot be allocated.
 ********************************************************************/

static wchar_t *_gp_WidenUtf8String(char const *str)
{
    wchar_t *wideStr = NULL;

    // With a length of -1, the count includes the terminating null character
    int numWideChars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, str, -1, NULL, 0);

    if (numWideChars <= 0)
    {
        gp_ErrorMessage("Failed to calculate wide width for a UTF-8 string.");
        return NULL;
    }

    if ((wideStr = (wchar_t *)malloc((size_t)numWideChars * sizeof(wchar_t))) == NULL)
    {
        gp_ErrorMessage("Memory allocation failure.");
        return NULL;
    }

    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, str, -1, wideStr, numWideChars) != numWideChars)
    {
        gp_ErrorMessage("Failed to widen UTF-8 string.");
        free(wideStr);
        return NULL;
    }

    return wideStr;
}
#endif

/********************************************************************
 _gp_OpenFile()

 Opens the file named by fileName in the given fopen() mode and returns
 it, or NULL if it cannot be opened.

 On Windows, when the library flag LIBRARYFLAGS_UTF8_FILE_NAMES is set,
 the fileName is converted from UTF-8 and the file is opened with
 _wfopen(), and a fileName that is not valid UTF-8 cannot be opened.
 Otherwise, the file is opened with fopen().

 If pOpenedWithWideName is not NULL, then it receives TRUE if the file
 was opened with _wfopen() and FALSE otherwise, for _gp_RemoveFile().
 ********************************************************************/

FILE *_gp_OpenFile(char const *fileName, char const *mode, int *pOpenedWithWideName)
{
    FILE *theFile = NULL;

    if (pOpenedWithWideName != NULL)
        (*pOpenedWithWideName) = FALSE;

    if (fileName == NULL || mode == NULL)
        return NULL;

#ifdef WINDOWS
    if (gp_GetLibraryFlags() & LIBRARYFLAGS_UTF8_FILE_NAMES)
    {
        wchar_t wideMode[8];
        wchar_t *wideFileName = NULL;
        size_t modeLength = strlen(mode);

        if (modeLength >= sizeof(wideMode) / sizeof(wideMode[0]))
        {
            gp_ErrorMessage("Unexpected file mode descriptor.");
            return NULL;
        }

        // The modes are ASCII, so each character widens to itself
        for (size_t i = 0; i <= modeLength; i++)
            wideMode[i] = (wchar_t)(unsigned char)mode[i];

        if ((wideFileName = _gp_WidenUtf8String(fileName)) == NULL)
        {
            gp_ErrorMessage("Failed to widen UTF-8 encoded file name string.");
            return NULL;
        }

        theFile = _wfopen(wideFileName, wideMode);
        free(wideFileName);

        if (theFile != NULL && pOpenedWithWideName != NULL)
            (*pOpenedWithWideName) = TRUE;
    }
    else
    {
        theFile = fopen(fileName, mode);
    }
#else
    theFile = fopen(fileName, mode);
#endif

    if (theFile == NULL)
        gp_ErrorMessage("Failed to open file '%s'", fileName);

    return theFile;
}

/********************************************************************
 _gp_RemoveFile()

 Removes the file named by fileName, the way it was opened: with
 _wremove() on the name converted from UTF-8 if openedWithWideName is
 TRUE, which _gp_OpenFile() only reports on Windows, and with remove()
 otherwise. The library flags are not consulted, since they may have
 changed after the file was opened.

 Returns OK if the file was removed, NOTOK otherwise.
 ********************************************************************/

int _gp_RemoveFile(char const *fileName, int openedWithWideName)
{
    int Result = OK;

    if (fileName == NULL)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

#ifdef WINDOWS
    if (openedWithWideName)
    {
        wchar_t *wideFileName = _gp_WidenUtf8String(fileName);

        if (wideFileName == NULL)
        {
            gp_ErrorMessage("Failed to widen UTF-8 encoded file name string.");
            return NOTOK;
        }
        else 
        {
            Result = _wremove(wideFileName) == 0 ? OK : NOTOK;
            free(wideFileName);
        }
    }
    else
    {
        Result = remove(fileName) == 0 ? OK : NOTOK;
    }
#else
    Result = remove(fileName) == 0 ? OK : NOTOK;
    // This suppresses an unused parameter warning
    (void)openedWithWideName;
#endif

    if (Result != OK)
        gp_ErrorMessage("Failed to remove file '%s'.", fileName);

    return Result;
}

void gp_Message(const char *message, ...)
{
    if (!(gp_GetQuietMode() & QUIETMODE_MESSAGES))
    {
        va_list args;

        va_start(args, message);
        vfprintf(stdout, message, args);
        va_end(args);

        fprintf(stdout, "\n");

        fflush(stdout);
    }
}

void gp_MessagePrompt(const char *message, ...)
{
    if (!(gp_GetQuietMode() & QUIETMODE_MESSAGES))
    {
        va_list args;

        va_start(args, message);
        vfprintf(stdout, message, args);
        va_end(args);

        fprintf(stdout, " ");

        fflush(stdout);
    }
}

void gp_LogErrorMessage(int lineNum, const char *srcFileName, const char *message, ...)
{
    if (!(gp_GetQuietMode() & QUIETMODE_ERRORS))
    {
        va_list args;

        fprintf(stderr, "[ERROR] ");

        va_start(args, message);
        vfprintf(stderr, message, args);
        va_end(args);

        if (lineNum > 0 && srcFileName != NULL)
            fprintf(stderr, "\n\ton line %d of '%s'", lineNum, srcFileName);

        fprintf(stderr, "\n");

        fflush(stderr);
    }
}

/********************************************************************
 gp_GetRandomNumber()
 This function generates a random number between NMin and NMax
 inclusive.  It assumes that the caller has called srand().
 It calls rand(), but before truncating to the proper range,
 it adds the high bits of the rand() result into the low bits.
 The result of this is that the randomness appearing in the
 truncated bits also has an affect on the non-truncated bits.
 ********************************************************************/

int gp_GetRandomNumber(int NMin, int NMax)
{
    unsigned int N = (unsigned int)rand();

    if (NMax < NMin)
        return NMin;

    /* Folded in unsigned arithmetic because the additions below overflow a
       signed int for rand() results just below INT_MAX. */

    N += ((N & 0xFFFF0000) >> 16);
    N += ((N & 0x0000FF00) >> 8);
    N %= (unsigned int)(NMax - NMin + 1);
    return (int)(N & 0x7FFFFFFF) + NMin;
}

/********************************************************************
 debugNOTOK()

 This function returns the literal value of NOTOK. In debug mode,
 NOTOK is redefined to first use printf() to emit information about
 where in the code a NOTOK has occurred. Then, this method is invoked
 so that the debug version of NOTOK still returns the NOTOK value.

 Rather than just returning 0 in the debug-mode NOTOK macro, we
 invoke this method because it gives the option (with recompilation)
 of having the program exit on the first NOTOK occurrence. That
 option is off by default, so we normally get a stack trace of the
 NOTOK occcurences, but on an exhaustive, long-run test, it can be
 handy to stop on the first error since otherwise the error message
 might not be seen.
 ********************************************************************/

#ifdef DEBUG
int debugNOTOK(void)
{
    // exit(-1);
    return 0; // NOTOK is normally defined to be zero
}
#endif

// LOGGING is not defined in the standard compile configuration.
// A graphLib developer can uncomment LOGGING in apiutils.private.h
#ifdef LOGGING

/********************************************************************
 _Log()

 When the project is compiled with LOGGING enabled, this method writes
 a string to the file Edge_Addition_Planarity_Suite.LOG in the current
 working directory.

 On first write, the file is created or cleared.
 Call this method with NULL to close the log file.
 ********************************************************************/

void closeLogFileAtExit(void);

void _Log(char const *Str)
{
    static FILE *logfile = NULL;
    static int triedlogfile = FALSE;

    if (logfile == NULL && !triedlogfile)
    {
        triedlogfile = TRUE;
        if (atexit(closeLogFileAtExit) != 0)
            gp_ErrorMessage("Unable to set up atexit() to close EAPS.LOG on exit");
        else
        {
            if ((logfile = fopen("EAPS.LOG", WRITETEXT)) == NULL)
            {
                char cwd[MAXLINE + 1];
                if (getcwd(cwd, MAXLINE) != NULL)
                    gp_ErrorMessage("Failed to open EAPS.LOG for writing. "
                                    "Current working directory is '%s'",
                                    cwd);
                else
                    gp_ErrorMessage("Failed to open EAPS.LOG for writing. "
                                    "Unable to get current working directory");
            }
        }
    }

    if (logfile != NULL)
    {
        if (Str != NULL)
        {
            fprintf(logfile, "%s", Str);
            fflush(logfile);
        }
        else
        {
            fclose(logfile);
            logfile = NULL;
        }
    }
}

void _LogLine(char const *Str)
{
    _Log(Str);
    _Log("\n");
}

void closeLogFileAtExit(void)
{
    _gp_Log(NULL);
}

static char LogStr[MAXLINE + 1];

char *_MakeLogStr1(const char *format, int one)
{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
    sprintf(LogStr, format, one);
#pragma GCC diagnostic pop
    return LogStr;
}

char *_MakeLogStr2(const char *format, int one, int two)
{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
    sprintf(LogStr, format, one, two);
#pragma GCC diagnostic pop
    return LogStr;
}

char *_MakeLogStr3(const char *format, int one, int two, int three)
{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
    sprintf(LogStr, format, one, two, three);
#pragma GCC diagnostic pop
    return LogStr;
}

char *_MakeLogStr4(const char *format, int one, int two, int three, int four)
{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
    sprintf(LogStr, format, one, two, three, four);
#pragma GCC diagnostic pop
    return LogStr;
}

char *_MakeLogStr5(const char *format, int one, int two, int three, int four, int five)
{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
    sprintf(LogStr, format, one, two, three, four, five);
#pragma GCC diagnostic pop
    return LogStr;
}

#endif // LOGGING
