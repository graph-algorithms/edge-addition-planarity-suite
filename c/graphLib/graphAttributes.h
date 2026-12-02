/*
Copyright (c) 1997-2026, John M. Boyer
All rights reserved.
See the LICENSE.TXT file for licensing information.
*/

#ifndef GRAPHATTRIBUTES_H
#define GRAPHATTRIBUTES_H

#include "graph.h"

#ifdef __cplusplus
extern "C"
{
#endif

// Standard attributes of a graph, of its vertices and of its edges.
//
// An attribute is created once, under a name, for one target: the whole
// graph, the vertices or the edges. The key that is created keeps one value
// of the attribute's type for the graph, for each vertex or for each edge,
// plus a default that a getter returns for a graph, vertex or edge whose
// value has not been set. The types are those of GraphML.
//
// The same name can be used once for each target, e.g. a "color" of
// vertices and a "color" of edges are two attributes.

// The values for the attrTarget parameter
#define GRAPH_ATTR_TARGET_VERTEX 1
#define GRAPH_ATTR_TARGET_EDGE 2
#define GRAPH_ATTR_TARGET_GRAPH 3

// The values for the attrType parameter, and the C type through which a
// value of each attribute type is passed to and from the functions below
#define GRAPH_ATTR_TYPE_BOOLEAN 1 // int, TRUE or FALSE
#define GRAPH_ATTR_TYPE_INT 2     // int
#define GRAPH_ATTR_TYPE_LONG 3    // long long
#define GRAPH_ATTR_TYPE_FLOAT 4   // float
#define GRAPH_ATTR_TYPE_DOUBLE 5  // double
#define GRAPH_ATTR_TYPE_STRING 6  // char *

        // An attribute key is obtained with gp_FindAttrKey(), and it belongs to
        // the graph: it is valid until the attribute is deleted, the graph is
        // freed, or the graph is the destination of gp_CopyGraph().
        typedef struct graphAttrKeyStruct graphAttrKeyStruct;
        typedef graphAttrKeyStruct *graphAttrKeyP;

        int gp_CreateAttrKey(graphP theGraph, int attrTarget, const char *attrName, int attrType, const void *attrDefault);
        int gp_DeleteAttrKey(graphP theGraph, int attrTarget, const char *attrName);
        int gp_DeleteAllAttrKeys(graphP theGraph);

        int gp_FindAttrKey(graphP theGraph, int attrTarget, const char *attrName, graphAttrKeyP *pKey);
        int gp_GetAttrType(graphAttrKeyP attrKey, int *pAttrType);

        // The index parameter is 0 for the default value of the attribute.
        // Otherwise it is 1 for an attribute of the graph, a vertex index for
        // an attribute of vertices, and the index of either edge record of an
        // edge in use for an attribute of edges.
        //
        // The pValue parameter is the address of a variable of the C type
        // given above for the attribute type. For a string that is the
        // address of a char *. A string that is set is copied, and a string
        // that is returned belongs to the graph: it must not be freed, and
        // it is valid until the value is set or cleared again or the key
        // ceases to be valid.
        int gp_GetAttrValue(graphAttrKeyP attrKey, int index, void *pValue);
        int gp_SetAttrValue(graphAttrKeyP attrKey, int index, void *pValue);
        int gp_ClearAttrValue(graphAttrKeyP attrKey, int index);

        int gp_GetDefaultAttrValue(graphAttrKeyP attrKey, void *pValue);
        int gp_SetDefaultAttrValue(graphAttrKeyP attrKey, void *pValue);
        int gp_ClearDefaultAttrValue(graphAttrKeyP attrKey);

#ifdef __cplusplus
}
#endif

#endif /* GRAPHATTRIBUTES_H */
