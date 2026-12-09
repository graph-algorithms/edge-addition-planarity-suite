/*
Copyright (c) 1997-2026, John M. Boyer
All rights reserved.
See the LICENSE.TXT file for licensing information.
*/

#ifndef GRAPHATTRIBUTES_PRIVATE_H
#define GRAPHATTRIBUTES_PRIVATE_H

#include "graph.private.h"
#include "graphAttributes.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /********************************************************************
     Attribute Key Structure Definition.

     One key holds the values of one named attribute of one target.

        owner: the graph that the key belongs to, or NULL for a key that
               gp_DuplicateAttrKey() made and no graph has received yet
        attrTarget: one of the GRAPH_ATTR_TARGET_* values
        attrName: the name of the attribute, a copy that the key owns
        attrType: one of the GRAPH_ATTR_TYPE_* values
        attrArrayCapacity: the arrays below have this capacity plus 1,
               because position 0 holds the default value. The capacity
               is 1 for the graph, the number of vertices for vertices,
               and the edge capacity of the graph for edges.
        isSet: TRUE or FALSE for each position, to tell a value that has
               been set from one that has not, for which a getter gives
               the default
        attrValues: the array of values, of the C type of the attribute
               type. A boolean is kept in an int, and a long in a
               long long. A string that is not NULL is owned by the key.
               Position 1 is the value of the graph, position v is the
               value of the vertex that had index v before any sorting
               by depth first index, and position e/2 is the value of
               the edge with edge records e and e^1.
        prev, next: the links of the circular list of the keys of the
               target, in which a new key is added as the last one
     ********************************************************************/

    struct graphAttrKeyStruct
    {
        graphP owner;
        int attrTarget;
        char *attrName;
        int attrType;
        int attrArrayCapacity;
        int *isSet;
        union
        {
            int *booleanValues;
            int *intValues;
            long long *longValues;
            float *floatValues;
            double *doubleValues;
            char **stringValues;
        } attrValues;
        graphAttrKeyP prev;
        graphAttrKeyP next;
    };

    // The heads of the circular lists of keys of a graph, indexed by the
    // GRAPH_ATTR_TARGET_* values. A head is NULL when the list is empty.
#define theGraphAttrKeys(theGraph) (((graphPrivateDataP)((theGraph)->privateData))->attrKeys)

    void gp_FreeAttrKey(graphAttrKeyP *pAttrKey);

    int gp_EnsureCapacityOfAttrKeys(graphP theGraph, int attrTarget, int requiredCapacity, int clearValues);
    int gp_EnsureCapacityOfAttrKey(graphP theGraph, graphAttrKeyP attrKey, int requiredCapacity, int clearValues);

    int gp_DuplicateAllAttrKeys(graphP dstGraph, graphP srcGraph);
    int gp_DuplicateAttrKey(graphAttrKeyP attrKey, graphAttrKeyP *pNewAttrKey);

    int gp_ClearAllAttrValues(graphP theGraph, int attrTarget, int index);

    int gp_SwapAttrValues(graphAttrKeyP attrKey, int indexA, int indexB);
    int gp_SwapAllAttrValues(graphP theGraph, int attrTarget, int indexA, int indexB);

#ifdef __cplusplus
}
#endif

#endif /* GRAPHATTRIBUTES_PRIVATE_H */
