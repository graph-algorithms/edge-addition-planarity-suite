/*
Copyright (c) 1997-2026, John M. Boyer
All rights reserved.
See the LICENSE.TXT file for licensing information.
*/

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "graphAttributes.h"
#include "graphAttributes.private.h"

// For GRAPHFLAGS_SORTEDBYDFI
#include "graphDFSUtils.h"

/* Private functions */

static int _IsAttrTarget(int attrTarget);
static int _IsAttrType(int attrType);
static int _IsSupportedAttrName(const char *attrName);
static char *_DuplicateAttrString(const char *theString);

static size_t _GetAttrValueSize(int attrType);
static void *_GetAttrValueArray(graphAttrKeyP attrKey);
static void _SetAttrValueArray(graphAttrKeyP attrKey, void *theArray);
static void _ClearAttrSlot(graphAttrKeyP attrKey, int slot);

static int _GetAttrCapacityOfTarget(graphP theGraph, int attrTarget);
static int _GetAttrSlotInGraph(graphP theGraph, int attrTarget, int index, int mode, int *pSlot);
static int _GetAttrSlot(graphAttrKeyP attrKey, int index, int mode, int *pSlot);

static void _AppendAttrKey(graphP theGraph, graphAttrKeyP attrKey);

/********************************************************************
 _IsAttrTarget(), _IsAttrType()
 Return TRUE if the parameter is one of the values defined for it.
 ********************************************************************/

static int _IsAttrTarget(int attrTarget)
{
    return attrTarget == GRAPH_ATTR_TARGET_VERTEX ||
           attrTarget == GRAPH_ATTR_TARGET_EDGE ||
           attrTarget == GRAPH_ATTR_TARGET_GRAPH;
}

static int _IsAttrType(int attrType)
{
    return attrType >= GRAPH_ATTR_TYPE_BOOLEAN && attrType <= GRAPH_ATTR_TYPE_STRING;
}

/********************************************************************
 _IsSupportedAttrName()

 A name is a string of single byte ISO 8859-1 characters, and the
 characters allowed in it are the letters, the digits, the period,
 the hyphen, the underscore and the middle dot (0xB7). The letters
 include those of 0xC0 to 0xFF, of which 0xD7 and 0xF7 are the
 multiplication and division signs and not letters. A colon is left
 out although an XML NMTOKEN allows it, because it would be taken
 for the separator of an XML namespace prefix.

 Returns TRUE for a name of one or more allowed characters.
 ********************************************************************/

static int _IsSupportedAttrName(const char *attrName)
{
    const unsigned char *p = (const unsigned char *)attrName;

    if (*p == '\0')
        return FALSE;

    for (; *p != '\0'; ++p)
    {
        unsigned char c = *p;

        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '.' || c == '-' || c == '_' || c == 0xB7 ||
            (c >= 0xC0 && c <= 0xD6) || (c >= 0xD8 && c <= 0xF6) || c >= 0xF8)
            continue;

        return FALSE;
    }

    return TRUE;
}

/********************************************************************
 _DuplicateAttrString()
 Returns a copy of theString made with malloc(), or NULL on a memory
 allocation failure.
 ********************************************************************/

static char *_DuplicateAttrString(const char *theString)
{
    size_t size = strlen(theString) + 1;
    char *theCopy = (char *)malloc(size);

    if (theCopy != NULL)
        memcpy(theCopy, theString, size);

    return theCopy;
}

/********************************************************************
 _GetAttrValueSize()
 Returns the size of one element of the array that holds the values of
 an attribute of the given type, or 0 for an invalid type.
 ********************************************************************/

static size_t _GetAttrValueSize(int attrType)
{
    switch (attrType)
    {
    case GRAPH_ATTR_TYPE_BOOLEAN:
    case GRAPH_ATTR_TYPE_INT:
        return sizeof(int);
    case GRAPH_ATTR_TYPE_LONG:
        return sizeof(long long);
    case GRAPH_ATTR_TYPE_FLOAT:
        return sizeof(float);
    case GRAPH_ATTR_TYPE_DOUBLE:
        return sizeof(double);
    case GRAPH_ATTR_TYPE_STRING:
        return sizeof(char *);
    default:
        break;
    }

    return 0;
}

/********************************************************************
 _GetAttrValueArray(), _SetAttrValueArray()
 Get and set the array of values through the member of the union that
 the type of the attribute selects.
 ********************************************************************/

static void *_GetAttrValueArray(graphAttrKeyP attrKey)
{
    switch (attrKey->attrType)
    {
    case GRAPH_ATTR_TYPE_BOOLEAN:
        return attrKey->attrValues.booleanValues;
    case GRAPH_ATTR_TYPE_INT:
        return attrKey->attrValues.intValues;
    case GRAPH_ATTR_TYPE_LONG:
        return attrKey->attrValues.longValues;
    case GRAPH_ATTR_TYPE_FLOAT:
        return attrKey->attrValues.floatValues;
    case GRAPH_ATTR_TYPE_DOUBLE:
        return attrKey->attrValues.doubleValues;
    case GRAPH_ATTR_TYPE_STRING:
        return attrKey->attrValues.stringValues;
    default:
        break;
    }

    return NULL;
}

static void _SetAttrValueArray(graphAttrKeyP attrKey, void *theArray)
{
    switch (attrKey->attrType)
    {
    case GRAPH_ATTR_TYPE_BOOLEAN:
        attrKey->attrValues.booleanValues = (int *)theArray;
        break;
    case GRAPH_ATTR_TYPE_INT:
        attrKey->attrValues.intValues = (int *)theArray;
        break;
    case GRAPH_ATTR_TYPE_LONG:
        attrKey->attrValues.longValues = (long long *)theArray;
        break;
    case GRAPH_ATTR_TYPE_FLOAT:
        attrKey->attrValues.floatValues = (float *)theArray;
        break;
    case GRAPH_ATTR_TYPE_DOUBLE:
        attrKey->attrValues.doubleValues = (double *)theArray;
        break;
    case GRAPH_ATTR_TYPE_STRING:
        attrKey->attrValues.stringValues = (char **)theArray;
        break;
    default:
        break;
    }
}

/********************************************************************
 _ClearAttrSlot()
 Restores the value at the given position to its initial state, which
 is 0, 0.0, FALSE or NULL. A string is freed. The isSet flag of the
 position is left to the caller.
 ********************************************************************/

static void _ClearAttrSlot(graphAttrKeyP attrKey, int slot)
{
    switch (attrKey->attrType)
    {
    case GRAPH_ATTR_TYPE_BOOLEAN:
        attrKey->attrValues.booleanValues[slot] = FALSE;
        break;
    case GRAPH_ATTR_TYPE_INT:
        attrKey->attrValues.intValues[slot] = 0;
        break;
    case GRAPH_ATTR_TYPE_LONG:
        attrKey->attrValues.longValues[slot] = 0;
        break;
    case GRAPH_ATTR_TYPE_FLOAT:
        attrKey->attrValues.floatValues[slot] = 0.0f;
        break;
    case GRAPH_ATTR_TYPE_DOUBLE:
        attrKey->attrValues.doubleValues[slot] = 0.0;
        break;
    case GRAPH_ATTR_TYPE_STRING:
        if (attrKey->attrValues.stringValues[slot] != NULL)
        {
            free(attrKey->attrValues.stringValues[slot]);
            attrKey->attrValues.stringValues[slot] = NULL;
        }
        break;
    default:
        break;
    }
}

/********************************************************************
 _GetAttrCapacityOfTarget()

 Returns the capacity that a key of the given target needs in the
 graph as it is: 1 for the graph, the number of vertices, or the edge
 capacity. Just after gp_New() the last two are 0, so that the arrays
 of such a key hold the default value only until
 gp_EnsureVertexCapacity() is called.
 ********************************************************************/

static int _GetAttrCapacityOfTarget(graphP theGraph, int attrTarget)
{
    if (attrTarget == GRAPH_ATTR_TARGET_VERTEX)
        return gp_UpperBoundVertices(theGraph) - 1;

    if (attrTarget == GRAPH_ATTR_TARGET_EDGE)
        return gp_UpperBoundEdgeStorage(theGraph) / 2 - 1;

    return 1;
}

/********************************************************************
 _GetAttrSlotInGraph()

 Converts an index that a caller gives for an attribute of the given
 target into the position of the value in the arrays of a key. The
 mode is a combination of the ATTRSLOT_* values below.

 Position 0, the default, is given by index 0 for every target. With
 ATTRSLOT_READ it is also given, for edges, by index 1: 0 and 1 are
 the two edge records before the first edge, and a loop over all edge
 records that starts at 0 reads the default through both. A default is
 set and cleared through index 0 only.

 Otherwise the index must be 1 for the graph, the index of a
 non-virtual vertex, or the index of an edge record below the upper
 bound of the edges, which with ATTRSLOT_EDGEINUSE must be in use. The
 index of an edge record is halved after it has been checked, because
 a value is kept per edge and not per edge record.

 While the vertices are sorted by depth first index, the index member
 of a vertex holds the position the vertex had before the sorting, and
 the value of the vertex is still at that position. With
 ATTRSLOT_OFVERTEX the index is taken as a vertex and translated to
 that position, which is what keeps gp_SortVertices() from having to
 move attribute values. Without it the index is taken as a position in
 the arrays.

 Returns OK and the position in *pSlot, or NOTOK for an index that is
 not valid. It emits no error message; the caller does.
 ********************************************************************/

#define ATTRSLOT_READ 1
#define ATTRSLOT_EDGEINUSE 2
#define ATTRSLOT_OFVERTEX 4

static int _GetAttrSlotInGraph(graphP theGraph, int attrTarget, int index, int mode, int *pSlot)
{
    int slot = index;

    if (index < 0)
        return NOTOK;

    if (attrTarget == GRAPH_ATTR_TARGET_GRAPH)
    {
        if (index > 1)
            return NOTOK;
    }
    else if (attrTarget == GRAPH_ATTR_TARGET_VERTEX)
    {
        if (index != 0)
        {
            if (index < gp_LowerBoundVertices(theGraph) || index >= gp_UpperBoundVertices(theGraph))
                return NOTOK;

            if ((mode & ATTRSLOT_OFVERTEX) && (gp_GetGraphFlags(theGraph) & GRAPHFLAGS_SORTEDBYDFI))
            {
                slot = gp_GetIndex(theGraph, index);

                if (slot < gp_LowerBoundVertices(theGraph) || slot >= gp_UpperBoundVertices(theGraph))
                    return NOTOK;
            }
        }
    }
    else if (index == 1)
    {
        if (!(mode & ATTRSLOT_READ))
            return NOTOK;

        slot = 0;
    }
    else if (index != 0)
    {
        if (index < gp_LowerBoundEdges(theGraph) || index >= gp_UpperBoundEdges(theGraph))
            return NOTOK;

        if ((mode & ATTRSLOT_EDGEINUSE) && gp_EdgeNotInUse(theGraph, index))
            return NOTOK;

        slot = index / 2;
    }

    *pSlot = slot;

    return OK;
}

/********************************************************************
 _GetAttrSlot()

 The same as _GetAttrSlotInGraph() for the graph and target of a key,
 plus the test that the position is within the arrays of the key.

 Returns OK and the position in *pSlot, or NOTOK.
 ********************************************************************/

static int _GetAttrSlot(graphAttrKeyP attrKey, int index, int mode, int *pSlot)
{
    if (attrKey->owner == NULL || attrKey->isSet == NULL || _GetAttrValueArray(attrKey) == NULL)
        return NOTOK;

    if (_GetAttrSlotInGraph(attrKey->owner, attrKey->attrTarget, index, mode, pSlot) != OK)
        return NOTOK;

    if (*pSlot > attrKey->attrArrayCapacity)
        return NOTOK;

    return OK;
}

/********************************************************************
 _AppendAttrKey()
 Makes theGraph the owner of the key and adds the key as the last one
 of the circular list of its target, so that keys are listed in the
 order in which they were created.
 ********************************************************************/

static void _AppendAttrKey(graphP theGraph, graphAttrKeyP attrKey)
{
    graphAttrKeyP head = theGraphAttrKeys(theGraph)[attrKey->attrTarget];

    attrKey->owner = theGraph;

    if (head == NULL)
    {
        attrKey->prev = attrKey->next = attrKey;
        theGraphAttrKeys(theGraph)[attrKey->attrTarget] = attrKey;
    }
    else
    {
        attrKey->prev = head->prev;
        attrKey->next = head;
        head->prev->next = attrKey;
        head->prev = attrKey;
    }
}

/********************************************************************
 gp_CreateAttrKey()

 Creates an attribute of the given type and name for the graph, for
 the vertices or for the edges of theGraph.

 The name must be new for the target; the same name can be used for
 another target. See _IsSupportedAttrName() for the allowed names.

 If attrDefault is not NULL, it gives the default value: it is the
 address of an int, long long, float or double according to the type,
 and for a string it is the string itself, a char *, which is copied.
 If attrDefault is NULL, the attribute has no default, and a getter
 returns 0, 0.0, FALSE or NULL for a value that has not been set.

 The key that is created is obtained with gp_FindAttrKey().

 Returns OK on success, NOTOK on failure.
 ********************************************************************/

int gp_CreateAttrKey(graphP theGraph, int attrTarget, const char *attrName, int attrType, const void *attrDefault)
{
    graphAttrKeyP attrKey = NULL;
    void *theArray = NULL;

    if (theGraph == NULL || !_IsAttrTarget(attrTarget) || !_IsAttrType(attrType) ||
        attrName == NULL || attrName[0] == '\0')
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    if (!_IsSupportedAttrName(attrName))
    {
        gp_ErrorMessage("Unsupported attribute name.");
        return NOTOK;
    }

    if (gp_FindAttrKey(theGraph, attrTarget, attrName, &attrKey) != OK)
    {
        gp_ErrorMessage("Internal function failed.");
        return NOTOK;
    }

    if (attrKey != NULL)
    {
        gp_ErrorMessage("Duplicate attribute.");
        return NOTOK;
    }

    if ((attrKey = (graphAttrKeyP)calloc(1, sizeof(graphAttrKeyStruct))) == NULL)
    {
        gp_ErrorMessage("Failed to allocate memory for an attribute key.");
        return NOTOK;
    }

    attrKey->owner = theGraph;
    attrKey->attrTarget = attrTarget;
    attrKey->attrType = attrType;

    if ((attrKey->attrName = _DuplicateAttrString(attrName)) == NULL)
    {
        gp_ErrorMessage("Failed to allocate memory for the name of an attribute.");
        gp_FreeAttrKey(&attrKey);
        return NOTOK;
    }

    attrKey->attrArrayCapacity = _GetAttrCapacityOfTarget(theGraph, attrTarget);

    attrKey->isSet = (int *)calloc((size_t)attrKey->attrArrayCapacity + 1, sizeof(int));
    theArray = calloc((size_t)attrKey->attrArrayCapacity + 1, _GetAttrValueSize(attrType));
    _SetAttrValueArray(attrKey, theArray);

    if (attrKey->isSet == NULL || theArray == NULL)
    {
        gp_ErrorMessage("Failed to allocate memory for the values of an attribute.");
        gp_FreeAttrKey(&attrKey);
        return NOTOK;
    }

    if (attrDefault != NULL)
    {
        switch (attrType)
        {
        case GRAPH_ATTR_TYPE_BOOLEAN:
            attrKey->attrValues.booleanValues[0] = *(const int *)attrDefault ? TRUE : FALSE;
            break;
        case GRAPH_ATTR_TYPE_INT:
            attrKey->attrValues.intValues[0] = *(const int *)attrDefault;
            break;
        case GRAPH_ATTR_TYPE_LONG:
            attrKey->attrValues.longValues[0] = *(const long long *)attrDefault;
            break;
        case GRAPH_ATTR_TYPE_FLOAT:
            attrKey->attrValues.floatValues[0] = *(const float *)attrDefault;
            break;
        case GRAPH_ATTR_TYPE_DOUBLE:
            attrKey->attrValues.doubleValues[0] = *(const double *)attrDefault;
            break;
        default:
            if ((attrKey->attrValues.stringValues[0] = _DuplicateAttrString((const char *)attrDefault)) == NULL)
            {
                gp_ErrorMessage("Failed to allocate memory for the default value of an attribute.");
                gp_FreeAttrKey(&attrKey);
                return NOTOK;
            }
            break;
        }

        attrKey->isSet[0] = TRUE;
    }

    _AppendAttrKey(theGraph, attrKey);

    return OK;
}

/********************************************************************
 gp_FreeAttrKey()

 Frees a key that is in no list: its name, its arrays, the strings it
 owns, and the key itself. Then sets the caller's pointer to NULL
 (the caller must pass the address of a graphAttrKeyP variable).

 A key that was only partly built is freed correctly, which is what
 the functions that build keys rely on when an allocation fails.
 ********************************************************************/

void gp_FreeAttrKey(graphAttrKeyP *pAttrKey)
{
    graphAttrKeyP attrKey = NULL;
    void *theArray = NULL;

    if (pAttrKey == NULL || *pAttrKey == NULL)
    {
        gp_ErrorMessage("Invalid parameters.");
        return;
    }

    attrKey = *pAttrKey;

    if (attrKey->attrName != NULL)
    {
        free(attrKey->attrName);
        attrKey->attrName = NULL;
    }

    if (attrKey->isSet != NULL)
    {
        free(attrKey->isSet);
        attrKey->isSet = NULL;
    }

    if ((theArray = _GetAttrValueArray(attrKey)) != NULL)
    {
        if (attrKey->attrType == GRAPH_ATTR_TYPE_STRING)
        {
            for (int slot = 0; slot <= attrKey->attrArrayCapacity; ++slot)
                _ClearAttrSlot(attrKey, slot);
        }

        free(theArray);
        _SetAttrValueArray(attrKey, NULL);
    }

    free(attrKey);
    *pAttrKey = NULL;
}

/********************************************************************
 gp_DeleteAttrKey()

 Deletes the attribute of the given target and name from theGraph,
 with all of its values. The key of the attribute ceases to be valid.

 Returns OK on success, NOTOK on failure, including when theGraph has
 no such attribute.
 ********************************************************************/

int gp_DeleteAttrKey(graphP theGraph, int attrTarget, const char *attrName)
{
    graphAttrKeyP attrKey = NULL;

    if (theGraph == NULL || !_IsAttrTarget(attrTarget) || attrName == NULL)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    if (gp_FindAttrKey(theGraph, attrTarget, attrName, &attrKey) != OK)
    {
        gp_ErrorMessage("Internal function failed.");
        return NOTOK;
    }

    if (attrKey == NULL)
    {
        gp_ErrorMessage("Attribute not found.");
        return NOTOK;
    }

    // Remove the key from the circular list of its target. The head of
    // the list goes back to NULL when the key is the only one in it.
    if (attrKey->next == attrKey)
        theGraphAttrKeys(theGraph)[attrTarget] = NULL;
    else
    {
        attrKey->prev->next = attrKey->next;
        attrKey->next->prev = attrKey->prev;

        if (theGraphAttrKeys(theGraph)[attrTarget] == attrKey)
            theGraphAttrKeys(theGraph)[attrTarget] = attrKey->next;
    }

    gp_FreeAttrKey(&attrKey);

    return OK;
}

/********************************************************************
 gp_DeleteAllAttrKeys()

 Deletes all attributes of theGraph. This is also done when the graph
 is freed, and when gp_EnsureVertexCapacity() fails and returns the
 graph to the state it had after gp_New().

 Returns OK on success, NOTOK on failure.
 ********************************************************************/

int gp_DeleteAllAttrKeys(graphP theGraph)
{
    if (theGraph == NULL)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    for (int attrTarget = GRAPH_ATTR_TARGET_VERTEX; attrTarget <= GRAPH_ATTR_TARGET_GRAPH; ++attrTarget)
    {
        while (theGraphAttrKeys(theGraph)[attrTarget] != NULL)
        {
            // The name is that of the first key of the list, so the key
            // that is found and deleted is that first key
            if (gp_DeleteAttrKey(theGraph, attrTarget, theGraphAttrKeys(theGraph)[attrTarget]->attrName) != OK)
            {
                gp_ErrorMessage("Internal function failed.");
                return NOTOK;
            }
        }
    }

    return OK;
}

/********************************************************************
 gp_EnsureCapacityOfAttrKeys()

 Calls gp_EnsureCapacityOfAttrKey() for every key of the given target.

 Returns OK on success, including when the target has no keys, NOTOK
 on failure. After a failure the keys before the one that failed have
 the required capacity, and the others have the capacity they had.
 ********************************************************************/

int gp_EnsureCapacityOfAttrKeys(graphP theGraph, int attrTarget, int requiredCapacity, int clearValues)
{
    graphAttrKeyP head = NULL, attrKey = NULL;

    if (theGraph == NULL || !_IsAttrTarget(attrTarget) || requiredCapacity < 0 || requiredCapacity == INT_MAX)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    if ((head = theGraphAttrKeys(theGraph)[attrTarget]) == NULL)
        return OK;

    attrKey = head;
    do
    {
        if (gp_EnsureCapacityOfAttrKey(theGraph, attrKey, requiredCapacity, clearValues) != OK)
        {
            gp_ErrorMessage("Failed to ensure the capacity of an attribute.");
            return NOTOK;
        }

        attrKey = attrKey->next;
    } while (attrKey != head);

    return OK;
}

/********************************************************************
 gp_EnsureCapacityOfAttrKey()

 Ensures that the key can hold values at positions 1 to
 requiredCapacity, and, if clearValues is set, restores all values at
 positions 1 and up to the state of not having been set. The default
 value, at position 0, is kept in either case, and a default string
 stays the same string.

 If the arrays must grow, both new arrays are allocated before the key
 is changed in any way, so that on a memory allocation failure the key
 and its values are as they were.

 Returns OK on success, NOTOK on failure.
 ********************************************************************/

int gp_EnsureCapacityOfAttrKey(graphP theGraph, graphAttrKeyP attrKey, int requiredCapacity, int clearValues)
{
    int *newIsSet = NULL;
    void *newArray = NULL, *oldArray = NULL;
    size_t valueSize = 0, numSlots = 0;

    // A capacity of INT_MAX is refused because the arrays hold one more
    // element than the capacity, for the default
    if (theGraph == NULL || attrKey == NULL || attrKey->owner != theGraph ||
        requiredCapacity < 0 || requiredCapacity == INT_MAX ||
        attrKey->isSet == NULL || (oldArray = _GetAttrValueArray(attrKey)) == NULL)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    if (attrKey->attrArrayCapacity < requiredCapacity)
    {
        valueSize = _GetAttrValueSize(attrKey->attrType);

        newIsSet = (int *)calloc((size_t)requiredCapacity + 1, sizeof(int));
        newArray = calloc((size_t)requiredCapacity + 1, valueSize);

        if (newIsSet == NULL || newArray == NULL)
        {
            if (newIsSet != NULL)
                free(newIsSet);
            if (newArray != NULL)
                free(newArray);

            gp_ErrorMessage("Failed to allocate memory for the values of an attribute.");
            return NOTOK;
        }
    }

    // The values at positions 1 and up are cleared, which also frees the
    // strings that are not carried over to new arrays
    if (clearValues)
    {
        for (int slot = 1; slot <= attrKey->attrArrayCapacity; ++slot)
        {
            _ClearAttrSlot(attrKey, slot);
            attrKey->isSet[slot] = FALSE;
        }
    }

    if (newArray == NULL)
        return OK;

    // The default value and the other values, which are as they were or have
    // just been cleared, move to the new arrays. For strings this moves the
    // pointers, so that the new array becomes the owner of the strings.
    numSlots = (size_t)attrKey->attrArrayCapacity + 1;

    memcpy(newIsSet, attrKey->isSet, numSlots * sizeof(int));
    memcpy(newArray, oldArray, numSlots * valueSize);

    free(attrKey->isSet);
    free(oldArray);

    attrKey->isSet = newIsSet;
    _SetAttrValueArray(attrKey, newArray);
    attrKey->attrArrayCapacity = requiredCapacity;

    return OK;
}

/********************************************************************
 gp_DuplicateAllAttrKeys()

 Replaces the attributes of dstGraph with copies of the attributes of
 srcGraph: the keys in the same order, the defaults and the values.
 The keys of dstGraph cease to be valid. This is what gp_CopyGraph()
 does for attributes.

 The copies get the capacity that dstGraph needs, which for edges can
 be more than the source has, because gp_CopyGraph() does not reduce
 the edge capacity of its destination.

 If dstGraph is srcGraph, nothing is done.

 Returns OK on success, NOTOK on failure, after which dstGraph has no
 attributes.
 ********************************************************************/

int gp_DuplicateAllAttrKeys(graphP dstGraph, graphP srcGraph)
{
    if (dstGraph == NULL || srcGraph == NULL)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    if (dstGraph == srcGraph)
        return OK;

    if (gp_DeleteAllAttrKeys(dstGraph) != OK)
    {
        gp_ErrorMessage("Internal function failed.");
        return NOTOK;
    }

    for (int attrTarget = GRAPH_ATTR_TARGET_VERTEX; attrTarget <= GRAPH_ATTR_TARGET_GRAPH; ++attrTarget)
    {
        graphAttrKeyP head = theGraphAttrKeys(srcGraph)[attrTarget], attrKey = head;

        if (head == NULL)
            continue;

        do
        {
            graphAttrKeyP newAttrKey = NULL;

            if (gp_DuplicateAttrKey(attrKey, &newAttrKey) != OK)
            {
                gp_ErrorMessage("Failed to duplicate an attribute.");
                gp_DeleteAllAttrKeys(dstGraph);
                return NOTOK;
            }

            _AppendAttrKey(dstGraph, newAttrKey);

            if (gp_EnsureCapacityOfAttrKey(dstGraph, newAttrKey, _GetAttrCapacityOfTarget(dstGraph, attrTarget), FALSE) != OK)
            {
                gp_ErrorMessage("Failed to ensure the capacity of an attribute.");
                gp_DeleteAllAttrKeys(dstGraph);
                return NOTOK;
            }

            attrKey = attrKey->next;
        } while (attrKey != head);
    }

    return OK;
}

/********************************************************************
 gp_DuplicateAttrKey()

 Makes a copy of a key with its name, its default and its values, the
 strings included. The copy is in no graph and no list: its owner,
 prev and next are NULL, and the caller either gives it to a graph or
 frees it with gp_FreeAttrKey().

 Returns OK and the copy in *pNewAttrKey, or NOTOK on failure, in
 which case *pNewAttrKey is NULL.
 ********************************************************************/

int gp_DuplicateAttrKey(graphAttrKeyP attrKey, graphAttrKeyP *pNewAttrKey)
{
    graphAttrKeyP newAttrKey = NULL;
    void *oldArray = NULL, *newArray = NULL;
    size_t numSlots = 0, valueSize = 0;

    if (pNewAttrKey != NULL)
        *pNewAttrKey = NULL;

    if (attrKey == NULL || pNewAttrKey == NULL || attrKey->attrName == NULL || attrKey->isSet == NULL ||
        (oldArray = _GetAttrValueArray(attrKey)) == NULL)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    if ((newAttrKey = (graphAttrKeyP)calloc(1, sizeof(graphAttrKeyStruct))) == NULL)
    {
        gp_ErrorMessage("Failed to allocate memory for an attribute key.");
        return NOTOK;
    }

    newAttrKey->attrTarget = attrKey->attrTarget;
    newAttrKey->attrType = attrKey->attrType;
    newAttrKey->attrArrayCapacity = attrKey->attrArrayCapacity;

    numSlots = (size_t)attrKey->attrArrayCapacity + 1;
    valueSize = _GetAttrValueSize(attrKey->attrType);

    newAttrKey->attrName = _DuplicateAttrString(attrKey->attrName);
    newAttrKey->isSet = (int *)calloc(numSlots, sizeof(int));
    newArray = calloc(numSlots, valueSize);
    _SetAttrValueArray(newAttrKey, newArray);

    if (newAttrKey->attrName == NULL || newAttrKey->isSet == NULL || newArray == NULL)
    {
        gp_ErrorMessage("Failed to allocate memory for the copy of an attribute.");
        gp_FreeAttrKey(&newAttrKey);
        return NOTOK;
    }

    memcpy(newAttrKey->isSet, attrKey->isSet, numSlots * sizeof(int));

    if (attrKey->attrType != GRAPH_ATTR_TYPE_STRING)
        memcpy(newArray, oldArray, numSlots * valueSize);
    else
    {
        for (size_t slot = 0; slot < numSlots; ++slot)
        {
            char *theString = attrKey->attrValues.stringValues[slot];

            if (theString != NULL &&
                (newAttrKey->attrValues.stringValues[slot] = _DuplicateAttrString(theString)) == NULL)
            {
                gp_ErrorMessage("Failed to allocate memory for the copy of an attribute.");
                gp_FreeAttrKey(&newAttrKey);
                return NOTOK;
            }
        }
    }

    *pNewAttrKey = newAttrKey;

    return OK;
}

/********************************************************************
 gp_GetAttrType()
 Gives the type of the attribute of a key, one of the
 GRAPH_ATTR_TYPE_* values, which tells the C type to use with the
 functions that get and set values.

 Returns OK on success, NOTOK on failure.
 ********************************************************************/

int gp_GetAttrType(graphAttrKeyP attrKey, int *pAttrType)
{
    if (attrKey == NULL || pAttrType == NULL)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    *pAttrType = attrKey->attrType;

    return OK;
}

/********************************************************************
 gp_FindAttrKey()

 Finds the attribute of the given target and name in theGraph.

 An algorithm is expected to find a key once and then get and set many
 values through it, so the keys of a target are simply searched in the
 order in which they were created.

 Returns OK and the key in *pKey, or OK and NULL in *pKey if theGraph
 has no such attribute, which is not an error. Returns NOTOK for
 invalid parameters.
 ********************************************************************/

int gp_FindAttrKey(graphP theGraph, int attrTarget, const char *attrName, graphAttrKeyP *pKey)
{
    graphAttrKeyP head = NULL, attrKey = NULL;

    if (pKey != NULL)
        *pKey = NULL;

    if (theGraph == NULL || !_IsAttrTarget(attrTarget) || attrName == NULL || pKey == NULL)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    if ((head = theGraphAttrKeys(theGraph)[attrTarget]) == NULL)
        return OK;

    attrKey = head;
    do
    {
        if (strcmp(attrKey->attrName, attrName) == 0)
        {
            *pKey = attrKey;
            break;
        }

        attrKey = attrKey->next;
    } while (attrKey != head);

    return OK;
}

/********************************************************************
 gp_GetAttrValue()

 Gets the value of the attribute for the graph, a vertex or an edge,
 or its default; see graphAttributes.h for the index and pValue
 parameters. If the value has not been set, the default is given, and
 if the attribute has no default either, the result is 0, 0.0, FALSE
 or NULL.

 Returns OK on success, NOTOK on failure.
 ********************************************************************/

int gp_GetAttrValue(graphAttrKeyP attrKey, int index, void *pValue)
{
    int slot = 0;

    if (attrKey == NULL || pValue == NULL ||
        _GetAttrSlot(attrKey, index, ATTRSLOT_READ | ATTRSLOT_EDGEINUSE | ATTRSLOT_OFVERTEX, &slot) != OK)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    if (!attrKey->isSet[slot])
        slot = 0;

    switch (attrKey->attrType)
    {
    case GRAPH_ATTR_TYPE_BOOLEAN:
        *(int *)pValue = attrKey->attrValues.booleanValues[slot];
        break;
    case GRAPH_ATTR_TYPE_INT:
        *(int *)pValue = attrKey->attrValues.intValues[slot];
        break;
    case GRAPH_ATTR_TYPE_LONG:
        *(long long *)pValue = attrKey->attrValues.longValues[slot];
        break;
    case GRAPH_ATTR_TYPE_FLOAT:
        *(float *)pValue = attrKey->attrValues.floatValues[slot];
        break;
    case GRAPH_ATTR_TYPE_DOUBLE:
        *(double *)pValue = attrKey->attrValues.doubleValues[slot];
        break;
    default:
        *(char **)pValue = attrKey->attrValues.stringValues[slot];
        break;
    }

    return OK;
}

/********************************************************************
 gp_SetAttrValue()

 Sets the value of the attribute for the graph, a vertex or an edge,
 or its default; see graphAttributes.h for the index and pValue
 parameters. A boolean is stored as TRUE for any value other than 0.

 A string is copied, and the copy is made before the string that the
 value held is freed, so the string that gp_GetAttrValue() gave for
 this value may be passed. A string value can be set to NULL. If the
 copy cannot be allocated, the value is as it was.

 Returns OK on success, NOTOK on failure.
 ********************************************************************/

int gp_SetAttrValue(graphAttrKeyP attrKey, int index, void *pValue)
{
    int slot = 0;

    if (attrKey == NULL || pValue == NULL ||
        _GetAttrSlot(attrKey, index, ATTRSLOT_EDGEINUSE | ATTRSLOT_OFVERTEX, &slot) != OK)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    switch (attrKey->attrType)
    {
    case GRAPH_ATTR_TYPE_BOOLEAN:
        attrKey->attrValues.booleanValues[slot] = *(int *)pValue ? TRUE : FALSE;
        break;
    case GRAPH_ATTR_TYPE_INT:
        attrKey->attrValues.intValues[slot] = *(int *)pValue;
        break;
    case GRAPH_ATTR_TYPE_LONG:
        attrKey->attrValues.longValues[slot] = *(long long *)pValue;
        break;
    case GRAPH_ATTR_TYPE_FLOAT:
        attrKey->attrValues.floatValues[slot] = *(float *)pValue;
        break;
    case GRAPH_ATTR_TYPE_DOUBLE:
        attrKey->attrValues.doubleValues[slot] = *(double *)pValue;
        break;
    default:
    {
        char *newString = *(char **)pValue;

        if (newString != NULL && (newString = _DuplicateAttrString(newString)) == NULL)
        {
            gp_ErrorMessage("Failed to allocate memory for the string value of an attribute.");
            return NOTOK;
        }

        if (attrKey->attrValues.stringValues[slot] != NULL)
            free(attrKey->attrValues.stringValues[slot]);

        attrKey->attrValues.stringValues[slot] = newString;
        break;
    }
    }

    attrKey->isSet[slot] = TRUE;

    return OK;
}

/********************************************************************
 gp_GetDefaultAttrValue(), gp_SetDefaultAttrValue()
 Get and set the default value of the attribute, which is the same as
 getting and setting with an index of 0.

 Return OK on success, NOTOK on failure.
 ********************************************************************/

int gp_GetDefaultAttrValue(graphAttrKeyP attrKey, void *pValue)
{
    return gp_GetAttrValue(attrKey, 0, pValue);
}

int gp_SetDefaultAttrValue(graphAttrKeyP attrKey, void *pValue)
{
    return gp_SetAttrValue(attrKey, 0, pValue);
}

/********************************************************************
 gp_ClearAttrValue()

 Returns the value of the attribute for the graph, a vertex or an
 edge, or its default, to the state of not having been set; see
 graphAttributes.h for the index parameter. A string is freed. A
 getter then gives the default for a value, and 0, 0.0, FALSE or NULL
 for a cleared default.

 Returns OK on success, NOTOK on failure.
 ********************************************************************/

int gp_ClearAttrValue(graphAttrKeyP attrKey, int index)
{
    int slot = 0;

    if (attrKey == NULL || _GetAttrSlot(attrKey, index, ATTRSLOT_EDGEINUSE | ATTRSLOT_OFVERTEX, &slot) != OK)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    _ClearAttrSlot(attrKey, slot);
    attrKey->isSet[slot] = FALSE;

    return OK;
}

/********************************************************************
 gp_ClearDefaultAttrValue()
 Clears the default value of the attribute, which is the same as
 gp_ClearAttrValue() with an index of 0.

 Returns OK on success, NOTOK on failure.
 ********************************************************************/

int gp_ClearDefaultAttrValue(graphAttrKeyP attrKey)
{
    return gp_ClearAttrValue(attrKey, 0);
}

/********************************************************************
 gp_ClearAllAttrValues()

 Clears the value that every attribute of the given target has for
 one vertex or one edge, or for the graph. The index is 1 for the
 graph, a vertex index, or the index of either edge record of an edge
 in use; the defaults cannot be cleared with this function.

 _DeleteEdge() calls it so that the values of a deleted edge do not
 pass to the edge that later takes its place in the edge array.

 Returns OK on success, including when the target has no attributes,
 NOTOK on failure.
 ********************************************************************/

int gp_ClearAllAttrValues(graphP theGraph, int attrTarget, int index)
{
    graphAttrKeyP head = NULL, attrKey = NULL;
    int slot = 0;

    if (theGraph == NULL || !_IsAttrTarget(attrTarget) ||
        _GetAttrSlotInGraph(theGraph, attrTarget, index, ATTRSLOT_EDGEINUSE | ATTRSLOT_OFVERTEX, &slot) != OK || slot == 0)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    if ((head = theGraphAttrKeys(theGraph)[attrTarget]) == NULL)
        return OK;

    attrKey = head;
    do
    {
        if (gp_ClearAttrValue(attrKey, index) != OK)
        {
            gp_ErrorMessage("Failed to clear the value of an attribute.");
            return NOTOK;
        }

        attrKey = attrKey->next;
    } while (attrKey != head);

    return OK;
}

/********************************************************************
 gp_SwapAttrValues()

 Exchanges the values at two positions of the arrays of the key,
 together with whether each has been set. For strings the pointers are
 exchanged. Neither index may be 0. For vertices the indexes are
 positions in the arrays, between 1 and the number of vertices, and
 they are not translated in a graph that is sorted by depth first
 index, as this function is what would move values if they were to
 follow the vertex records. For edges the indexes are edge records,
 which need only be below the upper bound of the edges and not in use:
 when the edge storage is compacted, the values of the last edge are
 exchanged into the hole that the edge is about to be moved to.

 Returns OK on success, NOTOK on failure.
 ********************************************************************/

int gp_SwapAttrValues(graphAttrKeyP attrKey, int indexA, int indexB)
{
    int slotA = 0, slotB = 0, tempIsSet = 0;

    if (attrKey == NULL ||
        _GetAttrSlot(attrKey, indexA, 0, &slotA) != OK || slotA == 0 ||
        _GetAttrSlot(attrKey, indexB, 0, &slotB) != OK || slotB == 0)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    if (slotA == slotB)
        return OK;

    tempIsSet = attrKey->isSet[slotA];
    attrKey->isSet[slotA] = attrKey->isSet[slotB];
    attrKey->isSet[slotB] = tempIsSet;

    switch (attrKey->attrType)
    {
    case GRAPH_ATTR_TYPE_BOOLEAN:
    case GRAPH_ATTR_TYPE_INT:
    {
        int *values = (int *)_GetAttrValueArray(attrKey), temp = values[slotA];

        values[slotA] = values[slotB];
        values[slotB] = temp;
        break;
    }
    case GRAPH_ATTR_TYPE_LONG:
    {
        long long *values = attrKey->attrValues.longValues, temp = values[slotA];

        values[slotA] = values[slotB];
        values[slotB] = temp;
        break;
    }
    case GRAPH_ATTR_TYPE_FLOAT:
    {
        float *values = attrKey->attrValues.floatValues, temp = values[slotA];

        values[slotA] = values[slotB];
        values[slotB] = temp;
        break;
    }
    case GRAPH_ATTR_TYPE_DOUBLE:
    {
        double *values = attrKey->attrValues.doubleValues, temp = values[slotA];

        values[slotA] = values[slotB];
        values[slotB] = temp;
        break;
    }
    default:
    {
        char **values = attrKey->attrValues.stringValues, *temp = values[slotA];

        values[slotA] = values[slotB];
        values[slotB] = temp;
        break;
    }
    }

    return OK;
}

/********************************************************************
 gp_SwapAllAttrValues()

 Calls gp_SwapAttrValues() for every attribute of the given target.
 The two indexes must be of two different vertices or two different
 edges, so the function refuses the two edge records of one edge, and
 it refuses the graph target, which has one value only.

 _CompactEdgeStorage() calls it for edges. It is not called for
 vertices when they are sorted: the functions that get, set and clear
 a value translate the vertex index instead, so that attributes cost
 the planarity algorithms nothing when vertices are sorted.

 Returns OK on success, including when the target has no attributes,
 NOTOK on failure.
 ********************************************************************/

int gp_SwapAllAttrValues(graphP theGraph, int attrTarget, int indexA, int indexB)
{
    graphAttrKeyP head = NULL, attrKey = NULL;
    int slotA = 0, slotB = 0;

    if (theGraph == NULL || !_IsAttrTarget(attrTarget) ||
        _GetAttrSlotInGraph(theGraph, attrTarget, indexA, 0, &slotA) != OK || slotA == 0 ||
        _GetAttrSlotInGraph(theGraph, attrTarget, indexB, 0, &slotB) != OK || slotB == 0 ||
        slotA == slotB)
    {
        gp_ErrorMessage("Invalid parameters.");
        return NOTOK;
    }

    if ((head = theGraphAttrKeys(theGraph)[attrTarget]) == NULL)
        return OK;

    attrKey = head;
    do
    {
        if (gp_SwapAttrValues(attrKey, indexA, indexB) != OK)
        {
            gp_ErrorMessage("Failed to exchange the values of an attribute.");
            return NOTOK;
        }

        attrKey = attrKey->next;
    } while (attrKey != head);

    return OK;
}
