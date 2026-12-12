/*
Copyright (c) 1997-2026, John M. Boyer
All rights reserved.
See the LICENSE.TXT file for licensing information.
*/

#include "strOrFile.h"

// For _gp_OpenFile() and _gp_RemoveFile()
#include "../lowLevelUtils/apiutils.private.h"

char *_sf_DuplicateString(char const *const str);
int _sf_ShouldRemoveFailedOutputFile(strOrFileP theStrOrFile);
int _sf_RemoveFailedOutputFile(strOrFileP theStrOrFile);

char *_sf_DuplicateString(char const *const str)
{
    char *copy = NULL;
    size_t strLen = 0;

    if (str == NULL)
        return NULL;

    strLen = strlen(str) + 1;
    copy = (char *)malloc(strLen * sizeof(char));
    if (copy != NULL)
        memcpy(copy, str, strLen);

    return copy;
}

int _sf_ShouldRemoveFailedOutputFile(strOrFileP theStrOrFile)
{
    // NOTE: (#56) Used for spot-testing removal of output files upon error.
    // return FALSE;
    return (theStrOrFile != NULL &&
            theStrOrFile->containerType == OUTPUT_CONTAINER &&
            theStrOrFile->outputErrorFlag &&
            theStrOrFile->fileName != NULL &&
            strcmp(theStrOrFile->fileName, "stdout") != 0 &&
            strcmp(theStrOrFile->fileName, "stderr") != 0 &&
            theStrOrFile->pFile != NULL &&
            theStrOrFile->fileMode != NULL &&
            strcmp(theStrOrFile->fileMode, WRITETEXT) == 0)
               ? TRUE
               : FALSE;
}

int _sf_RemoveFailedOutputFile(strOrFileP theStrOrFile)
{
    if (!_sf_ShouldRemoveFailedOutputFile(theStrOrFile))
        return OK;

    return _gp_RemoveFile(theStrOrFile->fileName, theStrOrFile->openedWithWideName);
}

/********************************************************************
 sf_NewInputContainer()

 The string-or-file object supports two IO modes: reading input (ioMode ==
 READTEXT), and writing output (ioMode == WRITETEXT). The string-or-file object
 also may only contain a string (stored using a strBufP to leverage its string
 manipulation functions) XOR a FILE *.

 For the input mode, sf_NewInputContainer() should either receive a non-NULL and
 nonempty input string (which the container *does not own*, but rather copies
 into the internal strBufP) XOR a non-NULL and nonempty fileName (which may
 correspond to stdin).

 Returns the allocated string-or-file container, or NULL on error.
 ********************************************************************/

strOrFileP sf_NewInputContainer(char const *const inputStr, char const *const fileName)
{
    strOrFileP theStrOrFile;

    if (
        ((fileName != NULL) && (inputStr != NULL)) ||
        ((fileName == NULL) && (inputStr == NULL)))
        return NULL;

    theStrOrFile = (strOrFileP)calloc(1, sizeof(strOrFileStruct));
    if (theStrOrFile != NULL)
    {
        theStrOrFile->containerType = INPUT_CONTAINER;

        if (fileName != NULL)
        {
            // N.B. If the fileName indicates a stream, then input containers
            // may only contain stdin.
            if (strcmp(fileName, "stdin") == 0)
                theStrOrFile->pFile = stdin;
            else if (
                (strcmp(fileName, "stdout") == 0) ||
                (strcmp(fileName, "stderr") == 0))
            {
                sf_Free(&theStrOrFile);
                theStrOrFile = NULL;
                return NULL;
            }
            else
            {
                theStrOrFile->fileMode = READTEXT;
                theStrOrFile->fileName = _sf_DuplicateString(fileName);

                if (theStrOrFile->fileName == NULL ||
                    (theStrOrFile->pFile = _gp_OpenFile(fileName, READTEXT, &theStrOrFile->openedWithWideName)) == NULL)
                {
                    char cwd[MAXLINE + 1];
                    if (getcwd(cwd, MAXLINE) != NULL)
                        gp_ErrorMessage("Failed to open file '%s' for reading. "
                                        "Current working directory is '%s'",
                                        fileName, cwd);
                    else
                        gp_ErrorMessage("Failed to open file '%s' for reading. "
                                        "Unable to get current working directory",
                                        fileName);

                    sf_Free(&theStrOrFile);
                    theStrOrFile = NULL;
                    return NULL;
                }
            }
        }
        else
        {
            if ((theStrOrFile->theStrBuf = sb_New(0)) == NULL)
            {
                sf_Free(&theStrOrFile);
                theStrOrFile = NULL;
                return NULL;
            }
            if (
                (inputStr == NULL || (strlen(inputStr) == 0)) ||
                sb_ConcatString(theStrOrFile->theStrBuf, inputStr) != OK)
            {
                sf_Free(&theStrOrFile);
                theStrOrFile = NULL;
                return NULL;
            }
        }

        theStrOrFile->ungetBuf = sp_New(MAXLINE);
        if (theStrOrFile->ungetBuf == NULL)
        {
            sf_Free(&theStrOrFile);
            theStrOrFile = NULL;
            return NULL;
        }
    }

    return theStrOrFile;
}

/********************************************************************
 sf_NewOutputContainer()

 The string-or-file object supports two IO modes: reading input (ioMode ==
 READTEXT), and writing output (ioMode == WRITETEXT). The string-or-file object
 also may only contain a string (stored using a strBufP to leverage its string
 manipulation functions) XOR a FILE *.

 For the output mode, sf_NewOutputContainer() should receive either a non-NULL
 pointer-pointer that initially points to NULL (to which we will assign the
 output string upon freeing the container) XOR a non-NULL and nonempty fileName
 (which may correspond to stdout or stderr). If theStr is not NULL, then the
 desired output string will be constructed internally in the string-or-file
 object, which will only be returned to the caller when freeing the strOrFile
 via this pointer-pointer. Note that if the fileName is not NULL, then the
 internal
 strBufP will not be constructed.

 Returns the allocated string-or-file container, or NULL on error.
 ********************************************************************/

strOrFileP sf_NewOutputContainer(char **pOutputStr, char const *const fileName)
{
    strOrFileP theStrOrFile;

    if (
        ((fileName != NULL) && (pOutputStr != NULL)) ||
        ((fileName == NULL) && (pOutputStr == NULL)) ||
        ((pOutputStr != NULL) && ((*pOutputStr) != NULL)))
        return NULL;

    theStrOrFile = (strOrFileP)calloc(1, sizeof(strOrFileStruct));
    if (theStrOrFile != NULL)
    {
        theStrOrFile->containerType = OUTPUT_CONTAINER;

        if (fileName != NULL)
        {
            if (strcmp(fileName, "stdin") == 0)
            {
                sf_Free(&theStrOrFile);
                theStrOrFile = NULL;
                return NULL;
            }
            else if (strcmp(fileName, "stdout") == 0)
            {
                theStrOrFile->pFile = stdout;
                theStrOrFile->fileMode = WRITETEXT;
            }
            else if (strcmp(fileName, "stderr") == 0)
            {
                theStrOrFile->pFile = stderr;
                theStrOrFile->fileMode = WRITETEXT;
            }
            else
            {
                theStrOrFile->fileMode = WRITETEXT;
                theStrOrFile->fileName = _sf_DuplicateString(fileName);

                if (theStrOrFile->fileName == NULL ||
                    (theStrOrFile->pFile = _gp_OpenFile(fileName, WRITETEXT, &theStrOrFile->openedWithWideName)) == NULL)
                {
                    char cwd[MAXLINE + 1];
                    if (getcwd(cwd, MAXLINE) != NULL)
                        gp_ErrorMessage("Failed to open file '%s' for writing. "
                                        "Current working directory is '%s'",
                                        fileName, cwd);
                    else
                        gp_ErrorMessage("Failed to open file '%s' for writing. "
                                        "Unable to get current working directory",
                                        fileName);

                    sf_Free(&theStrOrFile);
                    theStrOrFile = NULL;
                    return NULL;
                }
            }
        }
        else
        {
            if ((theStrOrFile->theStrBuf = sb_New(0)) == NULL)
            {
                sf_Free(&theStrOrFile);
                theStrOrFile = NULL;
                return NULL;
            }

            theStrOrFile->pOutputStr = pOutputStr;
        }
    }

    return theStrOrFile;
}

/********************************************************************
 sf_ValidateStrOrFile()

 Ensures that theStrOrFile:
 1. Is not NULL
 2. Has ungetBuf allocated
 3. Both pFile and theStrBuf are not NULL
 4. Both pFile and theStrBuf are not both assigned (since this container
    should only contain one source).
 5. containerType is either set to INPUT_CONTAINER or OUTPUT_CONTAINER

 Returns FALSE if any of these conditions are not met, otherwise TRUE.
 ********************************************************************/

int sf_IsValidStrOrFile(strOrFileP theStrOrFile)
{
    if (theStrOrFile == NULL ||
        (theStrOrFile->pFile == NULL && theStrOrFile->theStrBuf == NULL) ||
        (theStrOrFile->pFile != NULL && theStrOrFile->theStrBuf != NULL) ||
        (theStrOrFile->containerType != INPUT_CONTAINER &&
         theStrOrFile->containerType != OUTPUT_CONTAINER))
        return FALSE;

    if (theStrOrFile->containerType == INPUT_CONTAINER)
    {
        if (
            (theStrOrFile->ungetBuf == NULL) ||
            (theStrOrFile->theStrBuf != NULL && sb_GetSize(theStrOrFile->theStrBuf) == 0))
        {
            return FALSE;
        }
    }
    else // Otherwise, due to the above validation, can only be an output container
    {
        if (theStrOrFile->ungetBuf != NULL)
        {
            return FALSE;
        }
    }

    return TRUE;
}

/********************************************************************
 sf_getc()

 If strOrFileP has a non-empty ungetBuf, pop and return the character.
 If the ungetBuf is empty, then we'll read from pFile using getc() OR
 from theStrBuf by fetching the character at theStrPos and incrementing
 theStrPos.

 A file read error sets inputErrorFlag and returns EOF. Once set, the
 flag prevents further reads, including reads from ungetBuf. Normal EOF
 does not set the flag.

 Like getc() in stdio, returns the character as an unsigned char
 converted to int, or EOF. The int return type is what keeps EOF
 distinguishable from the byte 0xFF on builds where plain char is
 unsigned, e.g. the Linux ABIs for AArch64, ARM, PowerPC and s390x,
 where (char)EOF == 255 (issue #319).
 ********************************************************************/

int sf_getc(strOrFileP theStrOrFile)
{
    int theChar = EOF;

    if (!sf_IsValidStrOrFile(theStrOrFile) ||
        theStrOrFile->containerType != INPUT_CONTAINER ||
        theStrOrFile->inputErrorFlag)
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return EOF;
    }

    if ((theStrOrFile->ungetBuf != NULL) && (sp_GetCurrentSize(theStrOrFile->ungetBuf) > 0))
    {
        int currChar = 0;
#ifndef SPEED_MACROS
        if (sp__Pop(theStrOrFile->ungetBuf, &currChar) != OK)
        {
            sf_SetInputErrorFlag(theStrOrFile);
            return EOF;
        }
#else
        // Note that this cannot underflow due to if condition above
        sp_Pop(theStrOrFile->ungetBuf, currChar);
#endif
        theChar = currChar;
    }
    else if (theStrOrFile->pFile != NULL)
    {
        theChar = getc(theStrOrFile->pFile);
        if (ferror(theStrOrFile->pFile))
        {
            sf_SetInputErrorFlag(theStrOrFile);
            return EOF;
        }
    }
    else if (theStrOrFile->theStrBuf != NULL && sb_GetUnreadCharCount(theStrOrFile->theStrBuf) > 0)
    {
        // N.B. Convert through unsigned char so that a literal 0xFF byte in
        // the string buffer does not sign-extend to EOF on signed-char platforms
        char *readString = sb_GetReadString(theStrOrFile->theStrBuf);
        if (readString == NULL)
        {
            sf_SetInputErrorFlag(theStrOrFile);
            return EOF;
        }
        theChar = (unsigned char)readString[0];
        sb_ReadSkipChar(theStrOrFile->theStrBuf);
    }

    return theChar;
}

/********************************************************************
 sf_ReadSkipChar()

 Calls sf_getc() and does nothing with the returned character
 ********************************************************************/

int sf_ReadSkipChar(strOrFileP theStrOrFile)
{
    if (!sf_IsValidStrOrFile(theStrOrFile) ||
        theStrOrFile->containerType != INPUT_CONTAINER)
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return NOTOK;
    }

    if (sf_getc(theStrOrFile) == EOF)
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return NOTOK;
    }

    return OK;
}

/********************************************************************
 sf_ReadSkipWhitespace()

 Repeatedly calls sf_getc() to find the next non-space character
 before hitting EOF
 ********************************************************************/

int sf_ReadSkipWhitespace(strOrFileP theStrOrFile)
{
    int currChar = EOF;

    if (!sf_IsValidStrOrFile(theStrOrFile) ||
        theStrOrFile->containerType != INPUT_CONTAINER)
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return NOTOK;
    }

    while ((currChar = sf_getc(theStrOrFile)) != EOF && isspace(currChar))
    {
        continue;
    }

    if (theStrOrFile->inputErrorFlag)
        return NOTOK;

    // Reaching ordinary EOF after whitespace is not an error and there is no
    // character to push back.
    if (currChar != EOF && sf_ungetc(currChar, theStrOrFile) != currChar)
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return NOTOK;
    }

    return OK;
}

/********************************************************************
 sf_ReadSingleDigit()

 Calls sf_getc() and tests whether the character read corresponds to
 a digit.

 Returns NOTOK if the character returned from sf_getc() is not a digit.
 Assigns the digit read to the int * and returns OK upon success.
 ********************************************************************/

int sf_ReadSingleDigit(int *digitToRead, strOrFileP theStrOrFile)
{
    int candidateDigit = EOF;

    if (digitToRead == NULL ||
        !sf_IsValidStrOrFile(theStrOrFile) ||
        theStrOrFile->containerType != INPUT_CONTAINER)
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return NOTOK;
    }

    candidateDigit = sf_getc(theStrOrFile);
    if (!isdigit(candidateDigit))
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return NOTOK;
    }

    // N.B. Subtract '0' = 48 to convert the digit
    // char to the corresponding int
    (*digitToRead) = candidateDigit - '0';
    return OK;
}

/********************************************************************
 sf_ReadInteger()

 Repeatedly calls sf_getc() to obtain the characters corresponding to
 an int, then parses that char* using sscanf() to extract the integer.

 Returns OK if successfully extracted the digits of and produced the
 int from theStrOrFile, or NOTOK otherwise.
 ********************************************************************/

int sf_ReadInteger(int *intToRead, strOrFileP theStrOrFile)
{
    int exitCode = OK;

    int intCandidate = 0, intCandidateIndex = 0;
    int currChar = '\0', nextChar = '\0';
    int startedReadingInt = FALSE, hasSign = FALSE, isNegative = FALSE; 
    char intCandidateStr[MAXCHARSFOR32BITINT + 1];
    memset(intCandidateStr, '\0', (MAXCHARSFOR32BITINT + 1) * sizeof(char));

    if (intToRead == NULL ||
        !sf_IsValidStrOrFile(theStrOrFile) ||
        theStrOrFile->containerType != INPUT_CONTAINER)
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return NOTOK;
    }

    do
    {
        currChar = sf_getc(theStrOrFile);
        if (currChar == EOF)
        {
            if (theStrOrFile->inputErrorFlag)
                exitCode = NOTOK;
            break;
        }

        if (currChar == '-' || currChar == '+')
        {
            if (startedReadingInt)
            {
                exitCode = NOTOK;
                break;
            }
            else
            {
                nextChar = sf_getc(theStrOrFile);
                if (nextChar == EOF)
                {
                    exitCode = NOTOK;
                    break;
                }
                if (sf_ungetc(nextChar, theStrOrFile) != nextChar)
                {
                    exitCode = NOTOK;
                    break;
                }

                if (!isdigit(nextChar))
                {
                    exitCode = NOTOK;
                    break;
                }
                else
                {
                    intCandidateStr[intCandidateIndex++] = (char)currChar;
                    hasSign = TRUE;
                    if (currChar == '-') 
                        isNegative = TRUE; 
                }
            }
        }
        else if (isdigit(currChar))
        {
            intCandidateStr[intCandidateIndex++] = (char)currChar;
            startedReadingInt = TRUE;
        }
        else
        {
            if (sf_ungetc(currChar, theStrOrFile) != currChar)
                exitCode = NOTOK;
            break;
        }

        if (
            (!hasSign && (intCandidateIndex == (MAXCHARSFOR32BITINT - 2))) ||
            (hasSign && (intCandidateIndex == (MAXCHARSFOR32BITINT - 1))))
        {
            if (sscanf(intCandidateStr, "%d", &intCandidate) != 1)
                exitCode = NOTOK;
            else
            {
                nextChar = sf_getc(theStrOrFile);
                if (nextChar == EOF)
                {
                    if (theStrOrFile->inputErrorFlag)
                        exitCode = NOTOK;
                }
                else if (isdigit(nextChar))
                {
                    // N.B. The only way we could be here is if `i` is less than the max possible
                    // length of the string representation of a signed 32-bit integer (10 for
                    // positive and 11 for negative)
                    int underflowThreshold = (INT32_MIN / 10), overflowThreshold = (INT32_MAX / 10);
                    
                    // We keep isNegative here because we need to know if the math is negative or positive
                    if (isNegative)
                    {
                        if (intCandidate < underflowThreshold)
                            exitCode = NOTOK;
                        else if (intCandidate == underflowThreshold && nextChar == '9')
                            exitCode = NOTOK;
                    }
                    else
                    {
                        if (intCandidate > overflowThreshold)
                            exitCode = NOTOK;
                        else if (intCandidate == overflowThreshold && (nextChar == '8' || nextChar == '9'))
                            exitCode = NOTOK;
                    }

                    if (exitCode == OK)
                    {
                        intCandidateStr[intCandidateIndex++] = (char)nextChar;
                    }
                }
                else if (sf_ungetc(nextChar, theStrOrFile) != nextChar)
                    exitCode = NOTOK;
            }
            break;
        }
    } while (currChar != EOF);

    if (exitCode == OK)
    {
        if (sscanf(intCandidateStr, "%d", &intCandidate) != 1)
            exitCode = NOTOK;
        else
            (*intToRead) = intCandidate;
    }

    if (exitCode != OK)
        sf_SetInputErrorFlag(theStrOrFile);

    return exitCode;
}
/********************************************************************
 sf_ReadSkipInteger()

 Calls sf_ReadInteger() and discards the result.
 ********************************************************************/

int sf_ReadSkipInteger(strOrFileP theStrOrFile)
{
    int temp = 0;

    if (sf_ReadInteger(&temp, theStrOrFile) != OK)
        return NOTOK;

    return OK;
}

/********************************************************************
 sf_ReadSkipLineRemainder()

 Calls sf_fgets() and discards the result.
 ********************************************************************/

int sf_ReadSkipLineRemainder(strOrFileP theStrOrFile)
{
    char lineRemainderToSkip[MAXLINE + 1];
    memset(lineRemainderToSkip, '\0', (MAXLINE + 1));

    if (sf_fgets(lineRemainderToSkip, MAXLINE, theStrOrFile) == NULL)
        return NOTOK;

    return OK;
}

/********************************************************************
 sf_ungetc()

 Order of parameters matches stdio ungetc().

 For both the case where the strOrFile contains a FILE * and the case
 where it contains a strBufP, we unget to the ungetBuf; this ungetBuf
 is consumed first when we sf_getc(), sf_fgets(), etc.

 Like ungetc() in stdio, on success the pushed byte is returned as
 (unsigned char)theChar converted to int. On failure, EOF is
 returned. Takes and returns int for the same reason as sf_getc():
 EOF must stay distinguishable from the byte 0xFF.
 ********************************************************************/

int sf_ungetc(int theChar, strOrFileP theStrOrFile)
{
    if (theChar == EOF ||
        !sf_IsValidStrOrFile(theStrOrFile) ||
        theStrOrFile->containerType != INPUT_CONTAINER ||
        sp_GetCurrentSize(theStrOrFile->ungetBuf) >= sp_GetCapacity(theStrOrFile->ungetBuf))
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return EOF;
    }

    // N.B. Store the byte value as an unsigned char would deliver it, so a
    // pushed-back byte reads back from sf_getc() exactly as it was read
    theChar = (unsigned char)theChar;

#ifndef SPEED_MACROS
    if (sp__Push(theStrOrFile->ungetBuf, theChar) != OK)
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return EOF;
    }
#else
    if (sp_GetCurrentSize(theStrOrFile->ungetBuf) >= sp_GetCapacity(theStrOrFile->ungetBuf))
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return EOF;
    }

    sp_Push(theStrOrFile->ungetBuf, theChar);
#endif

    return theChar;
}

/********************************************************************
 sf_ungets()

 Pushes characters of strToUnget in reverse order to the ungetBuf so
 that they can be fetched from the ungetBuf in the order of the
 original string.

 Returns OK on success and NOTOK on failure.
 ********************************************************************/

int sf_ungets(char *strToUnget, strOrFileP theStrOrFile)
{
    size_t strLen = 0;

    if (strToUnget == NULL)
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return NOTOK;
    }

    strLen = strlen(strToUnget);

    if (!sf_IsValidStrOrFile(theStrOrFile) ||
        theStrOrFile->containerType != INPUT_CONTAINER ||
        strLen > INT_MAX ||
        (int)strLen > (sp_GetCapacity(theStrOrFile->ungetBuf) - sp_GetCurrentSize(theStrOrFile->ungetBuf)))
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return NOTOK;
    }

    for (int i = ((int)strLen - 1); i >= 0; i--)
    {
        // N.B. Convert through unsigned char so a 0xFF byte does not enter the
        // unget buffer as EOF on signed-char platforms
#ifndef SPEED_MACROS
        if (sp__Push(theStrOrFile->ungetBuf, (unsigned char)strToUnget[i]) != OK)
        {
            sf_SetInputErrorFlag(theStrOrFile);
            return NOTOK;
        }
#else
        if (sp_GetCurrentSize(theStrOrFile->ungetBuf) >= sp_GetCapacity(theStrOrFile->ungetBuf))
        {
            sf_SetInputErrorFlag(theStrOrFile);
            return EOF;
        }

        sp_Push(theStrOrFile->ungetBuf, (unsigned char)strToUnget[i]);
#endif
    }

    return OK;
}

/********************************************************************
 sf_fgets()

 Order of parameters matches stdio fgets().

 First param is the string to populate, second param is the size of that
 buffer, and third param is the pointer to the string-or-file container
 from which we wish to read, up to and including \n.

 As in stdio, at most count - 1 characters are stored, followed by the
 null terminator, whether the characters come from the pushback buffer,
 from a file or from a string. Like fgets() in stdio, this function
 doesn't check that count matches the size of the buffer.

 Like fgets() in stdio, on success the pointer to the buffer is returned.
 On failure, NULL is returned. File read errors also set inputErrorFlag,
 even if characters were already obtained from ungetBuf. Normal EOF
 does not set the flag, and any ungotten characters are still returned.
 ********************************************************************/

char *sf_fgets(char *str, int count, strOrFileP theStrOrFile)
{
    int charsReadFromUngetBuf = 0;
    int countForStrOrFile = count;

    // Count must be positive, just like fgets()
    if (str == NULL || count <= 0 ||
        !sf_IsValidStrOrFile(theStrOrFile) ||
        theStrOrFile->containerType != INPUT_CONTAINER ||
        theStrOrFile->inputErrorFlag)
    {
        sf_SetInputErrorFlag(theStrOrFile);
        return NULL;
    }

    // Initialize str to an empty string
    str[0] = '\0';

    // Read characters from the unget buffer, if any
    if (theStrOrFile->ungetBuf != NULL)
    {
        int numCharsInUngetBuf = sp_GetCurrentSize(theStrOrFile->ungetBuf);
        if (numCharsInUngetBuf > 0)
        {
            int currChar = '\0';
            int encounteredNewline = FALSE;

            // As with fgets(), at most count - 1 characters are stored, so
            // that the null terminator written after the last one of them
            // stays inside a buffer of count bytes. Without this bound, a
            // pushback buffer holding at least count characters made the
            // loop below write str[count].
            int maxCharsToRead = count - 1;
            int charsToReadFromUngetBuf = (maxCharsToRead > numCharsInUngetBuf) ? numCharsInUngetBuf : maxCharsToRead;

            for (charsReadFromUngetBuf = 0; charsReadFromUngetBuf < charsToReadFromUngetBuf; charsReadFromUngetBuf++)
            {
                currChar = sf_getc(theStrOrFile);
                if (currChar == EOF)
                {
                    sf_SetInputErrorFlag(theStrOrFile);
                    return NULL;
                }
                str[charsReadFromUngetBuf] = (char)currChar;
                str[charsReadFromUngetBuf + 1] = '\0';
                // N.B. fgets() includes the \n in the string returned, and
                // no further characters shall be read
                if (currChar == '\n')
                {
                    encounteredNewline = TRUE;
                    break;
                }
            }
            // N.B. If we broke out of the loop early due to \n, do not read
            // any further characters from stream
            if (encounteredNewline)
                countForStrOrFile = 0;
            // If the required number of characters have all been read from the
            // unget buffer, then don't read any more from the stream.
            else if (maxCharsToRead <= charsReadFromUngetBuf)
                countForStrOrFile = 0;
            // We need to read more characters from the stream, in which case
            // we need a countForStrOrFile based on count, which is one greater
            // than the number of chars needed, for the null terminator.
            else
                countForStrOrFile = count - charsReadFromUngetBuf;
        }
    }

    if (countForStrOrFile > 0)
    {
        if (theStrOrFile->pFile != NULL)
        {
            char *result = fgets(str + charsReadFromUngetBuf, countForStrOrFile, theStrOrFile->pFile);
            if (ferror(theStrOrFile->pFile))
            {
                sf_SetInputErrorFlag(theStrOrFile);
                return NULL;
            }
            // If NULL returned but no ferror(), then fgets() hit EOF
            // without reading anything.
            if (result == NULL)
            {
                // We don't want to signal EOF with no reading unless we
                // also got no characters from the unget buffer.
                if (charsReadFromUngetBuf == 0)
                    return NULL;
            }
        }
        else if (theStrOrFile->theStrBuf != NULL)
        {
            char *theUnreadSubstr = sb_GetReadString(theStrOrFile->theStrBuf);
            int numUnreadChars = sb_GetUnreadCharCount(theStrOrFile->theStrBuf);
            int maxCharsToRead = countForStrOrFile - 1;
            int charsToReadFromStrBuf = (maxCharsToRead > numUnreadChars) ? numUnreadChars : maxCharsToRead;

            // If the string buffer is not at the end of "file"
            if (theUnreadSubstr != NULL && numUnreadChars > 0)
            {
                int charsReadFromStrBuf = 0;
                // As fgets() does, the reading stops after a newline, so that
                // the next call begins with the next line
                char const *newline = (char const *)memchr(theUnreadSubstr, '\n', (size_t)charsToReadFromStrBuf);

                if (newline != NULL)
                    charsToReadFromStrBuf = (int)(newline - theUnreadSubstr) + 1;

                // The str parameter is expected to have a capacity of count
                // characters, so that count-1 characters can be read, and
                // then str[count-1] can receive a null terminator.
                strncat(str, theUnreadSubstr, charsToReadFromStrBuf);
                charsReadFromStrBuf = charsToReadFromStrBuf;
                sb_SetReadPos(theStrOrFile->theStrBuf, (sb_GetReadPos(theStrOrFile->theStrBuf) + charsReadFromStrBuf));
            }

            // Else if the string buffer is at the end of the "file"
            else
            {
                // If we also did not read anything from the unget buffer,
                // then we signal EOF as fgets() would
                if (charsReadFromUngetBuf == 0)
                    return NULL;
            }
        }
    }

    return str;
}

/********************************************************************
 sf_fputs()

 Order of parameters matches stdio fputs().

 First param is the string to append, and the second param is the
 string-or-file container to which we wish to append.

 On success, returns the number of characters written.
 On failure, returns EOF.
 ********************************************************************/

int sf_fputs(char const *strToWrite, strOrFileP theStrOrFile)
{
    int outputLen = EOF;

    if (strToWrite == NULL ||
        strlen(strToWrite) > INT_MAX ||
        !sf_IsValidStrOrFile(theStrOrFile) ||
        theStrOrFile->containerType != OUTPUT_CONTAINER)
    {
        gp_ErrorMessage("Internal error.");
        sf_SetOutputErrorFlag(theStrOrFile);
        return EOF;
    }

    // N.B. fputs() will fail and return EOF if pFile doesn't correspond
    // to an output stream
    if (theStrOrFile->pFile != NULL)
        outputLen = fputs(strToWrite, theStrOrFile->pFile);
    else if (theStrOrFile->theStrBuf != NULL)
    {
        if (sb_ConcatString(theStrOrFile->theStrBuf, strToWrite) == OK)
            outputLen = (int)strlen(strToWrite);
        else
            outputLen = EOF;
    }

    if (outputLen == EOF)
        sf_SetOutputErrorFlag(theStrOrFile);

    return outputLen;
}

/********************************************************************
 sf_WriteInteger()

 Writes an integer to a string-or-file output container.

 Returns OK on success, NOTOK on failure.
 ********************************************************************/

int sf_WriteInteger(int intToWrite, strOrFileP theStrOrFile)
{
    int result = OK;

    if (!sf_IsValidStrOrFile(theStrOrFile) ||
        theStrOrFile->containerType != OUTPUT_CONTAINER)
    {
        gp_ErrorMessage("Internal error.");
        sf_SetOutputErrorFlag(theStrOrFile);
        return NOTOK;
    }

    if (theStrOrFile->pFile != NULL)
        result = fprintf(theStrOrFile->pFile, "%d", intToWrite) < 0 ? NOTOK : OK;
    else if (theStrOrFile->theStrBuf != NULL)
        result = sb_ConcatInt(theStrOrFile->theStrBuf, intToWrite);

    if (result != OK)
        sf_SetOutputErrorFlag(theStrOrFile);

    return result;
}

/********************************************************************
 sf_SetInputErrorFlag()

 Marks the container as having encountered an error while reading.
 ********************************************************************/

int sf_SetInputErrorFlag(strOrFileP theStrOrFile)
{
    if (theStrOrFile == NULL)
        return NOTOK;

    theStrOrFile->inputErrorFlag = TRUE;

    return OK;
}

/********************************************************************
 sf_SetOutputErrorFlag()

 Marks the container as having encountered an error while writing.
 Output containers use this state during sf_Free() to avoid returning partial
 strings and to remove partial ordinary output files.
 ********************************************************************/

int sf_SetOutputErrorFlag(strOrFileP theStrOrFile)
{
    if (theStrOrFile == NULL)
        return NOTOK;

    theStrOrFile->outputErrorFlag = TRUE;

    return OK;
}

/********************************************************************
 sf_closeFile()

 If the strOrFile container contains a string, degenerately returns OK.

 If the strOrFile container contains a FILE pointer:
   - if the FILE pointer is one of stdin, stdout, or stderr, calls
   fflush() on the stream and captures the errorCode
   - else, closes pFile and sets the internal pointer to NULL, then
   captures the errorCode from fclose()
 If either operation returns a nonzero error code, marks the matching input or
 output error flag and returns NOTOK; otherwise returns OK.
 ********************************************************************/

int sf_closeFile(strOrFileP theStrOrFile)
{
    int closeResult = OK;
    FILE *pFile = NULL;

    if (theStrOrFile == NULL)
        return NOTOK;

    pFile = theStrOrFile->pFile;
    if (pFile != NULL)
    {
        int errorCode = 0;

        if (pFile == stdin || pFile == stdout || pFile == stderr)
            errorCode = fflush(pFile);
        else
            errorCode = fclose(pFile);

        if (errorCode != 0)
        {
            if (theStrOrFile->containerType == INPUT_CONTAINER)
                sf_SetInputErrorFlag(theStrOrFile);
            else
                sf_SetOutputErrorFlag(theStrOrFile);
            closeResult = NOTOK;
        }

        // If the outputErrorFlag was already set on the output container, or if
        // an error was encountered when trying to fclose() the file, then the
        // output file must be removed. However, the behaviour of what happens
        // when you call remove() after fclose() fails is platform-dependent: on
        // Windows, remove() will fail and the output file will still persist,
        // whereas on POSIX systems, the file will only persist on disk until
        // any processes with open file descriptors (i.e. should only be this
        // thread) terminate.
        if (_sf_RemoveFailedOutputFile(theStrOrFile) != OK)
            closeResult = NOTOK;

        // NOTE: This indicates that we no longer own the FILE *, but we've
        // delayed to this point because the FILE * tells us whether we've
        // successfully opened the file, which is part of how we determine
        // whether or not to remove() the file in an error case.
        theStrOrFile->pFile = NULL;
    }

    sp_Free(&(theStrOrFile->ungetBuf));

    return closeResult;
}

/********************************************************************
 sf_Free()

 Receives a pointer-pointer to a string-or-file container.

 If the strOrFile contains a string which has not yet been "taken"
 using sf_takeTheStr() (i.e. we want inputStr to be freed, and in an
 error state we want to free pOutputStr), the string is freed, the
 internal pointer is set to NULL, and theStrPos is set to 0.

 If the strOrFile contains a FILE pointer, we call sf_closeFile()
 and set the internal pointer to NULL. Note that unless we are in an
 error state when sf_Free() is called, sf_closeFile should have already
 been called.

 Finally, we use the indirection operator to free the strOrFile
 container and set the pointer to NULL.
 ********************************************************************/

void sf_Free(strOrFileP *pStrOrFile)
{
    if (pStrOrFile != NULL && (*pStrOrFile) != NULL)
    {
        if ((*pStrOrFile)->theStrBuf != NULL)
        {
            // In an error state, discard the partial string instead of
            // returning it to the caller.
            if ((*pStrOrFile)->pOutputStr != NULL && !(*pStrOrFile)->outputErrorFlag)
                (*((*pStrOrFile)->pOutputStr)) = sb_TakeString((*pStrOrFile)->theStrBuf);

            (*pStrOrFile)->pOutputStr = NULL;

            sb_Free(&((*pStrOrFile)->theStrBuf));
        }

        if ((*pStrOrFile)->pFile != NULL)
            sf_closeFile((*pStrOrFile));
        (*pStrOrFile)->pFile = NULL;

        if ((*pStrOrFile)->ungetBuf != NULL)
            sp_Free(&((*pStrOrFile)->ungetBuf));
        (*pStrOrFile)->ungetBuf = NULL;

        if ((*pStrOrFile)->fileName != NULL)
        {
            free((*pStrOrFile)->fileName);
            (*pStrOrFile)->fileName = NULL;
        }

        (*pStrOrFile)->fileMode = NULL;

        free(*pStrOrFile);
        (*pStrOrFile) = NULL;
    }
}
