/*
Copyright (c) 1997-2026, John M. Boyer
All rights reserved.
See the LICENSE.TXT file for licensing information.
*/

#include "../../../planarityApp/planarity.h"

#include "../../../graphLib/io/strbuf.h"

/* Private function declarations (exported within system) */
int runStrBufTests(void);

/* Private functions */
static int _checkStrBuf(strBufP theStrBuf, char const *expectedContent, int expectedCapacity, int expectedReadPos);
static int runStrBufNullTests(void);
static int runStrBufCopyTests(void);

/****************************************************************************
 runStrBufTests()

 Tests sb_Copy() and sb_Duplicate(), which no other code calls.
 ****************************************************************************/

int runStrBufTests(void)
{
    int retVal = OK;

    gp_Message("Starting string buffer tests");

    if (runStrBufNullTests() != OK)
        retVal = NOTOK;
    else if (runStrBufCopyTests() != OK)
        retVal = NOTOK;

    if (retVal == OK)
        gp_Message("Finished string buffer tests.\n");
    else
        gp_ErrorMessage("A string buffer test has failed.\n");

    return retVal;
}

/****************************************************************************
 _checkStrBuf()

 Returns TRUE if the string buffer has the expected content, the size of that
 content, the expected capacity and the expected read position.
 ****************************************************************************/

static int _checkStrBuf(strBufP theStrBuf, char const *expectedContent, int expectedCapacity, int expectedReadPos)
{
    return theStrBuf != NULL &&
           strcmp(sb_GetFullString(theStrBuf), expectedContent) == 0 &&
           sb_GetSize(theStrBuf) == (int)strlen(expectedContent) &&
           sb_GetCapacity(theStrBuf) == expectedCapacity &&
           sb_GetReadPos(theStrBuf) == expectedReadPos;
}

/****************************************************************************
 runStrBufNullTests()

 A NULL source or destination is an error that leaves the other string buffer
 as it was.
 ****************************************************************************/

static int runStrBufNullTests(void)
{
    int retVal = OK;
    strBufP theStrBuf = sb_New(8);

    if (theStrBuf == NULL || sb_ConcatString(theStrBuf, " 12") != OK)
    {
        gp_ErrorMessage("Unable to make a string buffer.");
        retVal = NOTOK;
    }

    if (retVal == OK)
    {
        sb_ReadSkipWhitespace(theStrBuf);

        if (sb_Copy(theStrBuf, NULL) != NOTOK || sb_Copy(NULL, theStrBuf) != NOTOK || sb_Copy(NULL, NULL) != NOTOK)
        {
            gp_ErrorMessage("A string buffer was copied from or to NULL.");
            retVal = NOTOK;
        }
        else if (sb_Duplicate(NULL) != NULL)
        {
            gp_ErrorMessage("NULL was duplicated as a string buffer.");
            retVal = NOTOK;
        }
        else if (!_checkStrBuf(theStrBuf, " 12", 8, 1))
        {
            gp_ErrorMessage("A failed copy has changed a string buffer.");
            retVal = NOTOK;
        }
    }

    sb_Free(&theStrBuf);

    return retVal;
}

/****************************************************************************
 runStrBufCopyTests()

 Copies a string buffer over one that is larger and has been read further than
 the end of the copied content, then reads and extends the copy.
 ****************************************************************************/

static int runStrBufCopyTests(void)
{
    int retVal = OK;
    strBufP src = sb_New(4), dst = sb_New(32), duplicate = NULL;

    if (src == NULL || dst == NULL ||
        sb_ConcatString(src, " 7") != OK || sb_ConcatString(dst, "    0123456789 x") != OK)
    {
        gp_ErrorMessage("Unable to make the string buffers to copy.");
        retVal = NOTOK;
    }

    if (retVal == OK)
    {
        // Both string buffers have been read from, dst past the end of the content of src
        sb_ReadSkipWhitespace(src);
        sb_ReadSkipWhitespace(dst);
        sb_ReadSkipInteger(dst);

        if (sb_Copy(dst, src) != OK || !_checkStrBuf(dst, " 7", 4, 0))
        {
            gp_ErrorMessage("A copied string buffer differs from its source, or is not read from its start.");
            retVal = NOTOK;
        }
        else if (!_checkStrBuf(src, " 7", 4, 1))
        {
            gp_ErrorMessage("Copying a string buffer has changed the source.");
            retVal = NOTOK;
        }
    }

    if (retVal == OK)
    {
        sb_ReadSkipWhitespace(dst);
        sb_ReadSkipInteger(dst);

        if (sb_GetReadPos(dst) != 2 || sb_ConcatString(dst, "89") != OK ||
            !_checkStrBuf(dst, " 789", 4, 2) || !_checkStrBuf(src, " 7", 4, 1))
        {
            gp_ErrorMessage("A copied string buffer could not be read and extended.");
            retVal = NOTOK;
        }
    }

    if (retVal == OK)
    {
        duplicate = sb_Duplicate(dst);

        if (!_checkStrBuf(duplicate, " 789", 4, 0))
        {
            gp_ErrorMessage("A duplicated string buffer differs from its source, or is not read from its start.");
            retVal = NOTOK;
        }
    }

    // An empty source empties the destination
    if (retVal == OK)
    {
        sb_ClearBuf(src);

        if (sb_Copy(dst, src) != OK || !_checkStrBuf(dst, "", 4, 0))
        {
            gp_ErrorMessage("Copying an empty string buffer did not empty the destination.");
            retVal = NOTOK;
        }
    }

    sb_Free(&src);
    sb_Free(&dst);
    sb_Free(&duplicate);

    return retVal;
}
