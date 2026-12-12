/*
Copyright (c) 1997-2026, John M. Boyer
All rights reserved.
See the LICENSE.TXT file for licensing information.
*/

#include "../../../planarityApp/planarity.h"

#include "../../../graphLib/io/strOrFile.h"

#include "../../../graphLib/io/g6-read-iterator.h"
#include "../../../graphLib/io/g6-write-iterator.h"
#include "../../../graphLib/io/s6-read-iterator.h"
#include "../../../graphLib/io/s6-write-iterator.h"
#include "../../../graphLib/io/d6-read-iterator.h"
#include "../../../graphLib/io/d6-write-iterator.h"
#include "../../../graphLib/io/gp-read-iterator.h"
#include "../../../graphLib/io/gp-write-iterator.h"

#ifdef WINDOWS
#include <windows.h>
#include <wchar.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

/* Private function declarations (exported within system) */
int runFileNameTests(void);

// How the functions below, which reach the file system without the graphLib,
// read the bytes of a file name. The reading matters on Windows only, where a
// name is converted to wide characters either from UTF-8 or from the active
// code page, the latter being what fopen() does there.
#define NAME_IS_UTF8 0
#define NAME_IN_CODE_PAGE 1

// U+0111 U+1ED3 '-' 't' 'h' U+1ECB in UTF-8, the file name of issue #383
#define UNICODE_STEM "\xC4\x91\xE1\xBB\x93-th\xE1\xBB\x8B"

static char const *ledaGraphText =
    "LEDA.GRAPH\nvoid\nvoid\n-2\n\n5\n|{v1}|\n|{v2}|\n|{v3}|\n|{v4}|\n|{v5}|\n\n"
    "4\n1 3 0 |{}|\n1 5 0 |{}|\n2 4 0 |{}|\n4 5 0 |{}|\n";

// The directory in which the tests make their files, as UTF-8
static char *testDir = NULL;

// TRUE where a file written under the UTF-8 reading of a name can be told
// from one written under the code page reading of the same bytes: on Windows,
// with active code page 1252 and a test directory whose name is ASCII
static int namesCanBeToldApart = FALSE;

// TRUE where a file name given to fopen() reaches the test directory, which
// on Windows it only does if the name of the directory is ASCII or the active
// code page is UTF-8
static int fopenReachesTestDir = FALSE;

static int failures = 0;

// The quiet mode in force when the tests began is stored here, replacing the
// initialization value below. A failed expectation is reported under the
// stored quiet mode, as is the failure of a test that has silenced the
// messages of calls that are meant to fail.
static unsigned reportingQuietMode = QUIETMODE_NONE;

/****************************************************************************
 expectTrue()

 Counts and reports a failed expectation; returns the condition.
 ****************************************************************************/

static int expectTrue(int condition, char const *what)
{
    if (!condition)
    {
        unsigned quietModeCache = gp_GetQuietMode();

        gp_SetQuietMode(reportingQuietMode);
        gp_ErrorMessage("Failed file name test: %s", what);
        gp_SetQuietMode(quietModeCache);

        failures++;
    }

    return condition;
}

/****************************************************************************
 The file system, reached without the graphLib
 ****************************************************************************/

#ifdef WINDOWS

// Returns an allocated wide character copy of a name, or NULL
static wchar_t *widenName(char const *name, int reading)
{
    UINT codePage = reading == NAME_IN_CODE_PAGE ? CP_ACP : CP_UTF8;
    DWORD flags = reading == NAME_IN_CODE_PAGE ? 0 : MB_ERR_INVALID_CHARS;
    wchar_t *wideName = NULL;
    int numWideChars = MultiByteToWideChar(codePage, flags, name, -1, NULL, 0);

    if (numWideChars <= 0)
        return NULL;

    if ((wideName = (wchar_t *)malloc((size_t)numWideChars * sizeof(wchar_t))) == NULL)
        return NULL;

    if (MultiByteToWideChar(codePage, flags, name, -1, wideName, numWideChars) != numWideChars)
    {
        free(wideName);
        return NULL;
    }

    return wideName;
}

// Returns an allocated UTF-8 copy of a wide character name, or NULL
static char *narrowName(wchar_t const *wideName)
{
    char *name = NULL;
    int numBytes = WideCharToMultiByte(CP_UTF8, 0, wideName, -1, NULL, 0, NULL, NULL);

    if (numBytes <= 0)
        return NULL;

    if ((name = (char *)malloc((size_t)numBytes)) == NULL)
        return NULL;

    if (WideCharToMultiByte(CP_UTF8, 0, wideName, -1, name, numBytes, NULL, NULL) != numBytes)
    {
        free(name);
        return NULL;
    }

    return name;
}

// Returns an allocated "dir\name" in wide characters, or NULL
static wchar_t *joinWideNames(wchar_t const *dirName, wchar_t const *fileName)
{
    size_t dirLength = wcslen(dirName), fileLength = wcslen(fileName);
    wchar_t *joined = (wchar_t *)malloc((dirLength + fileLength + 2) * sizeof(wchar_t));

    if (joined != NULL)
    {
        memcpy(joined, dirName, dirLength * sizeof(wchar_t));
        joined[dirLength] = L'\\';
        memcpy(joined + dirLength + 1, fileName, (fileLength + 1) * sizeof(wchar_t));
    }

    return joined;
}

// Removes what a directory holds if removeContents and, if removeItself, the
// directory; counts what it held at its top level into *pNumEntries if that
// is not NULL. Returns NOTOK if the directory cannot be listed or something
// that was to be removed cannot be, OK otherwise.
static int visitWideDir(wchar_t const *dirName, int removeContents, int removeItself, int *pNumEntries)
{
    WIN32_FIND_DATAW findData;
    wchar_t *pattern = joinWideNames(dirName, L"*");
    HANDLE findHandle = INVALID_HANDLE_VALUE;
    int Result = OK;

    if (pNumEntries != NULL)
        (*pNumEntries) = 0;

    if (pattern == NULL)
        return NOTOK;

    findHandle = FindFirstFileW(pattern, &findData);
    free(pattern);

    if (findHandle == INVALID_HANDLE_VALUE)
        return NOTOK;

    do
    {
        wchar_t *entryName = NULL;

        if (wcscmp(findData.cFileName, L".") == 0 || wcscmp(findData.cFileName, L"..") == 0)
            continue;

        if (pNumEntries != NULL)
            (*pNumEntries)++;

        if (!removeContents)
            continue;

        if ((entryName = joinWideNames(dirName, findData.cFileName)) == NULL)
        {
            Result = NOTOK;
            continue;
        }

        if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            if (visitWideDir(entryName, TRUE, TRUE, NULL) != OK)
                Result = NOTOK;
        }
        else if (!DeleteFileW(entryName))
            Result = NOTOK;

        free(entryName);
    } while (FindNextFileW(findHandle, &findData));

    // The listing must have ended because nothing is left, not on an error
    if (GetLastError() != ERROR_NO_MORE_FILES)
        Result = NOTOK;

    FindClose(findHandle);

    if (removeItself && !RemoveDirectoryW(dirName))
        Result = NOTOK;

    return Result;
}

static FILE *openByName(char const *name, int reading, wchar_t const *wideMode)
{
    FILE *theFile = NULL;
    wchar_t *wideName = widenName(name, reading);

    if (wideName != NULL)
    {
        theFile = _wfopen(wideName, wideMode);
        free(wideName);
    }

    return theFile;
}

static FILE *openForReadingByName(char const *name, int reading)
{
    return openByName(name, reading, L"rb");
}

static FILE *openForWritingByName(char const *name, int reading)
{
    return openByName(name, reading, L"wb");
}

static int nameExists(char const *name, int reading)
{
    int exists = FALSE;
    wchar_t *wideName = widenName(name, reading);

    if (wideName != NULL)
    {
        exists = GetFileAttributesW(wideName) != INVALID_FILE_ATTRIBUTES ? TRUE : FALSE;
        free(wideName);
    }

    return exists;
}

static int makeDirByName(char const *name)
{
    int Result = OK;
    wchar_t *wideName = widenName(name, NAME_IS_UTF8);

    if (wideName != NULL)
    {
        Result = CreateDirectoryW(wideName, NULL) ? OK : NOTOK;
        free(wideName);
    }
    else
        Result = NOTOK;

    return Result;
}

static int visitDir(char const *dirName, int removeContents, int removeItself, int *pNumEntries)
{
    int Result = OK;
    wchar_t *wideName = widenName(dirName, NAME_IS_UTF8);

    if (pNumEntries != NULL)
        (*pNumEntries) = 0;

    if (wideName != NULL)
    {
        Result = visitWideDir(wideName, removeContents, removeItself, pNumEntries);
        free(wideName);
    }
    else
        Result = NOTOK;

    return Result;
}

// Makes a new directory under the directory for temporary files and returns
// its name as UTF-8 in *pDirName, for the caller to free. Returns OK with
// *pDirName NULL if no such directory can be made, so that the tests that
// need one are skipped.
static int makeTestDir(char **pDirName)
{
    wchar_t tempPath[MAX_PATH + 2];
    wchar_t dirName[MAX_PATH + 64];
    DWORD tempPathLength = GetTempPathW(MAX_PATH + 1, tempPath);

    (*pDirName) = NULL;

    if (tempPathLength == 0 || tempPathLength > MAX_PATH)
        return OK;

    // The path that GetTempPathW() returns ends in a backslash
    for (int attempt = 0; attempt < 100; attempt++)
    {
        if (_snwprintf(dirName, sizeof(dirName) / sizeof(dirName[0]), L"%lsplanarity-names-%lu-%d",
                       tempPath, (unsigned long)GetCurrentProcessId(), attempt) < 0)
            return OK;
        dirName[sizeof(dirName) / sizeof(dirName[0]) - 1] = L'\0';

        if (CreateDirectoryW(dirName, NULL))
        {
            if (((*pDirName) = narrowName(dirName)) == NULL)
            {
                RemoveDirectoryW(dirName);
                return NOTOK;
            }
            return OK;
        }

        if (GetLastError() != ERROR_ALREADY_EXISTS)
            return OK;
    }

    return OK;
}

static int nameIsAscii(char const *name)
{
    for (char const *p = name; *p != '\0'; p++)
        if ((unsigned char)(*p) >= 0x80)
            return FALSE;

    return TRUE;
}

// Without the flag, fopen() reads the name of the test directory in the
// active code page, so it reaches the directory only if that name is ASCII
// or the active code page is UTF-8
static int fopenReachesDir(char const *dirName)
{
    return GetACP() == CP_UTF8 || nameIsAscii(dirName) ? TRUE : FALSE;
}

static int canTellNamesApart(char const *dirName)
{
    return GetACP() == 1252 && nameIsAscii(dirName) ? TRUE : FALSE;
}

#else

static FILE *openForReadingByName(char const *name, int reading)
{
    (void)reading;
    return fopen(name, "rb");
}

static FILE *openForWritingByName(char const *name, int reading)
{
    (void)reading;
    return fopen(name, "wb");
}

static int nameExists(char const *name, int reading)
{
    (void)reading;
    return access(name, F_OK) == 0 ? TRUE : FALSE;
}

static int makeDirByName(char const *name)
{
    return mkdir(name, 0700) == 0 ? OK : NOTOK;
}

// Removes what a directory holds if removeContents and, if removeItself, the
// directory; counts what it held at its top level into *pNumEntries if that
// is not NULL. Returns NOTOK if the directory cannot be listed or something
// that was to be removed cannot be, OK otherwise.
static int visitDir(char const *dirName, int removeContents, int removeItself, int *pNumEntries)
{
    DIR *dir = opendir(dirName);
    struct dirent *entry = NULL;
    int Result = OK;

    if (pNumEntries != NULL)
        (*pNumEntries) = 0;

    if (dir == NULL)
        return NOTOK;

    for (;;)
    {
        char *entryName = NULL;
        struct stat entryStat;

        // The listing must end because nothing is left, not on an error
        errno = 0;
        if ((entry = readdir(dir)) == NULL)
        {
            if (errno != 0)
                Result = NOTOK;
            break;
        }

        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;

        if (pNumEntries != NULL)
            (*pNumEntries)++;

        if (!removeContents)
            continue;

        if ((entryName = (char *)malloc(strlen(dirName) + strlen(entry->d_name) + 2)) == NULL)
        {
            Result = NOTOK;
            continue;
        }

        sprintf(entryName, "%s/%s", dirName, entry->d_name);

        if (stat(entryName, &entryStat) == 0 && S_ISDIR(entryStat.st_mode))
        {
            if (visitDir(entryName, TRUE, TRUE, NULL) != OK)
                Result = NOTOK;
        }
        else if (unlink(entryName) != 0)
            Result = NOTOK;

        free(entryName);
    }

    closedir(dir);

    if (removeItself && rmdir(dirName) != 0)
        Result = NOTOK;

    return Result;
}

// Makes a new directory in the first of /tmp, /var/tmp and the directories
// that TMP, TEMP and TMPDIR name that can be written to, and returns its name
// in *pDirName, for the caller to free. Returns OK with *pDirName NULL if no
// such directory can be made, so that the tests that need one are skipped.
static int makeTestDir(char **pDirName)
{
    char const *candidates[] = {"/tmp", "/var/tmp", getenv("TMP"), getenv("TEMP"), getenv("TMPDIR")};
    char const *suffix = "/planarity-names-XXXXXX";
    char const *base = NULL;

    (*pDirName) = NULL;

    for (size_t i = 0; base == NULL && i < sizeof(candidates) / sizeof(candidates[0]); i++)
    {
        if (candidates[i] != NULL && candidates[i][0] != '\0' && access(candidates[i], W_OK | X_OK) == 0)
            base = candidates[i];
    }

    if (base == NULL)
        return OK;

    if (((*pDirName) = (char *)malloc(strlen(base) + strlen(suffix) + 1)) == NULL)
        return NOTOK;

    sprintf(*pDirName, "%s%s", base, suffix);

    if (mkdtemp(*pDirName) == NULL)
    {
        free(*pDirName);
        (*pDirName) = NULL;
    }

    return OK;
}

static int fopenReachesDir(char const *dirName)
{
    (void)dirName;
    return TRUE;
}

static int canTellNamesApart(char const *dirName)
{
    (void)dirName;
    return FALSE;
}

#endif

/****************************************************************************
 Helpers on top of the above
 ****************************************************************************/

// Returns an allocated name of a file in the test directory, or NULL
static char *nameInTestDir(char const *fileName)
{
    char *name = (char *)malloc(strlen(testDir) + strlen(fileName) + 2);

    if (name != NULL)
        sprintf(name, "%s%c%s", testDir, FILE_DELIMITER, fileName);

    return name;
}

static int writeTextByName(char const *name, int reading, char const *text)
{
    FILE *theFile = openForWritingByName(name, reading);
    int Result = OK;

    if (theFile != NULL)
    {
        Result = fputs(text, theFile) >= 0 ? OK : NOTOK;
        if (fclose(theFile) != 0)
            Result = NOTOK;
    }
    else
        Result = NOTOK;

    return Result;
}

// Returns the content of a file as an allocated string without its carriage
// returns, which a text stream adds on Windows, or NULL
static char *readTextByName(char const *name, int reading)
{
    FILE *theFile = openForReadingByName(name, reading);
    char *text = NULL;
    size_t length = 0, capacity = 256;
    int c = 0;

    if (theFile == NULL)
        return NULL;

    text = (char *)malloc(capacity);

    while (text != NULL && (c = fgetc(theFile)) != EOF)
    {
        if (c == '\r')
            continue;

        if (length + 2 > capacity)
        {
            char *moreText = (char *)realloc(text, capacity * 2);

            if (moreText == NULL)
            {
                free(text);
                text = NULL;
                break;
            }

            text = moreText;
            capacity *= 2;
        }

        text[length++] = (char)c;
    }

    if (text != NULL)
        text[length] = '\0';

    fclose(theFile);

    return text;
}

static int fileHasText(char const *name, int reading, char const *expectedText)
{
    char *text = readTextByName(name, reading);
    int Result = text != NULL && expectedText != NULL && strcmp(text, expectedText) == 0 ? TRUE : FALSE;

    free(text);

    return Result;
}

// Removes what the tests made in the test directory, and fails the tests if
// something is left there
static void emptyTestDir(void)
{
    int numEntries = -1;

    expectTrue(visitDir(testDir, TRUE, FALSE, NULL) == OK &&
                   visitDir(testDir, FALSE, FALSE, &numEntries) == OK && numEntries == 0,
               "the files of a test can be removed");
}

static void setUtf8FileNames(int enable)
{
    if (enable)
        gp_SetLibraryFlags(gp_GetLibraryFlags() | LIBRARYFLAGS_UTF8_FILE_NAMES);
    else
        gp_SetLibraryFlags(gp_GetLibraryFlags() & ~LIBRARYFLAGS_UTF8_FILE_NAMES);
}

// Returns K4 with an added vertex of degree one when order is 5, or a path
// when order is 3, as a new graph, or NULL
static graphP makeTestGraph(int order)
{
    graphP theGraph = gp_New();
    int first = 0;

    if (theGraph == NULL || gp_EnsureVertexCapacity(theGraph, order) != OK)
    {
        gp_Free(&theGraph);
        return NULL;
    }

    first = gp_LowerBoundVertices(theGraph);

    for (int v = first + 1; v < first + order; v++)
    {
        for (int u = (order == 3 ? v - 1 : first); u < v && u < first + 4; u++)
        {
            if (order == 5 && v == first + 4 && u != first)
                continue;

            if (gp_AddEdge(theGraph, u, 0, v, 0) != OK)
            {
                gp_Free(&theGraph);
                return NULL;
            }
        }
    }

    return theGraph;
}

// Returns what the graphLib writes for a graph in a write mode, or NULL
static char *graphText(graphP theGraph, int writeMode)
{
    char *text = NULL;

    if (gp_WriteToString(theGraph, &text, writeMode) != OK)
    {
        free(text);
        text = NULL;
    }

    return text;
}

static int sameGraphs(graphP theGraph, graphP theOtherGraph)
{
    char *text = graphText(theGraph, WRITE_ADJMATRIX);
    char *otherText = graphText(theOtherGraph, WRITE_ADJMATRIX);
    int Result = text != NULL && otherText != NULL && strcmp(text, otherText) == 0 ? TRUE : FALSE;

    free(text);
    free(otherText);

    return Result;
}

// Reads the named file into a new graph and tells whether it equals theGraph
static int fileReadsAs(char const *name, graphP theGraph)
{
    graphP readGraph = gp_New();
    int Result = readGraph != NULL && gp_Read(readGraph, name) == OK && sameGraphs(theGraph, readGraph) ? TRUE : FALSE;

    gp_Free(&readGraph);

    return Result;
}

/****************************************************************************
 testLibraryFlags()
 ****************************************************************************/

static int testLibraryFlags(void)
{
    int failuresBefore = failures;
    unsigned quietModeCache = gp_GetQuietMode();
    int libraryFlagsCache = gp_GetLibraryFlags();
    int otherLibraryFlag = 32768;

    gp_Message("Testing library flag for UTF-8 encoded file name mode.");

    expectTrue((gp_GetLibraryFlags() & LIBRARYFLAGS_UTF8_FILE_NAMES) == 0, "UTF-8 file name encoding mode is not set by default");

    gp_SetLibraryFlags(gp_GetLibraryFlags() | LIBRARYFLAGS_UTF8_FILE_NAMES);
    expectTrue((gp_GetLibraryFlags() & LIBRARYFLAGS_UTF8_FILE_NAMES) == LIBRARYFLAGS_UTF8_FILE_NAMES, "Set UTF-8 file name encoding mode");

    gp_SetLibraryFlags(gp_GetLibraryFlags() | otherLibraryFlag);
    expectTrue((gp_GetLibraryFlags() & (LIBRARYFLAGS_UTF8_FILE_NAMES | otherLibraryFlag)) == (LIBRARYFLAGS_UTF8_FILE_NAMES | otherLibraryFlag),
               "Setting a bit other than for UTF-8 file name encoding is kept");

    expectTrue(gp_GetQuietMode() == quietModeCache, "Setting other library flags does not change quiet mode");

    gp_SetQuietMode(QUIETMODE_ALL);
    expectTrue((gp_GetLibraryFlags() & (LIBRARYFLAGS_UTF8_FILE_NAMES | otherLibraryFlag)) == (LIBRARYFLAGS_UTF8_FILE_NAMES | otherLibraryFlag),
               "Setting quiet mode to ALL leaves the other library flags alone.");

    gp_SetQuietMode(QUIETMODE_NONE);
    expectTrue((gp_GetLibraryFlags() & (LIBRARYFLAGS_UTF8_FILE_NAMES | otherLibraryFlag)) == (LIBRARYFLAGS_UTF8_FILE_NAMES | otherLibraryFlag),
               "Setting quiet mode to NONE leaves the other library flags alone.");

    gp_SetLibraryFlags(0);
    expectTrue(gp_GetLibraryFlags() == 0, "All library flags can be cleared");

    gp_SetQuietMode(quietModeCache);
    gp_SetLibraryFlags(libraryFlagsCache);

    return failures == failuresBefore ? OK : NOTOK;
}

/****************************************************************************
 testReadByName()

 With the flag set, gp_Read() opens a file that has the UTF-8 name, in each
 format it detects.
 ****************************************************************************/

static int testReadByName(void)
{
    int failuresBefore = failures;
    int writeModes[] = {WRITE_ADJLIST, WRITE_ADJMATRIX, WRITE_G6, WRITE_SPARSE6, WRITE_DIGRAPH6, WRITE_GRAPHML};
    graphP theGraph = makeTestGraph(5);
    graphP ledaGraph = gp_New();
    char *name = nameInTestDir(UNICODE_STEM ".txt");
    char *asciiName = nameInTestDir("plain.txt");

    gp_Message("Testing graph file reading with a UTF-8 encoded file name.");

    setUtf8FileNames(TRUE);

    if (expectTrue(theGraph != NULL && ledaGraph != NULL && name != NULL && asciiName != NULL, "the read test can be set up"))
    {
        for (size_t i = 0; i < sizeof(writeModes) / sizeof(writeModes[0]); i++)
        {
            char *text = graphText(theGraph, writeModes[i]);

            if (expectTrue(text != NULL && writeTextByName(name, NAME_IS_UTF8, text) == OK, "a file with the UTF-8 name can be made"))
                expectTrue(fileReadsAs(name, theGraph), "gp_Read() reads the file that has the UTF-8 name");

            free(text);
            emptyTestDir();
        }

        if (expectTrue(writeTextByName(name, NAME_IS_UTF8, ledaGraphText) == OK, "a LEDA file with the UTF-8 name can be made"))
            expectTrue(gp_Read(ledaGraph, name) == OK && gp_GetN(ledaGraph) == 5 && gp_GetM(ledaGraph) == 4,
                       "gp_Read() reads the LEDA file that has the UTF-8 name");
        emptyTestDir();

        {
            char *text = graphText(theGraph, WRITE_ADJLIST);

            if (expectTrue(text != NULL && writeTextByName(asciiName, NAME_IS_UTF8, text) == OK, "a file with an ASCII name can be made"))
                expectTrue(fileReadsAs(asciiName, theGraph), "gp_Read() reads a file with an ASCII name when the flag is set");

            free(text);
            emptyTestDir();
        }
    }

    setUtf8FileNames(FALSE);

    free(name);
    free(asciiName);
    gp_Free(&theGraph);
    gp_Free(&ledaGraph);

    return failures == failuresBefore ? OK : NOTOK;
}

/****************************************************************************
 testWriteByName()

 With the flag set, gp_Write() makes the file that has the UTF-8 name, in
 each write mode, and no file under the code page reading of the name.
 ****************************************************************************/

static int testWriteByName(void)
{
    int failuresBefore = failures;
    int writeModes[] = {WRITE_ADJLIST, WRITE_ADJMATRIX, WRITE_DEBUGINFO, WRITE_G6, WRITE_SPARSE6, WRITE_DIGRAPH6, WRITE_GRAPHML};
    graphP theGraph = makeTestGraph(5);
    char *name = nameInTestDir(UNICODE_STEM ".txt");

    gp_Message("Testing graph file writing with a UTF-8 encoded file name.");

    setUtf8FileNames(TRUE);

    if (expectTrue(theGraph != NULL && name != NULL, "the write test can be set up"))
    {
        for (size_t i = 0; i < sizeof(writeModes) / sizeof(writeModes[0]); i++)
        {
            expectTrue(gp_Write(theGraph, name, writeModes[i]) == OK, "gp_Write() writes to the UTF-8 name");

            if (namesCanBeToldApart)
                expectTrue(!nameExists(name, NAME_IN_CODE_PAGE), "gp_Write() makes no file under the code page reading of the name");

            if (writeModes[i] == WRITE_DEBUGINFO)
            {
                // This mode cannot be written to a string or read back
                char *writtenText = readTextByName(name, NAME_IS_UTF8);

                expectTrue(writtenText != NULL && strncmp(writtenText, "DEBUG N=5 M=7\n", 14) == 0,
                           "the file that has the UTF-8 name holds the debug information");
                free(writtenText);
            }
            else
            {
                char *expectedText = graphText(theGraph, writeModes[i]);

                expectTrue(fileHasText(name, NAME_IS_UTF8, expectedText), "the file that has the UTF-8 name holds what gp_Write() wrote");
                expectTrue(fileReadsAs(name, theGraph), "what gp_Write() wrote is read back by gp_Read()");
                free(expectedText);
            }

            emptyTestDir();
        }
    }

    setUtf8FileNames(FALSE);

    free(name);
    gp_Free(&theGraph);

    return failures == failuresBefore ? OK : NOTOK;
}

/****************************************************************************
 testIteratorsByName()

 With the flag set, the write and read iterators open the file that has the
 UTF-8 name: those of graph6, sparse6 and digraph6, and the general ones.
 ****************************************************************************/

static int testIteratorsByName(void)
{
    int failuresBefore = failures;
    graphP theGraph = makeTestGraph(5);
    graphP readGraph = NULL;
    char *name = nameInTestDir(UNICODE_STEM ".txt");

    gp_Message("Testing graph file read/write iterators with a UTF-8 encoded file name.");

    setUtf8FileNames(TRUE);

    if (expectTrue(theGraph != NULL && name != NULL, "the iterator test can be set up"))
    {
        G6WriteIteratorP g6Writer = NULL;
        G6ReadIteratorP g6Reader = NULL;
        S6WriteIteratorP s6Writer = NULL;
        S6ReadIteratorP s6Reader = NULL;
        D6WriteIteratorP d6Writer = NULL;
        D6ReadIteratorP d6Reader = NULL;
        GPWriteIteratorP gpWriter = NULL;
        GPReadIteratorP gpReader = NULL;

        // graph6
        expectTrue(g6_NewWriter(&g6Writer, theGraph) == OK &&
                       g6_InitWriterWithFileName(g6Writer, name) == OK &&
                       g6_WriteGraph(g6Writer) == OK,
                   "the graph6 write iterator writes to the UTF-8 name");
        g6_FreeWriter(&g6Writer);
        expectTrue(nameExists(name, NAME_IS_UTF8), "the graph6 write iterator made the file that has the UTF-8 name");
        if (namesCanBeToldApart)
            expectTrue(!nameExists(name, NAME_IN_CODE_PAGE), "the graph6 write iterator made no file under the code page reading");
        expectTrue((readGraph = gp_New()) != NULL &&
                       g6_NewReader(&g6Reader, readGraph) == OK &&
                       g6_InitReaderWithFileName(g6Reader, name) == OK &&
                       g6_ReadGraph(g6Reader) == OK &&
                       sameGraphs(theGraph, readGraph),
                   "the graph6 read iterator reads the file that has the UTF-8 name");
        g6_FreeReader(&g6Reader);
        gp_Free(&readGraph);
        emptyTestDir();

        // sparse6
        expectTrue(s6_NewWriter(&s6Writer, theGraph) == OK &&
                       s6_InitWriterWithFileName(s6Writer, name) == OK &&
                       s6_WriteGraph(s6Writer) == OK,
                   "the sparse6 write iterator writes to the UTF-8 name");
        s6_FreeWriter(&s6Writer);
        expectTrue(nameExists(name, NAME_IS_UTF8), "the sparse6 write iterator made the file that has the UTF-8 name");
        if (namesCanBeToldApart)
            expectTrue(!nameExists(name, NAME_IN_CODE_PAGE), "the sparse6 write iterator made no file under the code page reading");
        expectTrue((readGraph = gp_New()) != NULL &&
                       s6_NewReader(&s6Reader, readGraph) == OK &&
                       s6_InitReaderWithFileName(s6Reader, name) == OK &&
                       s6_ReadGraph(s6Reader) == OK &&
                       sameGraphs(theGraph, readGraph),
                   "the sparse6 read iterator reads the file that has the UTF-8 name");
        s6_FreeReader(&s6Reader);
        gp_Free(&readGraph);
        emptyTestDir();

        // digraph6
        expectTrue(d6_NewWriter(&d6Writer, theGraph) == OK &&
                       d6_InitWriterWithFileName(d6Writer, name) == OK &&
                       d6_WriteGraph(d6Writer) == OK,
                   "the digraph6 write iterator writes to the UTF-8 name");
        d6_FreeWriter(&d6Writer);
        expectTrue(nameExists(name, NAME_IS_UTF8), "the digraph6 write iterator made the file that has the UTF-8 name");
        if (namesCanBeToldApart)
            expectTrue(!nameExists(name, NAME_IN_CODE_PAGE), "the digraph6 write iterator made no file under the code page reading");
        expectTrue((readGraph = gp_New()) != NULL &&
                       d6_NewReader(&d6Reader, readGraph) == OK &&
                       d6_InitReaderWithFileName(d6Reader, name) == OK &&
                       d6_ReadGraph(d6Reader) == OK &&
                       sameGraphs(theGraph, readGraph),
                   "the digraph6 read iterator reads the file that has the UTF-8 name");
        d6_FreeReader(&d6Reader);
        gp_Free(&readGraph);
        emptyTestDir();

        // The general iterators
        expectTrue(gp_NewWriter(&gpWriter, theGraph, WRITE_SPARSE6) == OK &&
                       gp_InitWriterWithFileName(gpWriter, name) == OK &&
                       gp_WriteGraph(gpWriter) == OK,
                   "the general write iterator writes to the UTF-8 name");
        gp_FreeWriter(&gpWriter);
        expectTrue(nameExists(name, NAME_IS_UTF8), "the general write iterator made the file that has the UTF-8 name");
        if (namesCanBeToldApart)
            expectTrue(!nameExists(name, NAME_IN_CODE_PAGE), "the general write iterator made no file under the code page reading");
        expectTrue((readGraph = gp_New()) != NULL &&
                       gp_NewReader(&gpReader, readGraph) == OK &&
                       gp_InitReaderWithFileName(gpReader, name) == OK &&
                       gp_ReadGraph(gpReader) == OK &&
                       sameGraphs(theGraph, readGraph),
                   "the general read iterator reads the file that has the UTF-8 name");
        gp_FreeReader(&gpReader);
        gp_Free(&readGraph);
        emptyTestDir();
    }

    setUtf8FileNames(FALSE);

    free(name);
    gp_Free(&theGraph);

    return failures == failuresBefore ? OK : NOTOK;
}

/****************************************************************************
 testRenderByName()

 With the flag set, gp_DrawPlanar_RenderToFile() makes the file that has the
 UTF-8 name.
 ****************************************************************************/

static int testRenderByName(void)
{
    int failuresBefore = failures;
    graphP theGraph = makeTestGraph(5);
    char *name = nameInTestDir(UNICODE_STEM ".txt");
    char *rendition = NULL;

    gp_Message("Testing planar graph drawing render to file with a UTF-8 encoded file name.");

    setUtf8FileNames(TRUE);

    if (expectTrue(theGraph != NULL && name != NULL &&
                       gp_ExtendWith_DrawPlanar(theGraph) == OK &&
                       gp_Embed(theGraph, EMBEDFLAGS_DRAWPLANAR) == OK &&
                       gp_DrawPlanar_RenderToString(theGraph, &rendition) == OK && rendition != NULL,
                   "the drawing test can be set up"))
    {
        expectTrue(gp_DrawPlanar_RenderToFile(theGraph, name) == OK, "gp_DrawPlanar_RenderToFile() writes to the UTF-8 name");
        expectTrue(fileHasText(name, NAME_IS_UTF8, rendition), "the file that has the UTF-8 name holds the drawing");

        if (namesCanBeToldApart)
            expectTrue(!nameExists(name, NAME_IN_CODE_PAGE), "gp_DrawPlanar_RenderToFile() makes no file under the code page reading");
    }

    setUtf8FileNames(FALSE);
    emptyTestDir();

    free(rendition);
    free(name);
    gp_Free(&theGraph);

    return failures == failuresBefore ? OK : NOTOK;
}

/****************************************************************************
 failOutputByName()

 Opens an output container on a file name with the flag as given, writes to
 it, marks the output as failed, sets the flag as given for the close, and
 closes the container, which removes the failed output file.
 ****************************************************************************/

static int failOutputByName(char const *name, int utf8NamesAtOpen, int utf8NamesAtClose)
{
    strOrFileP container = NULL;
    int Result = OK;

    setUtf8FileNames(utf8NamesAtOpen);
    container = sf_NewOutputContainer(NULL, name);

    if (container == NULL || sf_fputs("partial output\n", container) < 0)
        Result = NOTOK;

    if (container != NULL)
        sf_SetOutputErrorFlag(container);

    setUtf8FileNames(utf8NamesAtClose);
    sf_Free(&container);
    setUtf8FileNames(FALSE);

    return Result;
}

/****************************************************************************
 testFailedOutputByName()

 A failed output file is removed the way it was opened, whatever the flag is
 when it is closed, and a file under the other reading of the name is left
 as it was.
 ****************************************************************************/

static int testFailedOutputByName(void)
{
    int failuresBefore = failures;
    char *name = nameInTestDir(UNICODE_STEM ".txt");
    char const *sentinelText = "keep this\n";

    gp_Message("Testing output failure with varied file name encoding configurations.");

    if (expectTrue(name != NULL, "the failed output test can be set up"))
    {
        // Opened with the flag set, closed with it cleared
        if (namesCanBeToldApart)
            expectTrue(writeTextByName(name, NAME_IN_CODE_PAGE, sentinelText) == OK, "a file under the code page reading can be made");
        expectTrue(failOutputByName(name, TRUE, FALSE) == OK, "an output to the UTF-8 name can be made to fail");
        expectTrue(!nameExists(name, NAME_IS_UTF8), "the failed output file that has the UTF-8 name is removed");
        if (namesCanBeToldApart)
            expectTrue(fileHasText(name, NAME_IN_CODE_PAGE, sentinelText), "the file under the code page reading is left as it was");
        emptyTestDir();

        // Opened and closed with the flag set
        expectTrue(failOutputByName(name, TRUE, TRUE) == OK, "an output to the UTF-8 name can be made to fail with the flag kept");
        expectTrue(!nameExists(name, NAME_IS_UTF8), "the failed output file is removed with the flag kept");
        emptyTestDir();

        if (namesCanBeToldApart)
        {
            // Opened with the flag cleared, closed with it set
            expectTrue(writeTextByName(name, NAME_IS_UTF8, sentinelText) == OK, "a file that has the UTF-8 name can be made");
            expectTrue(failOutputByName(name, FALSE, TRUE) == OK, "an output to the code page reading can be made to fail");
            expectTrue(!nameExists(name, NAME_IN_CODE_PAGE), "the failed output file under the code page reading is removed");
            expectTrue(fileHasText(name, NAME_IS_UTF8, sentinelText), "the file that has the UTF-8 name is left as it was");
            emptyTestDir();

            // Opened and closed with the flag cleared
            expectTrue(writeTextByName(name, NAME_IS_UTF8, sentinelText) == OK, "a file that has the UTF-8 name can be made again");
            expectTrue(failOutputByName(name, FALSE, FALSE) == OK, "an output can be made to fail without the flag");
            expectTrue(!nameExists(name, NAME_IN_CODE_PAGE), "the failed output file is removed without the flag");
            expectTrue(fileHasText(name, NAME_IS_UTF8, sentinelText), "the file that has the UTF-8 name is left as it was without the flag");
            emptyTestDir();
        }
    }

    free(name);

    return failures == failuresBefore ? OK : NOTOK;
}

/****************************************************************************
 testBothReadingsOfName()

 Where a file exists under each reading of a name: with the flag set, the
 graphLib reads and writes the one that has the UTF-8 name; without it, as
 before, the one under the code page reading.
 ****************************************************************************/

static int testBothReadingsOfName(void)
{
    int failuresBefore = failures;
    graphP theGraph = makeTestGraph(5);
    graphP theOtherGraph = makeTestGraph(3);
    char *text = theGraph != NULL ? graphText(theGraph, WRITE_ADJLIST) : NULL;
    char *otherText = theOtherGraph != NULL ? graphText(theOtherGraph, WRITE_ADJLIST) : NULL;
    char *name = nameInTestDir(UNICODE_STEM ".txt");

    gp_Message("Testing that graph file reading follows the library UTF-8 file name encoding mode.");

    if (expectTrue(text != NULL && otherText != NULL && name != NULL, "the test of both readings can be set up"))
    {
        expectTrue(writeTextByName(name, NAME_IS_UTF8, text) == OK &&
                       writeTextByName(name, NAME_IN_CODE_PAGE, otherText) == OK,
                   "a file can be made under each reading of the name");

        setUtf8FileNames(TRUE);
        expectTrue(fileReadsAs(name, theGraph), "with the flag, gp_Read() reads the file that has the UTF-8 name");
        setUtf8FileNames(FALSE);
        expectTrue(fileReadsAs(name, theOtherGraph), "without the flag, gp_Read() reads the file under the code page reading");

        setUtf8FileNames(TRUE);
        expectTrue(gp_Write(theOtherGraph, name, WRITE_ADJLIST) == OK, "with the flag, gp_Write() writes to the UTF-8 name");
        setUtf8FileNames(FALSE);
        expectTrue(fileHasText(name, NAME_IS_UTF8, otherText), "with the flag, the file that has the UTF-8 name is the one written");

        expectTrue(gp_Write(theGraph, name, WRITE_ADJLIST) == OK, "without the flag, gp_Write() writes as before");
        expectTrue(fileHasText(name, NAME_IN_CODE_PAGE, text), "without the flag, the file under the code page reading is the one written");
        expectTrue(fileHasText(name, NAME_IS_UTF8, otherText), "without the flag, the file that has the UTF-8 name is left as it was");
    }

    setUtf8FileNames(FALSE);
    emptyTestDir();

    free(name);
    free(text);
    free(otherText);
    gp_Free(&theGraph);
    gp_Free(&theOtherGraph);

    return failures == failuresBefore ? OK : NOTOK;
}

/****************************************************************************
 testNamesWithoutFlag()

 Without the flag, a file name goes to fopen() as it is. Where the two
 readings can be told apart, a write to a UTF-8 name makes the file under
 the code page reading, the file that has the UTF-8 name is not found, and
 a name in the code page that is not UTF-8 is written and read.
 ****************************************************************************/

static int testNamesWithoutFlag(void)
{
    int failuresBefore = failures;
    unsigned quietModeCache = gp_GetQuietMode();
    graphP theGraph = makeTestGraph(5);
    graphP readGraph = gp_New();
    char *text = theGraph != NULL ? graphText(theGraph, WRITE_ADJLIST) : NULL;
    char *name = nameInTestDir(UNICODE_STEM ".txt");
    char *codePageName = nameInTestDir("\xE9t\xE9.txt");
    char *asciiName = nameInTestDir("plain.txt");

    gp_Message("Testing graph file read/write with UTF-8 file name encoding mode is turned off.");

    setUtf8FileNames(FALSE);

    if (expectTrue(text != NULL && readGraph != NULL && name != NULL && codePageName != NULL && asciiName != NULL,
                   "the test without the flag can be set up"))
    {
        if (fopenReachesTestDir)
        {
            expectTrue(gp_Write(theGraph, asciiName, WRITE_ADJLIST) == OK && fileReadsAs(asciiName, theGraph),
                       "without the flag, a file with an ASCII name is written and read");
            emptyTestDir();
        }

        if (namesCanBeToldApart)
        {
            expectTrue(gp_Write(theGraph, name, WRITE_ADJLIST) == OK, "without the flag, gp_Write() takes a UTF-8 name");
            expectTrue(fileHasText(name, NAME_IN_CODE_PAGE, text), "without the flag, the file is made under the code page reading");
            expectTrue(!nameExists(name, NAME_IS_UTF8), "without the flag, no file that has the UTF-8 name is made");
            emptyTestDir();

            expectTrue(writeTextByName(name, NAME_IS_UTF8, text) == OK, "a file that has the UTF-8 name can be made");
            gp_SetQuietMode(QUIETMODE_ALL);
            expectTrue(gp_Read(readGraph, name) != OK, "without the flag, gp_Read() does not find the file that has the UTF-8 name");
            gp_SetQuietMode(quietModeCache);
            emptyTestDir();

            expectTrue(gp_Write(theGraph, codePageName, WRITE_ADJLIST) == OK, "without the flag, a name in the code page is written");
            expectTrue(fileHasText(codePageName, NAME_IN_CODE_PAGE, text), "without the flag, the file is made under the code page name");
            expectTrue(fileReadsAs(codePageName, theGraph), "without the flag, a name in the code page is read");
            emptyTestDir();
        }
    }

    free(name);
    free(codePageName);
    free(asciiName);
    free(text);
    gp_Free(&theGraph);
    gp_Free(&readGraph);

    return failures == failuresBefore ? OK : NOTOK;
}

#ifdef WINDOWS
/****************************************************************************
 testNamesThatAreNotUtf8()

 On Windows, with the flag set, a file name that is not valid UTF-8 cannot
 be opened: the calls fail and no file is made. On other systems, what such
 a name means is for the file system to say.
 ****************************************************************************/

static int testNamesThatAreNotUtf8(void)
{
    int failuresBefore = failures;
    unsigned quietModeCache = gp_GetQuietMode();
    // A name in code page 1252, a sequence cut short, an overlong form, and
    // a surrogate encoded on its own
    char const *badNames[] = {"\xE9t\xE9.txt", "cut\xC4.txt", "\xC0\xAF.txt", "\xED\xA0\x80.txt"};
    graphP theGraph = makeTestGraph(5);
    graphP theEmbedding = makeTestGraph(5);
    graphP readGraph = gp_New();

    gp_Message("Testing invalid UTF-8 file names when the library is in UTF-8 file name encoding mode.");

    setUtf8FileNames(TRUE);
    gp_SetQuietMode(QUIETMODE_ALL);

    if (expectTrue(theGraph != NULL && theEmbedding != NULL && readGraph != NULL &&
                       gp_ExtendWith_DrawPlanar(theEmbedding) == OK &&
                       gp_Embed(theEmbedding, EMBEDFLAGS_DRAWPLANAR) == OK,
                   "the test of names that are not UTF-8 can be set up"))
    {
        for (size_t i = 0; i < sizeof(badNames) / sizeof(badNames[0]); i++)
        {
            char *name = nameInTestDir(badNames[i]);
            G6WriteIteratorP g6Writer = NULL;
            G6ReadIteratorP g6Reader = NULL;
            int numEntries = -1;

            if (!expectTrue(name != NULL, "a name that is not UTF-8 can be set up"))
                continue;

            expectTrue(gp_Write(theGraph, name, WRITE_ADJLIST) != OK, "gp_Write() fails for a name that is not UTF-8");
            expectTrue(gp_Read(readGraph, name) != OK, "gp_Read() fails for a name that is not UTF-8");
            expectTrue(gp_DrawPlanar_RenderToFile(theEmbedding, name) != OK,
                       "gp_DrawPlanar_RenderToFile() fails for a name that is not UTF-8");
            expectTrue(g6_NewWriter(&g6Writer, theGraph) == OK && g6_InitWriterWithFileName(g6Writer, name) != OK,
                       "a write iterator fails for a name that is not UTF-8");
            g6_FreeWriter(&g6Writer);
            expectTrue(g6_NewReader(&g6Reader, readGraph) == OK && g6_InitReaderWithFileName(g6Reader, name) != OK,
                       "a read iterator fails for a name that is not UTF-8");
            g6_FreeReader(&g6Reader);

            expectTrue(visitDir(testDir, FALSE, FALSE, &numEntries) == OK && numEntries == 0,
                       "no file is made for a name that is not UTF-8");

            emptyTestDir();
            free(name);
        }
    }

    gp_SetQuietMode(quietModeCache);
    setUtf8FileNames(FALSE);

    gp_Free(&theGraph);
    gp_Free(&theEmbedding);
    gp_Free(&readGraph);

    return failures == failuresBefore ? OK : NOTOK;
}
#endif

/****************************************************************************
 testMoreNames()

 With the flag set: a character outside the Basic Multilingual Plane, a
 directory with a name that is not ASCII, a directory that does not exist,
 and the name of a standard stream, which is not a file name.
 ****************************************************************************/

static int testMoreNames(void)
{
    int failuresBefore = failures;
    unsigned quietModeCache = gp_GetQuietMode();
    graphP theGraph = makeTestGraph(5);
    // U+1F600 in UTF-8
    char *astralName = nameInTestDir("\xF0\x9F\x98\x80.txt");
    // Four Cyrillic letters in UTF-8
    char *subDirName = nameInTestDir("\xD0\xB3\xD1\x80\xD0\xB0\xD1\x84");
    char *nameInSubDir = NULL;
    char *nameInMissingDir = NULL;
    strOrFileP container = NULL;

    gp_Message("Testing more file and directory names when the library is in UTF-8 file name encoding mode.");

    setUtf8FileNames(TRUE);

    if (expectTrue(theGraph != NULL && astralName != NULL && subDirName != NULL, "the test of more names can be set up"))
    {
        expectTrue(gp_Write(theGraph, astralName, WRITE_ADJLIST) == OK &&
                       nameExists(astralName, NAME_IS_UTF8) &&
                       fileReadsAs(astralName, theGraph),
                   "a name with a character outside the Basic Multilingual Plane is written and read");
        emptyTestDir();

        nameInSubDir = (char *)malloc(strlen(subDirName) + strlen(UNICODE_STEM ".txt") + 2);
        nameInMissingDir = (char *)malloc(strlen(subDirName) + strlen("-missing") + strlen("graph.txt") + 2);

        if (expectTrue(nameInSubDir != NULL && nameInMissingDir != NULL && makeDirByName(subDirName) == OK,
                       "a directory with a name that is not ASCII can be made"))
        {
            sprintf(nameInSubDir, "%s%c%s", subDirName, FILE_DELIMITER, UNICODE_STEM ".txt");
            sprintf(nameInMissingDir, "%s-missing%c%s", subDirName, FILE_DELIMITER, "graph.txt");

            expectTrue(gp_Write(theGraph, nameInSubDir, WRITE_ADJLIST) == OK &&
                           nameExists(nameInSubDir, NAME_IS_UTF8) &&
                           fileReadsAs(nameInSubDir, theGraph),
                       "a file in a directory with a name that is not ASCII is written and read");

            gp_SetQuietMode(QUIETMODE_ALL);
            expectTrue(gp_Write(theGraph, nameInMissingDir, WRITE_ADJLIST) != OK,
                       "gp_Write() fails for a file in a directory that does not exist");
            gp_SetQuietMode(quietModeCache);
        }
        emptyTestDir();

        gp_SetQuietMode(QUIETMODE_ALL);
        expectTrue((container = sf_NewInputContainer(NULL, "stdout")) == NULL, "an input container still refuses the name stdout");
        sf_Free(&container);
        gp_SetQuietMode(quietModeCache);
    }

    setUtf8FileNames(FALSE);

    free(astralName);
    free(subDirName);
    free(nameInSubDir);
    free(nameInMissingDir);
    gp_Free(&theGraph);

    return failures == failuresBefore ? OK : NOTOK;
}

/****************************************************************************
 runFileNameTests()

 Tests the library flag LIBRARYFLAGS_UTF8_FILE_NAMES at each place where the
 graphLib opens or removes a file by a name it was given. The files are made
 in a new directory for temporary files, not among the samples.
 ****************************************************************************/

int runFileNameTests(void)
{
    int Result = OK;
    int libraryFlagsCache = gp_GetLibraryFlags();

    gp_Message("Starting file name tests");

    failures = 0;
    reportingQuietMode = gp_GetQuietMode();

    if (testLibraryFlags() != OK)
        Result = NOTOK;

    if (Result == OK && makeTestDir(&testDir) != OK)
        Result = NOTOK;

    if (Result == OK && testDir == NULL)
        gp_Message("Skipping the file name tests that make files, as no directory "
                   "for temporary files can be made.\n");

    if (Result == OK && testDir != NULL)
    {
        namesCanBeToldApart = canTellNamesApart(testDir);
        fopenReachesTestDir = fopenReachesDir(testDir);

#ifdef WINDOWS
        if (!namesCanBeToldApart)
            gp_Message("Skipping the checks that tell a UTF-8 file name from its code "
                       "page reading, as the active code page is not 1252 or the "
                       "directory for temporary files does not have an ASCII name.");
#endif

        if (testReadByName() != OK)
            Result = NOTOK;
        if (testWriteByName() != OK)
            Result = NOTOK;
        if (testIteratorsByName() != OK)
            Result = NOTOK;
        if (testRenderByName() != OK)
            Result = NOTOK;
        if (testFailedOutputByName() != OK)
            Result = NOTOK;
        if (namesCanBeToldApart && testBothReadingsOfName() != OK)
            Result = NOTOK;
        if (testNamesWithoutFlag() != OK)
            Result = NOTOK;
#ifdef WINDOWS
        if (testNamesThatAreNotUtf8() != OK)
            Result = NOTOK;
#endif
        if (testMoreNames() != OK)
            Result = NOTOK;

        if (!expectTrue(visitDir(testDir, TRUE, TRUE, NULL) == OK, "the directory of the tests can be removed"))
            Result = NOTOK;

        free(testDir);
        testDir = NULL;
    }

    gp_SetLibraryFlags(libraryFlagsCache);

    if (Result == OK)
        gp_Message("Finished file name tests.\n");
    else
        gp_ErrorMessage("An error occurred during the file name tests.\n");

    return Result;
}
