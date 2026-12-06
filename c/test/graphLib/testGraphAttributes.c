/*
Copyright (c) 1997-2026, John M. Boyer
All rights reserved.
See the LICENSE.TXT file for licensing information.
*/

#include <float.h>
#include <limits.h>

#include "../../planarityApp/planarity.h"

// Several tests check the data members of an attribute key directly, and
// the package private functions are tested as well
#include "../../graphLib/graphAttributes.private.h"

/* Imported functions */
/* Library-private function called directly by the compaction tests */
extern int _CompactEdgeStorage(graphP theGraph);

/* Private function declarations (exported within system) */
int runGraphAttributesTests(void);

/* Private functions */
static graphP _ReadPetersen(void);
static int _CreateAndFindAttrKey(graphP theGraph, int attrTarget, const char *attrName, int attrType, const void *attrDefault, graphAttrKeyP *pKey);
static int _IsAttrNotFound(graphP theGraph, int attrTarget, const char *attrName);
static int _SetLabel(graphAttrKeyP attrKey, int index, const char *prefix, int number);
static int _HasLabel(graphAttrKeyP attrKey, int index, const char *prefix, int number);
static int _IsLabel(const char *theString, const char *prefix, int number);
static int _LabelAllEdges(graphP theGraph, graphAttrKeyP attrKey);
static void *_GetExtremeValue(int attrType, int which);
static int _GetValueOrDefault(graphAttrKeyP attrKey, int index, void *pValue);
static int _HasExtremeValue(graphAttrKeyP attrKey, int index, int which);
static const char *_GetRawAttrValues(graphAttrKeyP attrKey, size_t *pValueSize);

static int runEdgeAttributesTest(void);
static int runVertexAttributesTest(void);
static int runGraphAttributesTest(void);
static int runStringAttributesTest(void);
static int runAllAttributeTypesTest(void);
static int runAllAttributeTypesOfVerticesTest(void);
static int runDuplicateAndCopyAttributesTest(void);
static int runEdgeCapacityIncreaseTest(void);
static int runVertexCapacityIncreaseTest(void);
static int runEdgeDeletionAndCompactionTest(void);
static int runVertexSortingTest(void);
static int runResetGraphStorageTest(void);
static int runAttributeRefusalTests(void);

static int runAttributeKeyListTest(void);
static int runUnsetAndExplicitValuesTest(void);
static int runStringOwnershipTest(void);
static int runCopyIntoLargerGraphTest(void);
static int runEdgeHoleReuseTest(void);
static int runLoopEdgeCompactionTest(void);
static int runDirectedDFSOfSortedGraphTest(void);
static int runCapacityBeforeVertexCapacityTest(void);

// The longest label a test makes is "Vertex " and a vertex number
#define LABELSIZE 32

// Makes the first failed check of a test report itself, and the checks
// after it be skipped, so that a test body reads as its list of steps
#define _CHECK(condition, message)    \
    if (Result == OK && !(condition)) \
    {                                 \
        gp_ErrorMessage(message);     \
        Result = NOTOK;               \
    }

// The same for the refusal tests, which run in quiet mode: the message of
// the first failed check is kept until messages can be seen again
#define _CHECK_QUIETLY(condition, message) \
    if (failure == NULL && !(condition))   \
        failure = message;

/****************************************************************************
 runGraphAttributesTests()
 ****************************************************************************/

int runGraphAttributesTests(void)
{
    int retVal = OK;

    gp_Message("Starting Graph Attributes Tests");

    // The tests that the specification of the attributes names
    if (runEdgeAttributesTest() != OK ||
        runVertexAttributesTest() != OK ||
        runGraphAttributesTest() != OK ||
        runStringAttributesTest() != OK ||
        runAllAttributeTypesTest() != OK ||
        runAllAttributeTypesOfVerticesTest() != OK ||
        runDuplicateAndCopyAttributesTest() != OK ||
        runEdgeCapacityIncreaseTest() != OK ||
        runVertexCapacityIncreaseTest() != OK ||
        runEdgeDeletionAndCompactionTest() != OK ||
        runVertexSortingTest() != OK ||
        runResetGraphStorageTest() != OK ||
        runAttributeRefusalTests() != OK)
        retVal = NOTOK;

    // Further tests of cases that the tests above do not reach
    else if (runAttributeKeyListTest() != OK ||
             runUnsetAndExplicitValuesTest() != OK ||
             runStringOwnershipTest() != OK ||
             runCopyIntoLargerGraphTest() != OK ||
             runEdgeHoleReuseTest() != OK ||
             runLoopEdgeCompactionTest() != OK ||
             runDirectedDFSOfSortedGraphTest() != OK ||
             runCapacityBeforeVertexCapacityTest() != OK)
        retVal = NOTOK;

    if (retVal == OK)
        gp_Message("Finished Graph Attributes Tests.\n");
    else
        gp_ErrorMessage("A test of graph attributes has failed.\n");

    return retVal;
}

/****************************************************************************
 Helpers
 ****************************************************************************/

// Returns a new graph that holds the Petersen graph, or NULL on failure
static graphP _ReadPetersen(void)
{
    graphP theGraph = gp_New();

    if (theGraph == NULL || gp_Read(theGraph, "Petersen.txt") != OK)
    {
        gp_ErrorMessage("Unable to read Petersen.txt.");
        gp_Free(&theGraph);
    }

    return theGraph;
}

// Creates an attribute and finds its key. Returns OK only if both succeed.
static int _CreateAndFindAttrKey(graphP theGraph, int attrTarget, const char *attrName, int attrType, const void *attrDefault, graphAttrKeyP *pKey)
{
    if (gp_CreateAttrKey(theGraph, attrTarget, attrName, attrType, attrDefault) != OK ||
        gp_FindAttrKey(theGraph, attrTarget, attrName, pKey) != OK || *pKey == NULL)
        return NOTOK;

    return OK;
}

// Returns TRUE if the search for the attribute succeeds and finds no key
static int _IsAttrNotFound(graphP theGraph, int attrTarget, const char *attrName)
{
    // The pointer starts out as not NULL, so that the search must clear it
    graphAttrKeyP attrKey = (graphAttrKeyP)(void *)theGraph;

    return gp_FindAttrKey(theGraph, attrTarget, attrName, &attrKey) == OK && attrKey == NULL;
}

// Sets a string attribute value to the prefix, a space and the number
static int _SetLabel(graphAttrKeyP attrKey, int index, const char *prefix, int number)
{
    char label[LABELSIZE];
    char *pLabel = label;

    snprintf(label, LABELSIZE, "%s %d", prefix, number);

    return gp_SetAttrValue(attrKey, index, &pLabel);
}

// Returns TRUE if the string is the prefix, a space and the number
static int _IsLabel(const char *theString, const char *prefix, int number)
{
    char label[LABELSIZE];

    snprintf(label, LABELSIZE, "%s %d", prefix, number);

    return theString != NULL && strcmp(theString, label) == 0;
}

// Returns TRUE if the getter gives the prefix, a space and the number
static int _HasLabel(graphAttrKeyP attrKey, int index, const char *prefix, int number)
{
    char *value = NULL;

    return gp_GetAttrValue(attrKey, index, &value) == OK && _IsLabel(value, prefix, number);
}

// Labels every edge in use with "Edge" and the number of its pair of edge
// records, which is the index of either record divided by 2
static int _LabelAllEdges(graphP theGraph, graphAttrKeyP attrKey)
{
    for (int e = gp_LowerBoundEdges(theGraph); e < gp_UpperBoundEdges(theGraph); e += 2)
    {
        if (gp_EdgeInUse(theGraph, e) && _SetLabel(attrKey, e, "Edge", e / 2) != OK)
            return NOTOK;
    }

    return OK;
}

// The attribute types, and the least and the greatest value of each
#define NUMATTRTYPES 6

static const int attrTypes[NUMATTRTYPES] = {
    GRAPH_ATTR_TYPE_BOOLEAN, GRAPH_ATTR_TYPE_INT, GRAPH_ATTR_TYPE_LONG,
    GRAPH_ATTR_TYPE_FLOAT, GRAPH_ATTR_TYPE_DOUBLE, GRAPH_ATTR_TYPE_STRING};
static const char *const attrTypeNames[NUMATTRTYPES] = {"boolean", "int", "long", "float", "double", "string"};

static int booleanExtremes[2] = {FALSE, TRUE};
static int intExtremes[2] = {INT_MIN, INT_MAX};
static long long longExtremes[2] = {LLONG_MIN, LLONG_MAX};
static float floatExtremes[2] = {-FLT_MAX, FLT_MAX};
static double doubleExtremes[2] = {-DBL_MAX, DBL_MAX};
static char minString[] = "the minimum", maxString[] = "the maximum";
static char *stringExtremes[2] = {minString, maxString};

// Returns the address of the least value of the type if which is 0, or of
// the greatest if which is 1, as the pValue parameters take it: for a
// string that is the address of a char *
static void *_GetExtremeValue(int attrType, int which)
{
    switch (attrType)
    {
    case GRAPH_ATTR_TYPE_BOOLEAN:
        return &booleanExtremes[which];
    case GRAPH_ATTR_TYPE_INT:
        return &intExtremes[which];
    case GRAPH_ATTR_TYPE_LONG:
        return &longExtremes[which];
    case GRAPH_ATTR_TYPE_FLOAT:
        return &floatExtremes[which];
    case GRAPH_ATTR_TYPE_DOUBLE:
        return &doubleExtremes[which];
    default:
        break;
    }

    return &stringExtremes[which];
}

// Gets the default through its own getter if the index is 0, and a value
// through the getter of values otherwise
static int _GetValueOrDefault(graphAttrKeyP attrKey, int index, void *pValue)
{
    return index == 0 ? gp_GetDefaultAttrValue(attrKey, pValue) : gp_GetAttrValue(attrKey, index, pValue);
}

// Returns TRUE if the getter gives the least (which is 0) or greatest
// (which is 1) value of the type of the key. A string must be equal to
// the extreme string and must not be that string itself, but a copy.
static int _HasExtremeValue(graphAttrKeyP attrKey, int index, int which)
{
    int attrType = 0;

    if (gp_GetAttrType(attrKey, &attrType) != OK)
        return FALSE;

    switch (attrType)
    {
    case GRAPH_ATTR_TYPE_BOOLEAN:
    {
        int value = -1;

        return _GetValueOrDefault(attrKey, index, &value) == OK && value == booleanExtremes[which];
    }
    case GRAPH_ATTR_TYPE_INT:
    {
        int value = 0;

        return _GetValueOrDefault(attrKey, index, &value) == OK && value == intExtremes[which];
    }
    case GRAPH_ATTR_TYPE_LONG:
    {
        long long value = 0;

        return _GetValueOrDefault(attrKey, index, &value) == OK && value == longExtremes[which];
    }
    case GRAPH_ATTR_TYPE_FLOAT:
    {
        float value = 0.0f;

        return _GetValueOrDefault(attrKey, index, &value) == OK && value == floatExtremes[which];
    }
    case GRAPH_ATTR_TYPE_DOUBLE:
    {
        double value = 0.0;

        return _GetValueOrDefault(attrKey, index, &value) == OK && value == doubleExtremes[which];
    }
    default:
        break;
    }

    {
        char *value = NULL;

        return _GetValueOrDefault(attrKey, index, &value) == OK && value != NULL &&
               value != stringExtremes[which] && strcmp(value, stringExtremes[which]) == 0;
    }
}

// Returns the array of values of a key as bytes, and the size of one value,
// for the checks that look at what the array holds and not at what a getter
// gives
static const char *_GetRawAttrValues(graphAttrKeyP attrKey, size_t *pValueSize)
{
    switch (attrKey->attrType)
    {
    case GRAPH_ATTR_TYPE_LONG:
        *pValueSize = sizeof(long long);
        return (const char *)attrKey->attrValues.longValues;
    case GRAPH_ATTR_TYPE_FLOAT:
        *pValueSize = sizeof(float);
        return (const char *)attrKey->attrValues.floatValues;
    case GRAPH_ATTR_TYPE_DOUBLE:
        *pValueSize = sizeof(double);
        return (const char *)attrKey->attrValues.doubleValues;
    case GRAPH_ATTR_TYPE_STRING:
        *pValueSize = sizeof(char *);
        return (const char *)attrKey->attrValues.stringValues;
    default:
        break;
    }

    *pValueSize = sizeof(int);
    return (const char *)attrKey->attrValues.intValues;
}

/****************************************************************************
 runEdgeAttributesTest()
 ****************************************************************************/

static int runEdgeAttributesTest(void)
{
    int Result = OK, firstEdge = NIL, numEdgesSet = 0;
    double weight = 1.0, defaultWeight = 0.0;
    graphAttrKeyP weightKey = NULL;
    graphP G = NULL;

    gp_Message("Testing attributes of edges.");

    if ((G = _ReadPetersen()) == NULL)
        return NOTOK;

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "weight", GRAPH_ATTR_TYPE_DOUBLE, &weight, &weightKey) == OK,
           "Unable to create and find the weight attribute of edges.");

    // All edges but the first get a weight of 1.5, set by turns through the
    // lesser and the greater of the two edge records of the edge
    firstEdge = gp_LowerBoundEdges(G);
    weight = 1.5;
    for (int e = firstEdge + 2; Result == OK && e < gp_UpperBoundEdges(G); e += 2, numEdgesSet++)
    {
        _CHECK(gp_SetAttrValue(weightKey, e + (numEdgesSet & 1), &weight) == OK,
               "Unable to set the weight of an edge.");
    }

    for (int e = firstEdge; Result == OK && e < gp_UpperBoundEdges(G); ++e)
    {
        weight = -1.0;
        if (e / 2 == firstEdge / 2)
        {
            _CHECK(gp_GetAttrValue(weightKey, e, &weight) == OK && weight == 1.0,
                   "An edge record without assigned weight does not give the correct default weight.");
        }
        else
        {
            _CHECK(gp_GetAttrValue(weightKey, e, &weight) == OK && weight == 1.5,
                   "An edge record does not give its assigned weight.");
        }
    }

    weight = 2.0;
    _CHECK(gp_SetDefaultAttrValue(weightKey, &weight) == OK &&
               gp_GetDefaultAttrValue(weightKey, &defaultWeight) == OK && defaultWeight == 2.0,
           "The default weight is not the one that was set.");

    for (int e = firstEdge; Result == OK && e < gp_UpperBoundEdges(G); ++e)
    {
        weight = -1.0;
        if (e / 2 == firstEdge / 2)
        {
            _CHECK(gp_GetAttrValue(weightKey, e, &weight) == OK && weight == 2.0,
                   "An edge record without assigned weight does not give the newly set default weight.");
        }
        else
        {
            _CHECK(gp_GetAttrValue(weightKey, e, &weight) == OK && weight == 1.5,
                   "An edge record does not have its assigned weight after setting a new default weight for edges with no assigned weight.");
        }
    }

    _CHECK(gp_DeleteAllAttrKeys(G) == OK && _IsAttrNotFound(G, GRAPH_ATTR_TARGET_EDGE, "weight"),
           "The weight attribute was found after all attributes were deleted.");

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runVertexAttributesTest()
 ****************************************************************************/

static int runVertexAttributesTest(void)
{
    int Result = OK, color = -1;
    graphAttrKeyP colorKey = NULL;
    graphP G = NULL;

    gp_Message("Testing attributes of vertices.");

    if ((G = _ReadPetersen()) == NULL)
        return NOTOK;

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "color", GRAPH_ATTR_TYPE_INT, NULL, &colorKey) == OK,
           "Unable to create and find the color attribute of vertices.");

    for (int v = gp_LowerBoundVertices(G) + 1; Result == OK && v < gp_UpperBoundVertices(G); ++v)
    {
        _CHECK(gp_SetAttrValue(colorKey, v, &v) == OK, "Unable to set the color of a vertex.");
    }

    for (int v = gp_LowerBoundVertices(G); Result == OK && v < gp_UpperBoundVertices(G); ++v)
    {
        color = -1;
        if (v == gp_LowerBoundVertices(G))
        {
            _CHECK(gp_GetAttrValue(colorKey, v, &color) == OK && color == 0,
                   "A vertex without assigned color does not have the correct default color.");
        }
        else
        {
            _CHECK(gp_GetAttrValue(colorKey, v, &color) == OK && color == v,
                   "A vertex does not have the correct assigned color.");
        }
    }

    _CHECK(gp_DeleteAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "color") == OK &&
               _IsAttrNotFound(G, GRAPH_ATTR_TARGET_VERTEX, "color"),
           "The color attribute was found after it was deleted.");

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runGraphAttributesTest()
 ****************************************************************************/

static int runGraphAttributesTest(void)
{
    int Result = OK;
    char petersen[] = "Petersen";
    char *name = petersen, *value = petersen;
    graphAttrKeyP nameKey = NULL;
    graphP G = NULL;

    gp_Message("Testing attributes of the graph.");

    if ((G = _ReadPetersen()) == NULL)
        return NOTOK;

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_GRAPH, "name", GRAPH_ATTR_TYPE_STRING, NULL, &nameKey) == OK,
           "Unable to create and find the name attribute of the graph.");

    _CHECK(gp_GetAttrValue(nameKey, 1, &value) == OK && value == NULL,
           "The name of the graph is not NULL before it is set and when the default is NULL.");

    _CHECK(gp_SetAttrValue(nameKey, 1, &name) == OK &&
               gp_GetAttrValue(nameKey, 1, &value) == OK && value != NULL && strcmp(value, "Petersen") == 0,
           "The name of the graph is not the one that was set.");

    _CHECK(gp_DeleteAttrKey(G, GRAPH_ATTR_TARGET_GRAPH, "name") == OK &&
               _IsAttrNotFound(G, GRAPH_ATTR_TARGET_GRAPH, "name"),
           "The name attribute was found after it was deleted.");

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runStringAttributesTest()

 The graph is freed with its attribute, its default and its value in
 place, so that a sanitizer shows whether gp_Free() frees them all.
 ****************************************************************************/

static int runStringAttributesTest(void)
{
    int Result = OK;
    char none[] = "None", petersen[] = "Petersen";
    char *defaultName = none, *name = petersen, *value = NULL;
    graphAttrKeyP nameKey = NULL;
    graphP G = NULL;

    gp_Message("Testing string attributes.");

    if ((G = _ReadPetersen()) == NULL)
        return NOTOK;

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_GRAPH, "name", GRAPH_ATTR_TYPE_STRING, NULL, &nameKey) == OK,
           "Unable to create and find the name attribute of the graph.");

    _CHECK(gp_SetDefaultAttrValue(nameKey, &defaultName) == OK, "Unable to set the default name.");

    _CHECK(gp_GetAttrValue(nameKey, 1, &value) == OK && value != NULL && value != defaultName && strcmp(value, "None") == 0,
           "The name of the graph is not a copy of the default name before it is set.");

    value = NULL;
    _CHECK(gp_GetDefaultAttrValue(nameKey, &value) == OK && value != NULL && value != defaultName && strcmp(value, "None") == 0,
           "The default name is not a copy of the one that was set.");

    _CHECK(gp_SetAttrValue(nameKey, 1, &name) == OK, "Unable to set the name of the graph.");

    value = NULL;
    _CHECK(gp_GetAttrValue(nameKey, 1, &value) == OK && value != NULL && value != name && strcmp(value, "Petersen") == 0,
           "The name of the graph is not a copy of the one that was set, each time it is read.");

    value = NULL;
    _CHECK(gp_GetDefaultAttrValue(nameKey, &value) == OK && value != NULL && strcmp(value, "None") == 0,
           "The default name changed when the name of the graph was set.");

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runAllAttributeTypesTest()

 One graph attribute of each type, with the least value of the type as
 its default and the greatest as its value. Finding the six keys also
 walks a list of more than two keys.
 ****************************************************************************/

static int runAllAttributeTypesTest(void)
{
    int Result = OK;
    graphAttrKeyP keys[NUMATTRTYPES] = {NULL, NULL, NULL, NULL, NULL, NULL};
    graphP G = NULL;

    gp_Message("Testing all attribute types.");

    if ((G = _ReadPetersen()) == NULL)
        return NOTOK;

    for (int i = 0; Result == OK && i < NUMATTRTYPES; ++i)
    {
        // The default of a string is given as the string itself, and the
        // default of any other type as the address of the value
        const void *attrDefault = attrTypes[i] == GRAPH_ATTR_TYPE_STRING ? (const void *)stringExtremes[0] : _GetExtremeValue(attrTypes[i], 0);

        _CHECK(gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_GRAPH, attrTypeNames[i], attrTypes[i], attrDefault) == OK,
               "Unable to create a graph attribute of one of the attribute types.");
    }

    for (int i = 0; Result == OK && i < NUMATTRTYPES; ++i)
    {
        int attrType = 0;

        _CHECK(gp_FindAttrKey(G, GRAPH_ATTR_TARGET_GRAPH, attrTypeNames[i], &keys[i]) == OK && keys[i] != NULL &&
                   gp_GetAttrType(keys[i], &attrType) == OK && attrType == attrTypes[i],
               "Unable to find a graph attribute by its name with the type it was created with.");

        _CHECK(_HasExtremeValue(keys[i], 1, 0),
               "A graph attribute does not give its default before its value is set.");
    }

    for (int i = 0; Result == OK && i < NUMATTRTYPES; ++i)
    {
        _CHECK(gp_SetAttrValue(keys[i], 1, _GetExtremeValue(attrTypes[i], 1)) == OK,
               "Unable to set a graph attribute to the greatest value of its type.");
    }

    for (int i = 0; Result == OK && i < NUMATTRTYPES; ++i)
    {
        _CHECK(_HasExtremeValue(keys[i], 1, 1), "A graph attribute does not have the greatest value of its type.");
        _CHECK(_HasExtremeValue(keys[i], 0, 0), "The default of a graph attribute is not the least value of its type.");
    }

    _CHECK(gp_DeleteAllAttrKeys(G) == OK, "Unable to delete all attributes.");

    for (int i = 0; Result == OK && i < NUMATTRTYPES; ++i)
    {
        _CHECK(_IsAttrNotFound(G, GRAPH_ATTR_TARGET_GRAPH, attrTypeNames[i]),
               "A graph attribute was found after all attributes were deleted.");
    }

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runAllAttributeTypesOfVerticesTest()

 A vertex attribute of each type, to take every type through what the
 graph attributes above cannot show: the exchange of two values, the
 clearing of a value and of a default, and the copy of a graph.
 ****************************************************************************/

static int runAllAttributeTypesOfVerticesTest(void)
{
    int Result = OK;
    graphAttrKeyP keys[NUMATTRTYPES] = {NULL, NULL, NULL, NULL, NULL, NULL}, copiedKey = NULL;
    graphP G = NULL, G1 = NULL;

    gp_Message("Testing all attribute types through exchanging, clearing and copying.");

    if ((G = _ReadPetersen()) == NULL)
        return NOTOK;

    // Each attribute has the greatest value of its type as its default, the
    // least value for vertex 1 and for the last vertex, and the greatest for
    // vertex 2; vertex 3 is not set
    for (int i = 0; Result == OK && i < NUMATTRTYPES; ++i)
    {
        const void *attrDefault = attrTypes[i] == GRAPH_ATTR_TYPE_STRING ? (const void *)stringExtremes[1] : _GetExtremeValue(attrTypes[i], 1);

        _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, attrTypeNames[i], attrTypes[i], attrDefault, &keys[i]) == OK &&
                   gp_SetAttrValue(keys[i], 1, _GetExtremeValue(attrTypes[i], 0)) == OK &&
                   gp_SetAttrValue(keys[i], 2, _GetExtremeValue(attrTypes[i], 1)) == OK &&
                   gp_SetAttrValue(keys[i], gp_GetN(G), _GetExtremeValue(attrTypes[i], 0)) == OK,
               "Unable to create a vertex attribute of one of the attribute types and set three values.");
    }

    // The copy of the graph has the values, the unset value and the default
    _CHECK((G1 = gp_DupGraph(G)) != NULL, "Unable to duplicate the graph.");

    for (int i = 0; Result == OK && i < NUMATTRTYPES; ++i)
    {
        _CHECK(gp_FindAttrKey(G1, GRAPH_ATTR_TARGET_VERTEX, attrTypeNames[i], &copiedKey) == OK && copiedKey != NULL &&
                   _HasExtremeValue(copiedKey, 1, 0) && _HasExtremeValue(copiedKey, 2, 1) &&
                   _HasExtremeValue(copiedKey, gp_GetN(G1), 0) && copiedKey->isSet[3] == FALSE && _HasExtremeValue(copiedKey, 3, 1) && _HasExtremeValue(copiedKey, 0, 1),
               "The copy of a graph does not have the values of a vertex attribute of one of the attribute types.");
    }

    // Exchange the values of vertices 1 and 2, then those of 2 and 3, of
    // which the second is not set
    _CHECK(gp_SwapAllAttrValues(G, GRAPH_ATTR_TARGET_VERTEX, 1, 2) == OK, "Unable to exchange the values of two vertices.");

    for (int i = 0; Result == OK && i < NUMATTRTYPES; ++i)
    {
        _CHECK(_HasExtremeValue(keys[i], 1, 1) && _HasExtremeValue(keys[i], 2, 0),
               "The values of two vertices were not exchanged for one of the attribute types.");
    }

    _CHECK(gp_SwapAllAttrValues(G, GRAPH_ATTR_TARGET_VERTEX, 2, 3) == OK, "Unable to exchange a value with one that is not set.");

    for (int i = 0; Result == OK && i < NUMATTRTYPES; ++i)
    {
        _CHECK(keys[i]->isSet[2] == FALSE && keys[i]->isSet[3] == TRUE && _HasExtremeValue(keys[i], 3, 0) &&
                   _HasExtremeValue(keys[i], 2, 1),
               "A value was not exchanged with one that is not set for one of the attribute types.");
    }

    // Clear the default: the vertex that is not set then gives 0, 0.0, FALSE
    // or NULL, which is seen in the arrays, where a cleared value is all
    // zero bytes for every type on the platforms the tests run on
    for (int i = 0; Result == OK && i < NUMATTRTYPES; ++i)
    {
        static const char zeroes[32] = {0};
        size_t valueSize = 0;
        const char *values = _GetRawAttrValues(keys[i], &valueSize);

        _CHECK(gp_ClearDefaultAttrValue(keys[i]) == OK && keys[i]->isSet[0] == FALSE &&
                   memcmp(values, zeroes, valueSize) == 0,
               "The default of one of the attribute types was not cleared.");

        _CHECK(gp_ClearAttrValue(keys[i], 3) == OK && keys[i]->isSet[3] == FALSE &&
                   memcmp(values + 3 * valueSize, zeroes, valueSize) == 0,
               "A value of one of the attribute types was not cleared.");

        _CHECK(_HasExtremeValue(keys[i], 1, 1), "Clearing a default and a value changed another value.");
    }

    gp_Free(&G);
    gp_Free(&G1);

    return Result;
}

/****************************************************************************
 runDuplicateAndCopyAttributesTest()

 Beyond the strings of a graph attribute, a vertex and an edge attribute
 are copied, and the copies are used after the source graph is freed,
 which shows that a copied key belongs to the graph it was copied into.
 ****************************************************************************/

static int runDuplicateAndCopyAttributesTest(void)
{
    int Result = OK, color = 7, weight = 0;
    char petersen[] = "Petersen";
    char *name = petersen, *value = NULL, *valueInG = NULL, *defaultInG = NULL;
    graphAttrKeyP nameKey = NULL, colorKey = NULL, weightKey = NULL, copiedKey = NULL;
    graphP G = NULL, G1 = NULL, G2 = NULL;

    gp_Message("Testing the duplication and copying of attributes.");

    if ((G = _ReadPetersen()) == NULL)
        return NOTOK;

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_GRAPH, "name", GRAPH_ATTR_TYPE_STRING, "None", &nameKey) == OK &&
               gp_SetAttrValue(nameKey, 1, &name) == OK &&
               gp_GetAttrValue(nameKey, 1, &valueInG) == OK && gp_GetDefaultAttrValue(nameKey, &defaultInG) == OK,
           "Unable to create and set the name attribute of the graph.");

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "color", GRAPH_ATTR_TYPE_INT, NULL, &colorKey) == OK &&
               gp_SetAttrValue(colorKey, gp_LowerBoundVertices(G) + 2, &color) == OK &&
               _CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "weight", GRAPH_ATTR_TYPE_INT, NULL, &weightKey) == OK &&
               gp_SetAttrValue(weightKey, gp_LowerBoundEdges(G) + 4, &color) == OK,
           "Unable to create and set attributes of vertices and edges.");

    // Duplicate the graph
    _CHECK((G1 = gp_DupGraph(G)) != NULL, "Unable to duplicate the graph.");

    _CHECK(gp_FindAttrKey(G1, GRAPH_ATTR_TARGET_GRAPH, "name", &copiedKey) == OK && copiedKey != NULL && copiedKey != nameKey,
           "The name attribute was not found or the name was not duplicated in the duplicate graph.");

    _CHECK(gp_GetDefaultAttrValue(copiedKey, &value) == OK && value != NULL && value != defaultInG && strcmp(value, "None") == 0,
           "The default name attribute value in the duplicate graph is not a copy of the one in the source.");

    _CHECK(gp_GetAttrValue(copiedKey, 1, &value) == OK && value != NULL && value != valueInG && strcmp(value, "Petersen") == 0,
           "The name attribute value in the duplicate graph is not a copy of the one in the source.");

    // Copy the graph into a new graph of the same order
    _CHECK((G2 = gp_New()) != NULL && gp_EnsureVertexCapacity(G2, 10) == OK && gp_CopyGraph(G2, G) == OK,
           "Unable to copy the graph into a new graph.");

    copiedKey = NULL;
    _CHECK(gp_FindAttrKey(G2, GRAPH_ATTR_TARGET_GRAPH, "name", &copiedKey) == OK && copiedKey != NULL && copiedKey != nameKey,
           "The name attribute was not found in the graph copy, or the attribute name from the source graph was not duplicated.");

    _CHECK(gp_GetDefaultAttrValue(copiedKey, &value) == OK && value != NULL && value != defaultInG && strcmp(value, "None") == 0,
           "The default name attribute value in the copy is not a duplicate copy of the one in the source.");

    _CHECK(gp_GetAttrValue(copiedKey, 1, &value) == OK && value != NULL && value != valueInG && strcmp(value, "Petersen") == 0,
           "The name attribute value in the graph copy is not a duplicate copy of the one in the source.");

    // Duplicating the attributes of a graph into the graph itself keeps them
    _CHECK(gp_DuplicateAllAttrKeys(G, G) == OK && gp_FindAttrKey(G, GRAPH_ATTR_TARGET_GRAPH, "name", &copiedKey) == OK && copiedKey == nameKey,
           "A graph does not have its name attribute after its attributes were duplicated into itself.");

    // The copies do not depend on the source: free it, then read and change
    // the vertex and edge attributes of the copy
    gp_Free(&G);

    copiedKey = NULL;
    color = 0;
    _CHECK(gp_FindAttrKey(G2, GRAPH_ATTR_TARGET_VERTEX, "color", &copiedKey) == OK && copiedKey != NULL &&
               gp_GetAttrValue(copiedKey, gp_LowerBoundVertices(G2) + 2, &color) == OK && color == 7 &&
               gp_GetAttrValue(copiedKey, gp_LowerBoundVertices(G2), &color) == OK && color == 0,
           "The copy does not have the vertex attribute values of the source.");

    color = 9;
    _CHECK(gp_SetAttrValue(copiedKey, gp_LowerBoundVertices(G2), &color) == OK &&
               gp_GetAttrValue(copiedKey, gp_LowerBoundVertices(G2), &weight) == OK && weight == 9,
           "Unable to change a vertex attribute value of the copy after the source was freed.");

    copiedKey = NULL;
    _CHECK(gp_FindAttrKey(G2, GRAPH_ATTR_TARGET_EDGE, "weight", &copiedKey) == OK && copiedKey != NULL &&
               gp_GetAttrValue(copiedKey, gp_LowerBoundEdges(G2) + 5, &weight) == OK && weight == 7 &&
               gp_GetAttrValue(copiedKey, gp_LowerBoundEdges(G2), &weight) == OK && weight == 0,
           "The copy does not have the edge attribute values of the source.");

    gp_Free(&G);
    gp_Free(&G1);
    gp_Free(&G2);

    return Result;
}

/****************************************************************************
 runEdgeCapacityIncreaseTest()
 ****************************************************************************/

static int runEdgeCapacityIncreaseTest(void)
{
    int Result = OK;
    char *defaultLabel = NULL, *firstLabel = NULL, *value = NULL, *twinValue = NULL;
    graphAttrKeyP labelKey = NULL;
    graphP G = NULL;

    gp_Message("Testing attributes of edges when the edge capacity is increased.");

    if ((G = _ReadPetersen()) == NULL)
        return NOTOK;

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "label", GRAPH_ATTR_TYPE_STRING, "Edge 0", &labelKey) == OK,
           "Unable to create and find the label attribute of edges.");

    _CHECK(labelKey->attrArrayCapacity == 30, "The capacity of the edge label attribute is not 30.");

    _CHECK(_LabelAllEdges(G, labelKey) == OK, "Unable to label the edges.");

    if (Result == OK)
    {
        defaultLabel = labelKey->attrValues.stringValues[0];
        firstLabel = labelKey->attrValues.stringValues[1];
    }

    _CHECK(gp_EnsureEdgeCapacity(G, 60) == OK, "Unable to increase the edge capacity.");

    // Edge records 0 and 1 precede the first edge and give the default, and
    // the records of each edge give the label of the edge, as one string
    for (int e = 0; Result == OK && e < gp_UpperBoundEdges(G); e += 2)
    {
        _CHECK(gp_GetAttrValue(labelKey, e, &value) == OK && gp_GetAttrValue(labelKey, e + 1, &twinValue) == OK &&
                   value == twinValue && _IsLabel(value, "Edge", e / 2) && labelKey->isSet[e / 2] == TRUE,
               "The two records of an edge do not give its label after the edge capacity was increased.");
    }

    _CHECK(labelKey->attrValues.stringValues[0] == defaultLabel && labelKey->attrValues.stringValues[1] == firstLabel,
           "The default label and the first edge label are not the same strings as before the increase.");

    _CHECK(labelKey->attrArrayCapacity == 60, "The capacity of the edge label attribute is incorrect after increasing the edge capacity.");

    // The edges beyond the fifteenth are not in use, so their values can be
    // seen in the arrays only
    for (int slot = 16; Result == OK && slot <= 60; ++slot)
    {
        _CHECK(labelKey->attrValues.stringValues[slot] == NULL && labelKey->isSet[slot] == FALSE,
               "An edge that is not in use has a label after the edge capacity was increased.");
    }

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runVertexCapacityIncreaseTest()
 ****************************************************************************/

static int runVertexCapacityIncreaseTest(void)
{
    int Result = OK;
    char *graphDefault = NULL, *vertexDefault = NULL, *edgeDefault = NULL;
    graphAttrKeyP graphKey = NULL, vertexKey = NULL, edgeKey = NULL;
    graphP G = gp_New();

    gp_Message("Testing attributes when the vertex capacity is established.");

    if (G == NULL)
    {
        gp_ErrorMessage("Unable to create a graph.");
        return NOTOK;
    }

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_GRAPH, "label", GRAPH_ATTR_TYPE_STRING, "Graph 0", &graphKey) == OK &&
               _CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "label", GRAPH_ATTR_TYPE_STRING, "Vertex 0", &vertexKey) == OK &&
               _CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "label", GRAPH_ATTR_TYPE_STRING, "Edge 0", &edgeKey) == OK,
           "Unable to create label attributes for the graph, the vertices and the edges.");

    _CHECK(graphKey->attrArrayCapacity == 1 && vertexKey->attrArrayCapacity == 0 && edgeKey->attrArrayCapacity == 0,
           "The capacities of the label attributes are not 1, 0 and 0 in a graph without vertices.");

    if (Result == OK)
    {
        graphDefault = graphKey->attrValues.stringValues[0];
        vertexDefault = vertexKey->attrValues.stringValues[0];
        edgeDefault = edgeKey->attrValues.stringValues[0];
    }

    _CHECK(_SetLabel(graphKey, 1, "Graph", 1) == OK && graphKey->attrValues.stringValues[1] != NULL,
           "Unable to set the label of the graph.");

    _CHECK(gp_EnsureVertexCapacity(G, 10) == OK, "Unable to establish a non-zero vertex capacity.");

    _CHECK(graphKey->attrArrayCapacity == 1 && vertexKey->attrArrayCapacity == 10 && edgeKey->attrArrayCapacity == 30,
           "At least one attribute capacity is incorrect after the vertex capacity was established.");

    _CHECK(graphKey->attrValues.stringValues[0] == graphDefault &&
               vertexKey->attrValues.stringValues[0] == vertexDefault &&
               edgeKey->attrValues.stringValues[0] == edgeDefault,
           "The default labels are not the same strings as before the vertex capacity was established.");

    _CHECK(graphKey->attrValues.stringValues[1] == NULL && graphKey->isSet[1] == FALSE &&
               vertexKey->attrValues.stringValues[1] == NULL && edgeKey->attrValues.stringValues[1] == NULL,
           "The graph, the first vertex, or the first edge incorrectly has a label after the vertex capacity was established.");

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runEdgeDeletionAndCompactionTest()
 ****************************************************************************/

static int runEdgeDeletionAndCompactionTest(void)
{
    int Result = OK;
    graphAttrKeyP labelKey = NULL;
    graphP G = NULL;

    gp_Message("Testing attributes of edges through edge deletion and edge storage compaction.");

    if ((G = _ReadPetersen()) == NULL)
        return NOTOK;

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "label", GRAPH_ATTR_TYPE_STRING, "Edge 0", &labelKey) == OK,
           "Unable to create and find the label attribute of edges.");

    _CHECK(labelKey->attrArrayCapacity == 30, "The capacity of the edge label attribute is not 30.");

    _CHECK(_LabelAllEdges(G, labelKey) == OK, "Unable to label the edges.");

    for (int slot = 1; Result == OK && slot <= 30; ++slot)
    {
        _CHECK(slot <= 15 ? labelKey->isSet[slot] == TRUE
                          : labelKey->isSet[slot] == FALSE && labelKey->attrValues.stringValues[slot] == NULL,
               "The detector for directly set label values is malfunctioning.");
    }

    // The edge records of the edge with label number k are 2k and 2k + 1
    _CHECK(gp_DeleteEdge(G, 2 * 5) == OK && gp_DeleteEdge(G, 2 * 10 + 1) == OK && gp_DeleteEdge(G, 2 * 15) == OK,
           "Failed to delete an edge during attribute value testing.");

    for (int slot = 1; Result == OK && slot <= 15; ++slot)
    {
        if (slot % 5 == 0)
        {
            _CHECK(labelKey->attrValues.stringValues[slot] == NULL && labelKey->isSet[slot] == FALSE,
                   "A deleted edge still has a label.");
        }
        else
        {
            _CHECK(labelKey->isSet[slot] == TRUE && _IsLabel(labelKey->attrValues.stringValues[slot], "Edge", slot) &&
                       _HasLabel(labelKey, 2 * slot, "Edge", slot),
                   "An edge that was not deleted does not have its label.");
        }
    }

    _CHECK(_CompactEdgeStorage(G) == OK && G->numEdgeHoles == 0 && gp_GetM(G) == 12,
           "Unable to compact the edge storage.");

    // The fourteenth edge was moved into the hole of the tenth, then the
    // thirteenth into the hole of the fifth, and their labels with them
    _CHECK(labelKey->isSet[10] == TRUE && _HasLabel(labelKey, 2 * 10, "Edge", 14) &&
               labelKey->isSet[5] == TRUE && _HasLabel(labelKey, 2 * 5 + 1, "Edge", 13),
           "The labels of the edges that were moved did not move with them.");

    for (int slot = 1; Result == OK && slot <= 15; ++slot)
    {
        if (slot > 12)
        {
            _CHECK(labelKey->attrValues.stringValues[slot] == NULL && labelKey->isSet[slot] == FALSE,
                   "A place that an edge was moved out of still has a label.");
        }
        else if (slot != 5 && slot != 10)
        {
            _CHECK(_HasLabel(labelKey, 2 * slot, "Edge", slot), "An edge that was not moved does not have its label.");
        }
    }

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runVertexSortingTest()

 Each vertex is labeled with its position and also given its degree as
 an attribute. After the vertices are sorted by depth first index, the
 vertex at a position must have the label of the position it came from,
 which its index member holds, and the degree attribute must be the
 degree it actually has, which is a check that does not rely on the
 index member. Sorting again puts everything back.
 ****************************************************************************/

static int runVertexSortingTest(void)
{
    static const int edges[6][2] = {{1, 3}, {1, 6}, {3, 5}, {3, 7}, {6, 2}, {6, 4}};
    int Result = OK, degree = 0, numMoved = 0, originalPosition = NIL, clearedPosition = NIL;
    char *value = NULL;
    graphAttrKeyP labelKey = NULL, degreeKey = NULL;
    graphP G = gp_New();

    gp_Message("Testing attributes of vertices when vertices are sorted.");

    if (G == NULL)
    {
        gp_ErrorMessage("Unable to create a graph.");
        return NOTOK;
    }

    _CHECK(gp_EnsureVertexCapacity(G, 7) == OK, "Unable to establish a vertex capacity of 7.");

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "label", GRAPH_ATTR_TYPE_STRING, NULL, &labelKey) == OK &&
               _CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "degree", GRAPH_ATTR_TYPE_INT, NULL, &degreeKey) == OK,
           "Unable to create the label and degree attributes of vertices.");

    for (int i = 0; Result == OK && i < 6; ++i)
    {
        _CHECK(gp_AddEdge(G, edges[i][0], 0, edges[i][1], 0) == OK, "Unable to add an edge of the tree.");
    }

    for (int v = gp_LowerBoundVertices(G); Result == OK && v < gp_UpperBoundVertices(G); ++v)
    {
        degree = gp_GetVertexDegree(G, v);
        _CHECK(_SetLabel(labelKey, v, "Vertex", v) == OK && gp_SetAttrValue(degreeKey, v, &degree) == OK,
               "Unable to set the label and degree of a vertex.");
    }

    _CHECK(gp_DepthFirstSearch(G) == OK && gp_SortVertices(G) == OK && (gp_GetGraphFlags(G) & GRAPHFLAGS_SORTEDBYDFI),
           "Unable to sort the vertices by depth first index.");

    for (int v = gp_LowerBoundVertices(G); Result == OK && v < gp_UpperBoundVertices(G); ++v)
    {
        if (gp_GetIndex(G, v) != v)
            numMoved++;

        _CHECK(_HasLabel(labelKey, v, "Vertex", gp_GetIndex(G, v)),
               "A sorted vertex does not have the label of the position it had before the sorting.");

        _CHECK(gp_GetAttrValue(degreeKey, v, &degree) == OK && degree == gp_GetVertexDegree(G, v),
               "A sorted vertex does not have its own degree attribute.");
    }

    _CHECK(numMoved > 0, "The sorting moved no vertex, so the test shows nothing.");

    // The package private exchange of values works on positions of the
    // arrays, and does not translate them while the vertices are sorted
    _CHECK(gp_SwapAttrValues(labelKey, 1, 2) == OK &&
               _IsLabel(labelKey->attrValues.stringValues[1], "Vertex", 2) &&
               _IsLabel(labelKey->attrValues.stringValues[2], "Vertex", 1) &&
               gp_SwapAttrValues(labelKey, 2, 1) == OK &&
               _IsLabel(labelKey->attrValues.stringValues[1], "Vertex", 1) &&
               _IsLabel(labelKey->attrValues.stringValues[2], "Vertex", 2),
           "The exchange of two values did not exchange the two positions it was given in a sorted graph.");

    // A value set while the vertices are sorted stays with its vertex when
    // they are sorted back, and a value cleared while they are sorted is
    // that of the vertex and not of the position
    degree = 100;
    _CHECK(gp_SetAttrValue(degreeKey, gp_LowerBoundVertices(G) + 1, &degree) == OK, "Unable to set a value in a sorted graph.");
    originalPosition = Result == OK ? gp_GetIndex(G, gp_LowerBoundVertices(G) + 1) : NIL;

    for (int v = gp_LowerBoundVertices(G); Result == OK && v < gp_UpperBoundVertices(G) && clearedPosition == NIL; ++v)
    {
        if (gp_GetIndex(G, v) != v && gp_GetIndex(G, v) != originalPosition && gp_GetIndex(G, gp_GetIndex(G, v)) != v)
        {
            clearedPosition = gp_GetIndex(G, v);
            _CHECK(gp_ClearAttrValue(labelKey, v) == OK && labelKey->isSet[clearedPosition] == FALSE &&
                       labelKey->attrValues.stringValues[clearedPosition] == NULL && labelKey->isSet[v] == TRUE,
                   "Clearing the value of a sorted vertex did not clear the value at the position it came from.");
        }
    }
    _CHECK(clearedPosition != NIL, "No vertex was found to clear, so the test shows nothing.");

    _CHECK(gp_SortVertices(G) == OK && !(gp_GetGraphFlags(G) & GRAPHFLAGS_SORTEDBYDFI), "Unable to sort the vertices back.");

    for (int v = gp_LowerBoundVertices(G); Result == OK && v < gp_UpperBoundVertices(G); ++v)
    {
        if (v == clearedPosition)
        {
            _CHECK(gp_GetAttrValue(labelKey, v, &value) == OK && value == NULL,
                   "The vertex whose label was cleared has a label after the vertices were sorted back.");
        }
        else
        {
            _CHECK(_HasLabel(labelKey, v, "Vertex", v), "A vertex does not have its label after the vertices were sorted back.");
        }

        _CHECK(gp_GetAttrValue(degreeKey, v, &degree) == OK && degree == (v == originalPosition ? 100 : gp_GetVertexDegree(G, v)),
               "A vertex does not have its degree attribute after the vertices were sorted back.");
    }

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runResetGraphStorageTest()
 ****************************************************************************/

static int runResetGraphStorageTest(void)
{
    int Result = OK;
    char *value = NULL;
    graphAttrKeyP graphKey = NULL, vertexKey = NULL, edgeKey = NULL;
    graphP G = NULL;

    gp_Message("Testing attributes when the graph storage is reset.");

    if ((G = _ReadPetersen()) == NULL)
        return NOTOK;

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_GRAPH, "label", GRAPH_ATTR_TYPE_STRING, "Graph 0", &graphKey) == OK &&
               _CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "label", GRAPH_ATTR_TYPE_STRING, "Vertex 0", &vertexKey) == OK &&
               _CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "label", GRAPH_ATTR_TYPE_STRING, "Edge 0", &edgeKey) == OK,
           "Unable to create label attributes for the graph, the vertices and the edges.");

    _CHECK(_SetLabel(graphKey, 1, "Graph", 1) == OK, "Unable to label the graph.");

    for (int v = gp_LowerBoundVertices(G); Result == OK && v < gp_UpperBoundVertices(G); ++v)
    {
        _CHECK(_SetLabel(vertexKey, v, "Vertex", v) == OK, "Unable to label a vertex.");
    }

    _CHECK(_LabelAllEdges(G, edgeKey) == OK, "Unable to label the edges.");

    // Before the reset: the defaults and all values, and all set
    _CHECK(_HasLabel(graphKey, 0, "Graph", 0) && _HasLabel(graphKey, 1, "Graph", 1) &&
               graphKey->isSet[0] == TRUE && graphKey->isSet[1] == TRUE,
           "The graph does not have its default label value or its label value.");

    for (int v = 0; Result == OK && v < gp_UpperBoundVertices(G); ++v)
    {
        _CHECK(_HasLabel(vertexKey, v, "Vertex", v) && vertexKey->isSet[v] == TRUE,
               "The label attribute for vertices does not have a correct default label or vertex label value.");
    }

    for (int e = 0; Result == OK && e < gp_UpperBoundEdges(G); ++e)
    {
        _CHECK(_HasLabel(edgeKey, e, "Edge", e / 2) && edgeKey->isSet[e / 2] == TRUE,
               "The label attribute for edges does not have a correct default label or edge label value.");
    }

    gp_ResetGraphStorage(G);

    // After the reset: the defaults as they were
    _CHECK(_HasLabel(graphKey, 0, "Graph", 0) && graphKey->isSet[0] == TRUE &&
               _HasLabel(vertexKey, 0, "Vertex", 0) && vertexKey->isSet[0] == TRUE &&
               _HasLabel(edgeKey, 0, "Edge", 0) && edgeKey->isSet[0] == TRUE,
           "A default label is not as it was before the graph storage was reset.");

    // The values are gone, which is seen in the arrays, because the getter
    // gives the default for a value that is not set
    _CHECK(graphKey->attrValues.stringValues[1] == NULL && graphKey->isSet[1] == FALSE &&
               _HasLabel(graphKey, 1, "Graph", 0),
           "The graph has a label after the graph storage was reset.");

    for (int v = gp_LowerBoundVertices(G); Result == OK && v < gp_UpperBoundVertices(G); ++v)
    {
        _CHECK(vertexKey->attrValues.stringValues[v] == NULL && vertexKey->isSet[v] == FALSE &&
                   _HasLabel(vertexKey, v, "Vertex", 0),
               "A vertex has a label after the graph storage was reset.");
    }

    // No edge is in use any more, so the getter refuses the edge records
    for (int slot = 1; Result == OK && slot <= edgeKey->attrArrayCapacity; ++slot)
    {
        _CHECK(edgeKey->attrValues.stringValues[slot] == NULL && edgeKey->isSet[slot] == FALSE,
               "An edge has a label after the graph storage was reset.");
    }

    _CHECK(gp_GetM(G) == 0 && gp_GetAttrValue(edgeKey, 0, &value) == OK, "The edges were not removed by the reset.");

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runAttributeRefusalTests()

 Every public and package private function is given invalid parameters,
 in quiet mode, since each refusal emits an error message.
 ****************************************************************************/

static int runAttributeRefusalTests(void)
{
    const char *failure = NULL;
    unsigned quietModeCache = gp_GetQuietMode();
    int value = 0, attrType = 0, N = 0, firstEdge = 0, lastEdge = 0, edgeBound = 0;
    char someName[] = "label";
    char *pName = someName;
    graphAttrKeyP vertexKey = NULL, edgeKey = NULL, graphKey = NULL, foundKey = NULL, orphanKey = NULL;
    graphP G = NULL, H = NULL;

    gp_Message("Testing the refusals of the attribute functions.");

    if ((G = _ReadPetersen()) == NULL || (H = _ReadPetersen()) == NULL)
    {
        gp_Free(&G);
        return NOTOK;
    }

    N = gp_GetN(G);
    firstEdge = gp_LowerBoundEdges(G);
    edgeBound = gp_UpperBoundEdges(G);
    lastEdge = edgeBound - 2;

    gp_SetQuietMode(QUIETMODE_ALL);

    // gp_CreateAttrKey()
    _CHECK_QUIETLY(gp_CreateAttrKey(NULL, GRAPH_ATTR_TARGET_VERTEX, "a", GRAPH_ATTR_TYPE_INT, NULL) != OK,
                   "gp_CreateAttrKey() accepted a NULL graph.");
    _CHECK_QUIETLY(gp_CreateAttrKey(G, 0, "a", GRAPH_ATTR_TYPE_INT, NULL) != OK &&
                       gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_GRAPH + 1, "a", GRAPH_ATTR_TYPE_INT, NULL) != OK &&
                       gp_CreateAttrKey(G, -1, "a", GRAPH_ATTR_TYPE_INT, NULL) != OK,
                   "gp_CreateAttrKey() accepted an invalid target.");
    _CHECK_QUIETLY(gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "a", 0, NULL) != OK &&
                       gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "a", GRAPH_ATTR_TYPE_STRING + 1, NULL) != OK,
                   "gp_CreateAttrKey() accepted an invalid type.");
    _CHECK_QUIETLY(gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, NULL, GRAPH_ATTR_TYPE_INT, NULL) != OK &&
                       gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "", GRAPH_ATTR_TYPE_INT, NULL) != OK,
                   "gp_CreateAttrKey() accepted a NULL or empty name.");
    // The last of these names is a letter outside of ASCII in UTF-8, which
    // is two bytes, and the second of them is not an allowed character
    _CHECK_QUIETLY(gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "a b", GRAPH_ATTR_TYPE_INT, NULL) != OK &&
                       gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "a:b", GRAPH_ATTR_TYPE_INT, NULL) != OK &&
                       gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "a\xD7", GRAPH_ATTR_TYPE_INT, NULL) != OK &&
                       gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "a\xF7", GRAPH_ATTR_TYPE_INT, NULL) != OK &&
                       gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "a\xBF", GRAPH_ATTR_TYPE_INT, NULL) != OK &&
                       gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "x\xC3\xA9", GRAPH_ATTR_TYPE_INT, NULL) != OK,
                   "gp_CreateAttrKey() accepted a name with a character that is not allowed.");
    _CHECK_QUIETLY(gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "A.z-0_9\xB7\xC0\xD6\xD8\xF6\xF8\xFF", GRAPH_ATTR_TYPE_INT, NULL) == OK,
                   "gp_CreateAttrKey() refused a name of allowed characters.");

    _CHECK_QUIETLY(gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "label", GRAPH_ATTR_TYPE_INT, NULL) == OK &&
                       gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "label", GRAPH_ATTR_TYPE_INT, NULL) == OK &&
                       gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_GRAPH, "label", GRAPH_ATTR_TYPE_STRING, NULL) == OK,
                   "gp_CreateAttrKey() refused the same name for each of the three targets.");
    _CHECK_QUIETLY(gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "label", GRAPH_ATTR_TYPE_INT, NULL) != OK &&
                       gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "label", GRAPH_ATTR_TYPE_DOUBLE, NULL) != OK,
                   "gp_CreateAttrKey() accepted a name that the target already has.");

    // gp_FindAttrKey()
    _CHECK_QUIETLY(gp_FindAttrKey(NULL, GRAPH_ATTR_TARGET_VERTEX, "label", &foundKey) != OK &&
                       gp_FindAttrKey(G, 0, "label", &foundKey) != OK &&
                       gp_FindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, NULL, &foundKey) != OK &&
                       gp_FindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "label", NULL) != OK,
                   "gp_FindAttrKey() accepted invalid parameters.");
    _CHECK_QUIETLY(_IsAttrNotFound(G, GRAPH_ATTR_TARGET_VERTEX, "labe") && _IsAttrNotFound(G, GRAPH_ATTR_TARGET_VERTEX, "labels") &&
                       _IsAttrNotFound(G, GRAPH_ATTR_TARGET_VERTEX, "Label"),
                   "gp_FindAttrKey() did not succeed with a NULL key for a name that no attribute has.");
    _CHECK_QUIETLY(gp_FindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "label", &vertexKey) == OK && vertexKey != NULL &&
                       gp_FindAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "label", &edgeKey) == OK && edgeKey != NULL &&
                       gp_FindAttrKey(G, GRAPH_ATTR_TARGET_GRAPH, "label", &graphKey) == OK && graphKey != NULL &&
                       vertexKey != edgeKey && edgeKey != graphKey,
                   "gp_FindAttrKey() did not find the three attributes of one name as three keys.");

    // gp_GetAttrType()
    _CHECK_QUIETLY(gp_GetAttrType(NULL, &attrType) != OK && gp_GetAttrType(vertexKey, NULL) != OK,
                   "gp_GetAttrType() accepted invalid parameters.");

    // gp_GetAttrValue(), gp_SetAttrValue() and gp_ClearAttrValue()
    _CHECK_QUIETLY(gp_GetAttrValue(NULL, 1, &value) != OK && gp_GetAttrValue(vertexKey, 1, NULL) != OK &&
                       gp_SetAttrValue(NULL, 1, &value) != OK && gp_SetAttrValue(vertexKey, 1, NULL) != OK &&
                       gp_ClearAttrValue(NULL, 1) != OK,
                   "A function that gets, sets or clears a value accepted a NULL parameter.");
    _CHECK_QUIETLY(gp_GetDefaultAttrValue(NULL, &value) != OK && gp_GetDefaultAttrValue(vertexKey, NULL) != OK &&
                       gp_SetDefaultAttrValue(NULL, &value) != OK && gp_SetDefaultAttrValue(vertexKey, NULL) != OK &&
                       gp_ClearDefaultAttrValue(NULL) != OK,
                   "A function that gets, sets or clears a default accepted a NULL parameter.");

    // The vertex bounds: no negative index, no virtual vertex
    _CHECK_QUIETLY(gp_GetAttrValue(vertexKey, -1, &value) != OK && gp_GetAttrValue(vertexKey, N + 1, &value) != OK &&
                       gp_GetAttrValue(vertexKey, 2 * N, &value) != OK &&
                       gp_SetAttrValue(vertexKey, -1, &value) != OK && gp_SetAttrValue(vertexKey, N + 1, &value) != OK &&
                       gp_ClearAttrValue(vertexKey, -1) != OK && gp_ClearAttrValue(vertexKey, N + 1) != OK,
                   "A vertex attribute value was reached with an index that is not of a vertex.");
    _CHECK_QUIETLY(gp_GetAttrValue(vertexKey, N, &value) == OK && gp_SetAttrValue(vertexKey, N, &value) == OK &&
                       gp_ClearAttrValue(vertexKey, N) == OK && gp_GetAttrValue(vertexKey, 0, &value) == OK,
                   "The value of the last vertex or the default was refused.");

    // The edge bounds: no negative index, and no edge that is not in use,
    // such as the sixteenth edge of the Petersen graph
    _CHECK_QUIETLY(gp_GetAttrValue(edgeKey, -1, &value) != OK && gp_GetAttrValue(edgeKey, -2, &value) != OK &&
                       gp_GetAttrValue(edgeKey, edgeBound, &value) != OK && gp_GetAttrValue(edgeKey, edgeBound + 1, &value) != OK &&
                       gp_SetAttrValue(edgeKey, -1, &value) != OK && gp_SetAttrValue(edgeKey, edgeBound, &value) != OK &&
                       gp_ClearAttrValue(edgeKey, -1) != OK && gp_ClearAttrValue(edgeKey, edgeBound + 1) != OK,
                   "An edge attribute value was reached with an index that is not of an edge in use.");
    // Edge record 1 reads the default, as record 0 does, but only index 0
    // sets and clears it
    value = 3;
    _CHECK_QUIETLY(gp_SetDefaultAttrValue(edgeKey, &value) == OK && (value = 4) == 4 &&
                       gp_SetAttrValue(edgeKey, 1, &value) != OK && gp_ClearAttrValue(edgeKey, 1) != OK &&
                       gp_GetAttrValue(edgeKey, 1, &value) == OK && value == 3 &&
                       gp_ClearAttrValue(edgeKey, 0) == OK && gp_GetAttrValue(edgeKey, 0, &value) == OK && value == 0,
                   "The default of an edge attribute was set or cleared through edge record 1, or not read through it.");
    _CHECK_QUIETLY(gp_GetAttrValue(edgeKey, lastEdge, &value) == OK && gp_SetAttrValue(edgeKey, lastEdge + 1, &value) == OK &&
                       gp_ClearAttrValue(edgeKey, lastEdge) == OK &&
                       gp_GetAttrValue(edgeKey, 0, &value) == OK && gp_GetAttrValue(edgeKey, 1, &value) == OK,
                   "The value of the last edge or the default was refused.");

    // The graph has one value, at index 1
    _CHECK_QUIETLY(gp_GetAttrValue(graphKey, 2, &pName) != OK && gp_GetAttrValue(graphKey, -1, &pName) != OK &&
                       gp_SetAttrValue(graphKey, 2, &pName) != OK && gp_ClearAttrValue(graphKey, 2) != OK,
                   "A graph attribute value was reached with an index other than 0 and 1.");

    // A deleted edge within the bounds of the edges is a hole, not in use
    _CHECK_QUIETLY(gp_DeleteEdge(G, firstEdge + 2) == OK &&
                       gp_GetAttrValue(edgeKey, firstEdge + 2, &value) != OK && gp_GetAttrValue(edgeKey, firstEdge + 3, &value) != OK &&
                       gp_SetAttrValue(edgeKey, firstEdge + 2, &value) != OK && gp_SetAttrValue(edgeKey, firstEdge + 3, &value) != OK &&
                       gp_ClearAttrValue(edgeKey, firstEdge + 2) != OK && gp_ClearAttrValue(edgeKey, firstEdge + 3) != OK,
                   "An edge attribute value was reached through an edge record of a deleted edge.");

    // gp_ClearAllAttrValues()
    _CHECK_QUIETLY(gp_ClearAllAttrValues(NULL, GRAPH_ATTR_TARGET_VERTEX, 1) != OK &&
                       gp_ClearAllAttrValues(G, 0, 1) != OK &&
                       gp_ClearAllAttrValues(G, GRAPH_ATTR_TARGET_VERTEX, 0) != OK &&
                       gp_ClearAllAttrValues(G, GRAPH_ATTR_TARGET_VERTEX, N + 1) != OK &&
                       gp_ClearAllAttrValues(G, GRAPH_ATTR_TARGET_EDGE, 0) != OK &&
                       gp_ClearAllAttrValues(G, GRAPH_ATTR_TARGET_EDGE, 1) != OK &&
                       gp_ClearAllAttrValues(G, GRAPH_ATTR_TARGET_EDGE, firstEdge + 2) != OK &&
                       gp_ClearAllAttrValues(G, GRAPH_ATTR_TARGET_EDGE, edgeBound) != OK &&
                       gp_ClearAllAttrValues(G, GRAPH_ATTR_TARGET_GRAPH, 0) != OK &&
                       gp_ClearAllAttrValues(G, GRAPH_ATTR_TARGET_GRAPH, 2) != OK,
                   "gp_ClearAllAttrValues() accepted invalid parameters.");
    _CHECK_QUIETLY(gp_ClearAllAttrValues(G, GRAPH_ATTR_TARGET_VERTEX, N) == OK &&
                       gp_ClearAllAttrValues(G, GRAPH_ATTR_TARGET_EDGE, lastEdge + 1) == OK &&
                       gp_ClearAllAttrValues(G, GRAPH_ATTR_TARGET_GRAPH, 1) == OK,
                   "gp_ClearAllAttrValues() refused a vertex, an edge in use or the graph.");

    // The index is checked when the target has no attributes as well: H has none
    _CHECK_QUIETLY(gp_ClearAllAttrValues(H, GRAPH_ATTR_TARGET_VERTEX, N + 1) != OK &&
                       gp_ClearAllAttrValues(H, GRAPH_ATTR_TARGET_VERTEX, 0) != OK &&
                       gp_ClearAllAttrValues(H, GRAPH_ATTR_TARGET_EDGE, edgeBound) != OK &&
                       gp_ClearAllAttrValues(H, GRAPH_ATTR_TARGET_EDGE, 1) != OK &&
                       gp_ClearAllAttrValues(H, GRAPH_ATTR_TARGET_GRAPH, 2) != OK &&
                       gp_SwapAllAttrValues(H, GRAPH_ATTR_TARGET_VERTEX, 1, N + 1) != OK &&
                       gp_SwapAllAttrValues(H, GRAPH_ATTR_TARGET_EDGE, firstEdge, edgeBound) != OK &&
                       gp_SwapAllAttrValues(H, GRAPH_ATTR_TARGET_GRAPH, 1, 2) != OK,
                   "A function for all attributes of a target accepted an invalid index in a graph without attributes.");
    _CHECK_QUIETLY(gp_ClearAllAttrValues(H, GRAPH_ATTR_TARGET_VERTEX, N) == OK &&
                       gp_ClearAllAttrValues(H, GRAPH_ATTR_TARGET_EDGE, lastEdge) == OK &&
                       gp_ClearAllAttrValues(H, GRAPH_ATTR_TARGET_GRAPH, 1) == OK &&
                       gp_SwapAllAttrValues(H, GRAPH_ATTR_TARGET_VERTEX, 1, N) == OK &&
                       gp_SwapAllAttrValues(H, GRAPH_ATTR_TARGET_EDGE, firstEdge, lastEdge + 1) == OK,
                   "A function for all attributes of a target refused a valid index in a graph without attributes.");

    // gp_SwapAttrValues() and gp_SwapAllAttrValues()
    _CHECK_QUIETLY(gp_SwapAttrValues(NULL, 1, 2) != OK && gp_SwapAttrValues(vertexKey, 0, 1) != OK &&
                       gp_SwapAttrValues(vertexKey, 1, 0) != OK && gp_SwapAttrValues(vertexKey, 1, N + 1) != OK &&
                       gp_SwapAttrValues(edgeKey, firstEdge, edgeBound) != OK && gp_SwapAttrValues(edgeKey, 1, firstEdge) != OK &&
                       gp_SwapAttrValues(graphKey, 1, 2) != OK,
                   "gp_SwapAttrValues() accepted invalid parameters.");
    _CHECK_QUIETLY(gp_SwapAllAttrValues(NULL, GRAPH_ATTR_TARGET_VERTEX, 1, 2) != OK &&
                       gp_SwapAllAttrValues(G, 0, 1, 2) != OK &&
                       gp_SwapAllAttrValues(G, GRAPH_ATTR_TARGET_VERTEX, 1, 1) != OK &&
                       gp_SwapAllAttrValues(G, GRAPH_ATTR_TARGET_VERTEX, 0, 1) != OK &&
                       gp_SwapAllAttrValues(G, GRAPH_ATTR_TARGET_EDGE, firstEdge, firstEdge + 1) != OK &&
                       gp_SwapAllAttrValues(G, GRAPH_ATTR_TARGET_EDGE, firstEdge, edgeBound) != OK &&
                       gp_SwapAllAttrValues(G, GRAPH_ATTR_TARGET_GRAPH, 1, 1) != OK,
                   "gp_SwapAllAttrValues() accepted invalid parameters.");
    _CHECK_QUIETLY(gp_SwapAllAttrValues(G, GRAPH_ATTR_TARGET_VERTEX, 1, N) == OK &&
                       gp_SwapAllAttrValues(G, GRAPH_ATTR_TARGET_EDGE, firstEdge, firstEdge + 2) == OK,
                   "gp_SwapAllAttrValues() refused two vertices, or an edge and a hole.");

    // gp_EnsureCapacityOfAttrKeys() and gp_EnsureCapacityOfAttrKey(). A key
    // is refused by a graph that it does not belong to.
    _CHECK_QUIETLY(gp_EnsureCapacityOfAttrKeys(NULL, GRAPH_ATTR_TARGET_VERTEX, N, FALSE) != OK &&
                       gp_EnsureCapacityOfAttrKeys(G, 0, N, FALSE) != OK &&
                       gp_EnsureCapacityOfAttrKeys(G, GRAPH_ATTR_TARGET_VERTEX, -1, FALSE) != OK &&
                       gp_EnsureCapacityOfAttrKey(NULL, vertexKey, N, FALSE) != OK &&
                       gp_EnsureCapacityOfAttrKey(G, NULL, N, FALSE) != OK &&
                       gp_EnsureCapacityOfAttrKey(G, vertexKey, -1, FALSE) != OK &&
                       gp_EnsureCapacityOfAttrKey(H, vertexKey, N, FALSE) != OK,
                   "A function that ensures the capacity of attributes accepted invalid parameters.");

    // The arrays hold one element more than the capacity, so INT_MAX is refused
    _CHECK_QUIETLY(gp_EnsureCapacityOfAttrKeys(G, GRAPH_ATTR_TARGET_VERTEX, INT_MAX, FALSE) != OK &&
                       gp_EnsureCapacityOfAttrKeys(H, GRAPH_ATTR_TARGET_VERTEX, INT_MAX, FALSE) != OK &&
                       gp_EnsureCapacityOfAttrKey(G, vertexKey, INT_MAX, FALSE) != OK &&
                       vertexKey->attrArrayCapacity == N,
                   "A function that ensures the capacity of attributes accepted a capacity of INT_MAX.");

    // gp_DuplicateAttrKey() and gp_DuplicateAllAttrKeys(). A duplicated key
    // is in no graph, so no value can be reached through it.
    _CHECK_QUIETLY(gp_DuplicateAttrKey(NULL, &orphanKey) != OK && orphanKey == NULL &&
                       gp_DuplicateAttrKey(vertexKey, NULL) != OK &&
                       gp_DuplicateAllAttrKeys(NULL, G) != OK && gp_DuplicateAllAttrKeys(G, NULL) != OK,
                   "A function that duplicates attributes accepted invalid parameters.");
    _CHECK_QUIETLY(gp_DuplicateAttrKey(vertexKey, &orphanKey) == OK && orphanKey != NULL &&
                       orphanKey->owner == NULL && orphanKey->prev == NULL && orphanKey->next == NULL &&
                       gp_GetAttrValue(orphanKey, 1, &value) != OK && gp_SetAttrValue(orphanKey, 0, &value) != OK &&
                       gp_ClearAttrValue(orphanKey, 1) != OK && gp_SwapAttrValues(orphanKey, 1, 2) != OK,
                   "A duplicated key is not an orphan, or a value was reached through it.");

    // gp_FreeAttrKey() returns without effect when there is no key
    gp_FreeAttrKey(NULL);
    if (orphanKey != NULL)
        gp_FreeAttrKey(&orphanKey);
    gp_FreeAttrKey(&orphanKey);
    _CHECK_QUIETLY(orphanKey == NULL, "gp_FreeAttrKey() did not set the pointer to the key to NULL.");

    // gp_DeleteAttrKey() and gp_DeleteAllAttrKeys()
    _CHECK_QUIETLY(gp_DeleteAttrKey(NULL, GRAPH_ATTR_TARGET_VERTEX, "label") != OK &&
                       gp_DeleteAttrKey(G, 0, "label") != OK &&
                       gp_DeleteAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, NULL) != OK &&
                       gp_DeleteAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "weight") != OK &&
                       gp_DeleteAllAttrKeys(NULL) != OK,
                   "A function that deletes attributes accepted invalid parameters.");

    // gp_CopyAdjacencyLists() copies structure only, so it refuses a
    // destination that has attributes, and accepts a source that has them
    _CHECK_QUIETLY(gp_CopyAdjacencyLists(G, H) != OK, "gp_CopyAdjacencyLists() accepted a destination graph that has attributes.");
    _CHECK_QUIETLY(gp_CopyAdjacencyLists(H, G) == OK && gp_GetM(H) == gp_GetM(G),
                   "gp_CopyAdjacencyLists() refused a destination graph without attributes.");
    _CHECK_QUIETLY(gp_DeleteAllAttrKeys(G) == OK && gp_CopyAdjacencyLists(G, H) == OK,
                   "gp_CopyAdjacencyLists() refused a destination graph whose attributes were deleted.");

    for (int attrTarget = GRAPH_ATTR_TARGET_VERTEX; attrTarget <= GRAPH_ATTR_TARGET_GRAPH; ++attrTarget)
    {
        _CHECK_QUIETLY(gp_CreateAttrKey(G, attrTarget, "only", GRAPH_ATTR_TYPE_INT, NULL) == OK &&
                           gp_CopyAdjacencyLists(G, H) != OK &&
                           gp_DeleteAttrKey(G, attrTarget, "only") == OK && gp_CopyAdjacencyLists(G, H) == OK,
                       "gp_CopyAdjacencyLists() accepted a destination graph that has an attribute of one target only.");
    }

    gp_SetQuietMode(quietModeCache);

    gp_Free(&G);
    gp_Free(&H);

    if (failure != NULL)
    {
        gp_ErrorMessage("%s", failure);
        return NOTOK;
    }

    return OK;
}

/****************************************************************************
 runAttributeKeyListTest()

 Keys are listed in the order in which they are created, and the list
 stays whole when the first, a middle, the last and the only key are
 deleted.
 ****************************************************************************/

static int runAttributeKeyListTest(void)
{
    static const char *const names[5] = {"a", "b", "c", "d", "e"};
    int Result = OK;
    graphAttrKeyP head = NULL, attrKey = NULL;
    graphP G = gp_New();

    gp_Message("Testing the list of attribute keys.");

    if (G == NULL)
    {
        gp_ErrorMessage("Unable to create a graph.");
        return NOTOK;
    }

    for (int i = 0; Result == OK && i < 5; ++i)
    {
        _CHECK(gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_EDGE, names[i], GRAPH_ATTR_TYPE_INT, NULL) == OK,
               "Unable to create an edge attribute.");
    }

    // The order of creation, forward and backward
    head = attrKey = theGraphAttrKeys(G)[GRAPH_ATTR_TARGET_EDGE];
    for (int i = 0; Result == OK && i < 5; ++i, attrKey = attrKey->next)
    {
        _CHECK(attrKey != NULL && strcmp(attrKey->attrName, names[i]) == 0 && attrKey->owner == G &&
                   attrKey->next->prev == attrKey,
               "The keys are not listed in the order in which they were created.");
    }
    _CHECK(attrKey == head, "The list of keys is not circular.");

    // Delete a middle key, the last key and the first key: b, d remain
    _CHECK(gp_DeleteAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "c") == OK &&
               gp_DeleteAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "e") == OK &&
               gp_DeleteAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "a") == OK,
           "Unable to delete a middle key, the last key and the first key.");

    head = Result == OK ? theGraphAttrKeys(G)[GRAPH_ATTR_TARGET_EDGE] : NULL;
    _CHECK(head != NULL && strcmp(head->attrName, "b") == 0 && strcmp(head->next->attrName, "d") == 0 &&
               head->next->next == head && head->prev == head->next && head->next->prev == head,
           "The list of keys is not the two keys that were not deleted.");

    _CHECK(_IsAttrNotFound(G, GRAPH_ATTR_TARGET_EDGE, "a") && _IsAttrNotFound(G, GRAPH_ATTR_TARGET_EDGE, "c") &&
               _IsAttrNotFound(G, GRAPH_ATTR_TARGET_EDGE, "e"),
           "A deleted key was found.");

    // A key created now is the last one, and the lists of the other targets
    // have not been touched
    _CHECK(gp_CreateAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "a", GRAPH_ATTR_TYPE_INT, NULL) == OK &&
               strcmp(head->prev->attrName, "a") == 0 && head->prev->next == head &&
               theGraphAttrKeys(G)[GRAPH_ATTR_TARGET_VERTEX] == NULL && theGraphAttrKeys(G)[GRAPH_ATTR_TARGET_GRAPH] == NULL,
           "A new key was not added as the last key of its own list.");

    // Delete down to the only key, then that one
    _CHECK(gp_DeleteAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "b") == OK && gp_DeleteAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "a") == OK,
           "Unable to delete keys down to the only one.");

    head = Result == OK ? theGraphAttrKeys(G)[GRAPH_ATTR_TARGET_EDGE] : NULL;
    _CHECK(head != NULL && strcmp(head->attrName, "d") == 0 && head->next == head && head->prev == head,
           "The only key left is not a list of one.");

    _CHECK(gp_DeleteAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "d") == OK && theGraphAttrKeys(G)[GRAPH_ATTR_TARGET_EDGE] == NULL,
           "The list is not empty after its only key was deleted.");

    _CHECK(gp_DeleteAllAttrKeys(G) == OK, "Unable to delete all attributes of a graph that has none.");

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runUnsetAndExplicitValuesTest()

 A value that was set to 0, to FALSE or to NULL is a set value and is
 not replaced by the default; a value that was cleared is.
 ****************************************************************************/

static int runUnsetAndExplicitValuesTest(void)
{
    int Result = OK, intDefault = 5, boolDefault = TRUE, intValue = 0, boolValue = 2;
    char *nullString = NULL, *value = NULL;
    graphAttrKeyP intKey = NULL, boolKey = NULL, stringKey = NULL;
    graphP G = NULL;

    gp_Message("Testing values that are set to zero, set and then cleared, and never set.");

    if ((G = _ReadPetersen()) == NULL)
        return NOTOK;

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "count", GRAPH_ATTR_TYPE_INT, &intDefault, &intKey) == OK &&
               _CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "flag", GRAPH_ATTR_TYPE_BOOLEAN, &boolDefault, &boolKey) == OK &&
               _CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "note", GRAPH_ATTR_TYPE_STRING, "none", &stringKey) == OK,
           "Unable to create vertex attributes with defaults.");

    // Never set: the defaults
    _CHECK(gp_GetAttrValue(intKey, 1, &intValue) == OK && intValue == 5 &&
               gp_GetAttrValue(boolKey, 1, &boolValue) == OK && boolValue == TRUE &&
               gp_GetAttrValue(stringKey, 1, &value) == OK && value != NULL && strcmp(value, "none") == 0,
           "A value that was never set is not the default.");

    // Set to zero, FALSE and NULL: those, not the defaults
    intValue = 0;
    boolValue = FALSE;
    _CHECK(gp_SetAttrValue(intKey, 1, &intValue) == OK && gp_SetAttrValue(boolKey, 1, &boolValue) == OK &&
               gp_SetAttrValue(stringKey, 1, &nullString) == OK,
           "Unable to set values to 0, FALSE and NULL.");

    intValue = boolValue = -1;
    _CHECK(gp_GetAttrValue(intKey, 1, &intValue) == OK && intValue == 0 &&
               gp_GetAttrValue(boolKey, 1, &boolValue) == OK && boolValue == FALSE &&
               gp_GetAttrValue(stringKey, 1, &value) == OK && value == NULL,
           "A value that was set to 0, FALSE or NULL was replaced by the default.");

    // A boolean is TRUE for any value other than 0
    boolValue = 7;
    _CHECK(gp_SetAttrValue(boolKey, 2, &boolValue) == OK && gp_GetAttrValue(boolKey, 2, &boolValue) == OK && boolValue == TRUE,
           "A boolean set to a value other than 0 is not TRUE.");

    // Cleared: the defaults again, and clearing twice is no error
    _CHECK(gp_ClearAttrValue(intKey, 1) == OK && gp_ClearAttrValue(intKey, 1) == OK &&
               gp_ClearAttrValue(boolKey, 1) == OK && gp_ClearAttrValue(stringKey, 1) == OK,
           "Unable to clear values.");

    _CHECK(gp_GetAttrValue(intKey, 1, &intValue) == OK && intValue == 5 &&
               gp_GetAttrValue(boolKey, 1, &boolValue) == OK && boolValue == TRUE &&
               gp_GetAttrValue(stringKey, 1, &value) == OK && value != NULL && strcmp(value, "none") == 0,
           "A value that was cleared is not the default.");

    // Cleared defaults: 0, FALSE and NULL for the values that are not set,
    // and the values that are set are not affected
    intValue = 3;
    _CHECK(gp_SetAttrValue(intKey, 2, &intValue) == OK &&
               gp_ClearDefaultAttrValue(intKey) == OK && gp_ClearDefaultAttrValue(boolKey) == OK &&
               gp_ClearDefaultAttrValue(stringKey) == OK && gp_ClearDefaultAttrValue(stringKey) == OK,
           "Unable to clear defaults.");

    _CHECK(gp_GetAttrValue(intKey, 1, &intValue) == OK && intValue == 0 &&
               gp_GetAttrValue(boolKey, 1, &boolValue) == OK && boolValue == FALSE &&
               gp_GetAttrValue(stringKey, 1, &value) == OK && value == NULL &&
               gp_GetDefaultAttrValue(stringKey, &value) == OK && value == NULL &&
               gp_GetAttrValue(intKey, 2, &intValue) == OK && intValue == 3 &&
               gp_GetAttrValue(boolKey, 2, &boolValue) == OK && boolValue == TRUE,
           "Clearing the defaults did not give 0, FALSE and NULL for unset values, or changed a set value.");

    // Values of two vertices are exchanged together with whether they are set
    _CHECK(gp_SwapAllAttrValues(G, GRAPH_ATTR_TARGET_VERTEX, 2, 3) == OK &&
               intKey->isSet[2] == FALSE && intKey->isSet[3] == TRUE &&
               gp_GetAttrValue(intKey, 3, &intValue) == OK && intValue == 3 &&
               gp_GetAttrValue(boolKey, 3, &boolValue) == OK && boolValue == TRUE && boolKey->isSet[2] == FALSE,
           "The values of two vertices were not exchanged together with whether they are set.");

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runStringOwnershipTest()

 The string that the getter gives belongs to the graph, and it can be
 passed back to the setter of the same value, which a sanitizer shows
 to be safe only if the copy is made before the old string is freed.
 The name of an attribute is a copy as well.
 ****************************************************************************/

static int runStringOwnershipTest(void)
{
    int Result = OK;
    static const char originalText[] = "a note that is long enough to be allocated";
    char name[] = "note", text[] = "a note that is long enough to be allocated";
    char *pText = text, *value = NULL, *tail = NULL;
    graphAttrKeyP noteKey = NULL;
    graphP G = NULL;

    gp_Message("Testing the ownership of string values and of attribute names.");

    if ((G = _ReadPetersen()) == NULL)
        return NOTOK;

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, name, GRAPH_ATTR_TYPE_STRING, text, &noteKey) == OK,
           "Unable to create and find a string attribute of vertices.");

    // The buffers the name and the default came from can change
    name[0] = 'v';
    text[0] = 'A';
    _CHECK(_IsAttrNotFound(G, GRAPH_ATTR_TARGET_VERTEX, name) && strcmp(noteKey->attrName, "note") == 0 &&
               gp_GetDefaultAttrValue(noteKey, &value) == OK && value != NULL && strcmp(value, originalText) == 0,
           "The name or the default of an attribute is not a copy of the string that was given.");

    // Set a value, then set it to itself and to a part of itself
    _CHECK(gp_SetAttrValue(noteKey, 1, &pText) == OK && gp_GetAttrValue(noteKey, 1, &value) == OK && value != NULL,
           "Unable to set and get a string value.");

    _CHECK(gp_SetAttrValue(noteKey, 1, &value) == OK && gp_GetAttrValue(noteKey, 1, &value) == OK &&
               value != NULL && strcmp(value, text) == 0,
           "A string value was not kept when it was set to the string the getter gave.");

    tail = Result == OK ? value + 2 : NULL;
    _CHECK(gp_SetAttrValue(noteKey, 1, &tail) == OK && gp_GetAttrValue(noteKey, 1, &value) == OK &&
               value != NULL && strcmp(value, text + 2) == 0,
           "A string value was not set to a part of the string the getter gave.");

    // The same for the default
    _CHECK(gp_GetDefaultAttrValue(noteKey, &value) == OK && gp_SetDefaultAttrValue(noteKey, &value) == OK &&
               gp_GetDefaultAttrValue(noteKey, &value) == OK && value != NULL && strcmp(value, originalText) == 0,
           "The default was not kept when it was set to the string the getter gave.");

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runCopyIntoLargerGraphTest()

 gp_CopyGraph() does not reduce the edge capacity of its destination,
 so the edge attributes that are copied must get the capacity of the
 destination, or an edge added beyond the capacity of the source could
 have no value.
 ****************************************************************************/

static int runCopyIntoLargerGraphTest(void)
{
    int Result = OK, weight = 4, e = NIL;
    graphAttrKeyP weightKey = NULL, staleKey = NULL, copiedKey = NULL;
    graphP G = NULL, G2 = gp_New();

    gp_Message("Testing the copying of attributes into a graph with a greater edge capacity.");

    if ((G = _ReadPetersen()) == NULL || G2 == NULL)
    {
        gp_ErrorMessage("Unable to create the two graphs.");
        gp_Free(&G);
        gp_Free(&G2);
        return NOTOK;
    }

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "weight", GRAPH_ATTR_TYPE_INT, NULL, &weightKey) == OK &&
               gp_SetAttrValue(weightKey, gp_UpperBoundEdges(G) - 1, &weight) == OK,
           "Unable to create an edge attribute and set the value of the last edge.");

    // The destination has an edge capacity of 40 and attributes of its own,
    // which the copy replaces
    _CHECK(gp_EnsureEdgeCapacity(G2, 40) == OK && gp_EnsureVertexCapacity(G2, 10) == OK &&
               _CreateAndFindAttrKey(G2, GRAPH_ATTR_TARGET_EDGE, "stale", GRAPH_ATTR_TYPE_STRING, "stale", &staleKey) == OK &&
               _CreateAndFindAttrKey(G2, GRAPH_ATTR_TARGET_GRAPH, "stale", GRAPH_ATTR_TYPE_STRING, "stale", &staleKey) == OK,
           "Unable to make a destination graph with a greater edge capacity and attributes of its own.");

    _CHECK(gp_CopyGraph(G2, G) == OK, "Unable to copy the graph.");

    _CHECK(_IsAttrNotFound(G2, GRAPH_ATTR_TARGET_EDGE, "stale") && _IsAttrNotFound(G2, GRAPH_ATTR_TARGET_GRAPH, "stale") &&
               gp_FindAttrKey(G2, GRAPH_ATTR_TARGET_EDGE, "weight", &copiedKey) == OK && copiedKey != NULL,
           "The destination does not have exactly the attributes of the source after the copy.");

    _CHECK(G2->edgeCapacity == 40 && copiedKey->attrArrayCapacity == 40 && weightKey->attrArrayCapacity == 30,
           "The copied edge attribute does not have the edge capacity of the destination.");

    // Fill the destination up to the edge capacity of the source and beyond
    weight = 0;
    _CHECK(gp_GetAttrValue(copiedKey, gp_UpperBoundEdges(G2) - 2, &weight) == OK && weight == 4,
           "The copy does not have the value of the last edge.");

    for (int i = 0; Result == OK && gp_GetM(G2) < 32; ++i)
    {
        _CHECK(gp_AddEdge(G2, 1 + i % 10, 0, 1 + (i + 3) % 10, 0) == OK, "Unable to add an edge to the copy.");
    }

    e = Result == OK ? gp_UpperBoundEdges(G2) - 2 : NIL;
    weight = 6;
    _CHECK(e / 2 == 32 && gp_SetAttrValue(copiedKey, e, &weight) == OK && (weight = -1) == -1 &&
               gp_GetAttrValue(copiedKey, e + 1, &weight) == OK && weight == 6,
           "Unable to set the value of an edge added beyond the edge capacity of the source.");

    gp_Free(&G);
    gp_Free(&G2);

    return Result;
}

/****************************************************************************
 runEdgeHoleReuseTest()

 The values of a deleted edge do not pass to the edge that is then added
 into its place in the edge array.
 ****************************************************************************/

static int runEdgeHoleReuseTest(void)
{
    int Result = OK, weight = 8, e = NIL, u = NIL, v = NIL;
    char *value = NULL;
    graphAttrKeyP weightKey = NULL, labelKey = NULL;
    graphP G = NULL;

    gp_Message("Testing that an edge added into the place of a deleted edge has no values.");

    if ((G = _ReadPetersen()) == NULL)
        return NOTOK;

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "weight", GRAPH_ATTR_TYPE_INT, NULL, &weightKey) == OK &&
               _CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "label", GRAPH_ATTR_TYPE_STRING, NULL, &labelKey) == OK,
           "Unable to create two edge attributes.");

    e = gp_LowerBoundEdges(G) + 6;
    u = gp_GetNeighbor(G, gp_GetTwin(G, e));
    v = gp_GetNeighbor(G, e);

    _CHECK(gp_SetAttrValue(weightKey, e, &weight) == OK && _SetLabel(labelKey, e, "Edge", e / 2) == OK,
           "Unable to set the values of an edge.");

    _CHECK(gp_DeleteEdge(G, e) == OK && G->numEdgeHoles == 1 &&
               weightKey->isSet[e / 2] == FALSE && labelKey->isSet[e / 2] == FALSE && labelKey->attrValues.stringValues[e / 2] == NULL,
           "The values of an edge were not cleared when the edge was deleted.");

    _CHECK(gp_AddEdge(G, u, 0, v, 0) == OK && G->numEdgeHoles == 0 && gp_EdgeInUse(G, e),
           "The edge that was added did not take the place of the deleted edge.");

    weight = -1;
    _CHECK(gp_GetAttrValue(weightKey, e, &weight) == OK && weight == 0 &&
               gp_GetAttrValue(labelKey, e + 1, &value) == OK && value == NULL,
           "The edge that was added has the values of the edge that was deleted.");

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runLoopEdgeCompactionTest()

 The edge storage compaction puts a loop edge back by another path than
 an ordinary edge, and the values of the loop must move with it too.
 ****************************************************************************/

static int runLoopEdgeCompactionTest(void)
{
    int Result = OK, loopSlot = 0;
    graphAttrKeyP labelKey = NULL;
    graphP G = gp_New();

    gp_Message("Testing attributes of a loop edge through edge storage compaction.");

    if (G == NULL)
    {
        gp_ErrorMessage("Unable to create a graph.");
        return NOTOK;
    }

    // A path 1-2-3-4 and then a loop on vertex 2, which is the last edge
    _CHECK(gp_EnsureVertexCapacity(G, 4) == OK &&
               gp_AddEdge(G, 1, 0, 2, 0) == OK && gp_AddEdge(G, 2, 0, 3, 0) == OK && gp_AddEdge(G, 3, 0, 4, 0) == OK &&
               gp_AddEdge(G, 2, 0, 2, 0) == OK,
           "Unable to make a path and a loop.");

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "label", GRAPH_ATTR_TYPE_STRING, "Edge 0", &labelKey) == OK &&
               _LabelAllEdges(G, labelKey) == OK,
           "Unable to label the edges.");

    loopSlot = Result == OK ? (gp_UpperBoundEdges(G) - 2) / 2 : 0;

    // Delete the first edge, then compact: the loop moves into its place
    _CHECK(gp_DeleteEdge(G, gp_LowerBoundEdges(G)) == OK && _CompactEdgeStorage(G) == OK &&
               G->numEdgeHoles == 0 && gp_GetM(G) == 3,
           "Unable to delete the first edge and compact the edge storage.");

    _CHECK(gp_GetNeighbor(G, gp_LowerBoundEdges(G)) == 2 && gp_GetNeighbor(G, gp_LowerBoundEdges(G) + 1) == 2,
           "The loop was not moved into the place of the deleted edge.");

    _CHECK(_HasLabel(labelKey, gp_LowerBoundEdges(G), "Edge", loopSlot) &&
               _HasLabel(labelKey, gp_LowerBoundEdges(G) + 1, "Edge", loopSlot) &&
               labelKey->isSet[loopSlot] == FALSE && labelKey->attrValues.stringValues[loopSlot] == NULL,
           "The label of the loop did not move with the loop.");

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runDirectedDFSOfSortedGraphTest()

 A directed depth first search stores discovery times in the index
 members of the vertices. In a graph that is sorted by depth first
 index those members are the positions the vertices came from, which
 the attributes of vertices are found by. So the search puts the
 vertices back in their original order first, and afterwards each
 vertex still has its own attribute values.
 ****************************************************************************/

static int runDirectedDFSOfSortedGraphTest(void)
{
    static const int edges[6][2] = {{1, 3}, {1, 6}, {3, 5}, {3, 7}, {6, 2}, {6, 4}};
    int Result = OK, degree = 0;
    graphAttrKeyP labelKey = NULL, degreeKey = NULL;
    graphP G = gp_New();

    gp_Message("Testing attributes of vertices through a directed depth first search of a sorted graph.");

    if (G == NULL)
    {
        gp_ErrorMessage("Unable to create a graph.");
        return NOTOK;
    }

    _CHECK(gp_EnsureVertexCapacity(G, 7) == OK, "Unable to establish a vertex capacity of 7.");

    for (int i = 0; Result == OK && i < 6; ++i)
    {
        _CHECK(gp_AddEdge(G, edges[i][0], 0, edges[i][1], 0) == OK, "Unable to add an edge of the tree.");
    }

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "label", GRAPH_ATTR_TYPE_STRING, NULL, &labelKey) == OK &&
               _CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_VERTEX, "degree", GRAPH_ATTR_TYPE_INT, NULL, &degreeKey) == OK,
           "Unable to create the label and degree attributes of vertices.");

    for (int v = gp_LowerBoundVertices(G); Result == OK && v < gp_UpperBoundVertices(G); ++v)
    {
        degree = gp_GetVertexDegree(G, v);
        _CHECK(_SetLabel(labelKey, v, "Vertex", v) == OK && gp_SetAttrValue(degreeKey, v, &degree) == OK,
               "Unable to set the label and degree of a vertex.");
    }

    _CHECK(gp_DepthFirstSearch(G) == OK && gp_SortVertices(G) == OK && (gp_GetGraphFlags(G) & GRAPHFLAGS_SORTEDBYDFI),
           "Unable to sort the vertices by depth first index.");

    _CHECK(gp_DepthFirstSearchEx(G, DFSMODE_DIRECTED) == OK, "Unable to perform a directed depth first search of a sorted graph.");

    _CHECK(!(gp_GetGraphFlags(G) & GRAPHFLAGS_SORTEDBYDFI),
           "The graph is still marked as sorted by depth first index after a directed depth first search.");

    // The search itself was performed: the flag of a directed search is set,
    // and the first vertex was discovered first, at time 1, and each of the
    // other vertices at a later time of its own
    _CHECK((gp_GetGraphFlags(G) & GRAPHFLAGS_DFSNUMBERED_DIRECTED) && gp_GetIndex(G, gp_LowerBoundVertices(G)) == 1,
           "The directed depth first search of a sorted graph was not performed.");

    for (int v = gp_LowerBoundVertices(G) + 1; Result == OK && v < gp_UpperBoundVertices(G); ++v)
    {
        _CHECK(gp_GetIndex(G, v) > 1, "A vertex has no discovery time after a directed depth first search.");

        for (int w = gp_LowerBoundVertices(G); Result == OK && w < v; ++w)
        {
            _CHECK(gp_GetIndex(G, w) != gp_GetIndex(G, v), "Two vertices have the same discovery time.");
        }
    }

    for (int v = gp_LowerBoundVertices(G); Result == OK && v < gp_UpperBoundVertices(G); ++v)
    {
        _CHECK(_HasLabel(labelKey, v, "Vertex", v), "A vertex does not have its label after a directed depth first search.");

        _CHECK(gp_GetAttrValue(degreeKey, v, &degree) == OK && degree == gp_GetVertexDegree(G, v),
               "A vertex does not have its own degree attribute after a directed depth first search.");
    }

    for (int i = 0; Result == OK && i < 6; ++i)
    {
        _CHECK(gp_IsNeighbor(G, edges[i][0], edges[i][1]), "The vertices are not back in their original order.");
    }

    gp_Free(&G);

    return Result;
}

/****************************************************************************
 runCapacityBeforeVertexCapacityTest()

 Before the vertex capacity is established, gp_EnsureEdgeCapacity() only
 records the edge capacity that is wanted. An edge attribute created
 before that has room for its default only, and one created after has
 room for that many edges; once the vertex capacity is established both
 have the edge capacity of the graph.
 ****************************************************************************/

static int runCapacityBeforeVertexCapacityTest(void)
{
    int Result = OK, weight = 2;
    graphAttrKeyP earlyKey = NULL, lateKey = NULL;
    graphP G = gp_New();

    gp_Message("Testing attributes created before the vertex capacity is established.");

    if (G == NULL)
    {
        gp_ErrorMessage("Unable to create a graph.");
        return NOTOK;
    }

    _CHECK(_CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "early", GRAPH_ATTR_TYPE_INT, &weight, &earlyKey) == OK &&
               earlyKey->attrArrayCapacity == 0,
           "An edge attribute created in a new graph does not have a capacity of 0.");

    // There is no vertex and no edge yet, so only the defaults are reached
    weight = -1;
    _CHECK(gp_GetAttrValue(earlyKey, 0, &weight) == OK && weight == 2,
           "The default of an attribute in a new graph is not the one that was given.");

    _CHECK(gp_EnsureEdgeCapacity(G, 50) == OK && earlyKey->attrArrayCapacity == 0 &&
               _CreateAndFindAttrKey(G, GRAPH_ATTR_TARGET_EDGE, "late", GRAPH_ATTR_TYPE_INT, NULL, &lateKey) == OK &&
               lateKey->attrArrayCapacity == 50,
           "An edge attribute created after an edge capacity was requested does not have that capacity.");

    _CHECK(gp_EnsureVertexCapacity(G, 5) == OK && G->edgeCapacity == 50 &&
               earlyKey->attrArrayCapacity == 50 && lateKey->attrArrayCapacity == 50,
           "The edge attributes do not have the edge capacity of the graph once it has vertices.");

    weight = -1;
    _CHECK(gp_AddEdge(G, 1, 0, 2, 0) == OK &&
               gp_GetAttrValue(earlyKey, gp_LowerBoundEdges(G), &weight) == OK && weight == 2 &&
               gp_GetAttrValue(lateKey, gp_LowerBoundEdges(G) + 1, &weight) == OK && weight == 0,
           "The first edge does not have the defaults of the two edge attributes.");

    // A growth of the edge capacity of a graph that has vertices keeps values
    weight = 9;
    _CHECK(gp_SetAttrValue(lateKey, gp_LowerBoundEdges(G), &weight) == OK && (weight = -1) == -1 &&
               gp_DynamicAddEdge(G, 2, 0, 3, 0) == OK && gp_EnsureEdgeCapacity(G, 80) == OK &&
               earlyKey->attrArrayCapacity == 80 && lateKey->attrArrayCapacity == 80 &&
               gp_GetAttrValue(lateKey, gp_LowerBoundEdges(G) + 1, &weight) == OK && weight == 9,
           "A value was lost or a capacity not raised when the edge capacity was increased.");

    gp_Free(&G);

    return Result;
}
