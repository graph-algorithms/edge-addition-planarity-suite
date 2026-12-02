#ifndef GRAPHLIB_H
#define GRAPHLIB_H

/*
Copyright (c) 1997-2026, John M. Boyer
All rights reserved.
See the LICENSE.TXT file for licensing information.
*/

#ifdef __cplusplus
extern "C"
{
#endif

// Basic public API declarations, such as for OK, NOTOK, and NIL
#include "lowLevelUtils/appconst.h"
// For C lib includes, get/set quiet mode, gp_ErrorMessage(), gp_Message()
#include "lowLevelUtils/apiutils.h"

// Graph structure and public API methods
#include "graph.h"

// Standard attributes of graphs, vertices and edges
#include "graphAttributes.h"

// Graph I/O public API methods and definitions
#include "io/graphIO.h"
#include "io/gp-read-iterator.h"
#include "io/gp-write-iterator.h"

// The g6 read/write iterators are deprecated and, as a future
// breaking change, will be removed in the next major release.
#include "io/g6-read-iterator.h"
#include "io/g6-write-iterator.h"
// Meanwhile, the s6 and d6 iterators remain private and are
// offered via the gp level read and write iterators
// #include "io/s6-read-iterator.h"
// #include "io/s6-write-iterator.h"
// #include "io/d6-read-iterator.h"
// #include "io/d6-write-iterator.h"

// Depth-first search public API methods and definitions
#include "graphDFSUtils.h"

// Planarity-specific public API methods and definitions
#include "planarityRelated/graphPlanarity.h"

// Public APIs for extensions to the edge addition planarity algorithm
#include "planarityRelated/graphOuterplanarity.h"
#include "planarityRelated/graphDrawPlanar.h"
#include "homeomorphSearch/graphK23Search.h"
#include "homeomorphSearch/graphK33Search.h"
#include "homeomorphSearch/graphK4Search.h"

    // This is the main location for the project and shared library version numbering.
    // Changes here must be mirrored in configure.ac
    //
    // The overall project version numbering format is major.minor.maintenance.tweak
    // Major is for an overhaul (e.g. many features, data structure change, change of backward compatibility)
    // Minor is for feature addition (e.g. a new algorithm implementation added, new interface)
    // Maintenance is for functional revision (e.g. bug fix to existing algorithm implementation)
    // Tweak is for a non-functional revision (e.g. change of build scripts or testing code, user-facing string changes)

#define GP_PROJECTVERSION_MAJOR 5
#define GP_PROJECTVERSION_MINOR 1
#define GP_PROJECTVERSION_MAINT 0
#define GP_PROJECTVERSION_TWEAK 0

    const char *gp_GetProjectVersionFull(void);

// Any change to the project version numbers should also affect the
// shared library version numbers below.
//
// See configure.ac for how to update these version numbers
#define GP_LIBPLANARITYVERSION_CURRENT 5
#define GP_LIBPLANARITYVERSION_REVISION 0
#define GP_LIBPLANARITYVERSION_AGE 1

    const char *gp_GetLibPlanarityVersionFull(void);

#ifdef __cplusplus
}
#endif

#endif
