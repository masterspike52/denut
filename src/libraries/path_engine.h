#pragma once

#include <cstdint>

// PathEngine, the pathfinding library the game was linked with: what the game calls of it, not decompiled code.
// The game's calls through its interfaces' vtables are functions here, named by their slot.

class PathEngineAgent;
class PathEngineContext;
class PathEngineMesh;
class PathEngineObstacleSet;
class PathEngineRootInterface;
class PathEngineShape;
class PathQueryCallback;

struct PathEnginePosition // a position on a mesh: two coordinates and a cell, -1 for none
{
    int32_t x;    // 0x00
    int32_t y;    // 0x04
    int32_t cell; // 0x08
};

// The root interface, which PathEngine_Get makes.
PathEngineRootInterface* PathEngine_InitialiseAndObtainRootInterface(void* errorHandler); // 0x82BC7F80
void PathEngine_Shutdown(); // 0x82BC8000, frees what the root was made with
PathEngineShape* PathEngineRootInterface_NewShape(PathEngineRootInterface* root, int32_t count,
                                            const int32_t* coords); // vf8, a new shape from x,y pairs
// vf9: a mesh from a buffer in the format ("tok" or "xml"), with null-ended name and value pairs.
PathEngineMesh* PathEngineRootInterface_LoadMesh(PathEngineRootInterface* root, const char* format, const uint8_t* data,
                                               int32_t size, const char* const* attributes);
void PathEngineRootInterface_SeedRandom(PathEngineRootInterface* root, uint32_t seed); // vf15
// vf16 and vf17: whether a collision and a pathfind preprocess block can be loaded.
bool PathEngineRootInterface_IsCollisionDataValid(PathEngineRootInterface* root, const uint8_t* data, int32_t size);
bool PathEngineRootInterface_IsPathDataValid(PathEngineRootInterface* root, const uint8_t* data, int32_t size);
void PathEngineRootInterface_DestroyAllObjects(PathEngineRootInterface* root); // vf18

// The mesh a world's NavigationSetup holds.
void PathEngineMesh_Destroy(PathEngineMesh* mesh); // vf0, destroys it
PathEnginePosition PathEngineMesh_GetPositionBelow(PathEngineMesh* mesh, const int32_t* point); // vf18
PathEnginePosition PathEngineMesh_GetPositionNear(PathEngineMesh* mesh, const int32_t* point, int32_t horizontal,
                                      int32_t vertical); // vf20, the position nearest a point within the ranges
// vf27: the nearest free position within the distance.
PathEnginePosition PathEngineMesh_GetRandomPositionInSquare(PathEngineMesh* mesh, PathEngineContext* context,
                                      const PathEnginePosition* position, int32_t distance, int32_t maxTries);
PathEnginePosition PathEngineMesh_GetRandomPositionInQuad(PathEngineMesh* mesh, PathEngineContext* context, const PathEnginePosition* centre,
                                      const int32_t* corners, int32_t maxTries); // vf28; corners are 4 pairs
float PathEngineMesh_GetHeightAt(PathEngineMesh* mesh, const PathEnginePosition* position); // vf31, a height
void PathEngineMesh_BurnInContext(PathEngineMesh* mesh, PathEngineContext* context);          // vf35
int32_t PathEngineMesh_AddEndPoint(PathEngineMesh* mesh, const PathEnginePosition* position); // vf38, adds an end point
int32_t PathEngineMesh_AddConnection(PathEngineMesh* mesh, int32_t from, int32_t to,
                               int32_t penalty); // vf39, adds a connection between two end points
int32_t PathEngineMesh_GetEndPointCount(PathEngineMesh* mesh);                           // vf40, the end point count
PathEnginePosition PathEngineMesh_GetEndPoint(PathEngineMesh* mesh, int32_t index); // vf41, an end point
int32_t PathEngineMesh_GetConnectionCount(PathEngineMesh* mesh);                           // vf42, the connection count
void PathEngineMesh_GetConnection(PathEngineMesh* mesh, int32_t index, int32_t* from, int32_t* to,
                            int32_t* penalty); // vf43, a connection's end points and penalty
void PathEngineMesh_BuildCollision(PathEngineMesh* mesh, PathEngineShape* shape, int32_t unk); // vf45
void PathEngineMesh_BuildPathGraph(PathEngineMesh* mesh, PathEngineShape* shape, int32_t unk); // vf46
void PathEngineMesh_ReleaseBuildData(PathEngineMesh* mesh);                            // vf49
uint8_t PathEngineMesh_HasCollisionFor(PathEngineMesh* mesh, PathEngineShape* shape); // vf50, 1 when ready
uint8_t PathEngineMesh_HasPathGraphFor(PathEngineMesh* mesh, PathEngineShape* shape); // vf51, likewise
// vf54 and vf55: load a shape's two preprocess blocks from the mesh asset.
void PathEngineMesh_LoadCollision(PathEngineMesh* mesh, PathEngineShape* shape, const uint8_t* data, int32_t size);
void PathEngineMesh_LoadPathGraph(PathEngineMesh* mesh, PathEngineShape* shape, const uint8_t* data, int32_t size);
PathEngineAgent* PathEngineMesh_NewAgent(PathEngineMesh* mesh, PathEngineShape* shape,
                                         const PathEnginePosition* position); // vf56, places an agent
PathEngineContext* PathEngineMesh_NewContext(PathEngineMesh* mesh);     // vf57, a new context
PathEngineObstacleSet* PathEngineMesh_NewObstacleSet(PathEngineMesh* mesh); // vf58, a new obstacle set
PathEnginePosition PathEngineMesh_FindClosestFreePosition(PathEngineMesh* mesh, PathEngineShape* shape, PathEngineContext* context,
                                      const PathEnginePosition* position, int32_t maxDistance); // vf63
uint8_t PathEngineMesh_IsImpassableAt(PathEngineMesh* mesh, PathEngineContext* context,
                               const PathEnginePosition* position); // vf89, whether something is in the way

void PathEngineShape_Destroy(PathEngineShape* shape); // vf0, destroys it

// A context: the agents and the obstacle sets a query takes into account.
void PathEngineContext_Destroy(PathEngineContext* context);                                  // vf0, destroys it
void PathEngineContext_AddAgent(PathEngineContext* context, PathEngineAgent* agent);          // vf1, adds an agent
void PathEngineContext_RemoveAgent(PathEngineContext* context, PathEngineAgent* agent);          // vf2, removes it
int32_t PathEngineContext_GetAgentCount(PathEngineContext* context);                               // vf3, the agent count
PathEngineAgent* PathEngineContext_GetAgent(PathEngineContext* context, int32_t index);       // vf4
void PathEngineContext_AddObstacleSet(PathEngineContext* context, PathEngineObstacleSet* set);      // vf6, adds a set
void PathEngineContext_RemoveObstacleSet(PathEngineContext* context, PathEngineObstacleSet* set);      // vf7, removes it
int32_t PathEngineContext_GetObstacleSetCount(PathEngineContext* context);                               // vf8, the set count
PathEngineObstacleSet* PathEngineContext_GetObstacleSet(PathEngineContext* context, int32_t index); // vf9
void PathEngineContext_PrepareCostsForShape(PathEngineContext* context, PathEngineShape* shape);         // vf11
void PathEngineContext_SetSurfaceCost(PathEngineContext* context, int32_t index, float cost);      // vf12
void PathEngineContext_SetBounds(PathEngineContext* context, const int32_t* bounds);          // vf14
void PathEngineContext_ClearBounds(PathEngineContext* context);                                 // vf15, clears them
void PathEngineContext_SetConnectionPenalty(PathEngineContext* context, int32_t value, int32_t penalty); // vf16

void PathEngineObstacleSet_Destroy(PathEngineObstacleSet* set);                         // vf0, destroys it
void PathEngineObstacleSet_AddAgent(PathEngineObstacleSet* set, PathEngineAgent* agent); // vf1, adds an agent
void PathEngineObstacleSet_RemoveAgent(PathEngineObstacleSet* set, PathEngineAgent* agent); // vf2, removes it
bool PathEngineObstacleSet_HasAgent(PathEngineObstacleSet* set, PathEngineAgent* agent); // vf5, holds it

// An agent: a shape placed on the mesh.
void PathEngineAgent_Destroy(PathEngineAgent* agent); // vf0, destroys it
// vf2: what the agent was placed with, which the caller destroys through its vf0.
void* PathEngineAgent_GetShape(PathEngineAgent* agent);
void PathEngineObject_Destroy(void* object);                                               // vf0 of what vf2 returns
void PathEngineAgent_SetUserData(PathEngineAgent* agent, void* userData);                     // vf3
PathEnginePosition PathEngineAgent_GetPosition(PathEngineAgent* agent);                       // vf5, where it is
void PathEngineAgent_MoveTo(PathEngineAgent* agent, const PathEnginePosition* position); // vf6, moves it there
uint8_t PathEngineAgent_IsBlockedAt(PathEngineAgent* agent, PathEngineContext* context,
                             const PathEnginePosition* position); // vf9, whether it can't get there

// Its paths, as the path queries of core/jobs.h ask for them.
void* PathEngineAgent_FindPath(PathEngineAgent* agent, PathEngineContext* context, const int32_t* target); // vf16
void* PathEngineAgent_FindPathWithAbort(PathEngineAgent* agent, PathEngineContext* context, const int32_t* target,
                            PathQueryCallback* callback); // vf17
void* PathEngineAgent_FindPathAway(PathEngineAgent* agent, PathEngineContext* context, const int32_t* awayFrom,
                            int32_t distance); // vf18
void* PathEngineAgent_FindPathAwayWithAbort(PathEngineAgent* agent, PathEngineContext* context, const int32_t* awayFrom,
                            int32_t distance, PathQueryCallback* callback); // vf19
void* PathEngineAgent_AdvanceAlongPath(PathEngineAgent* agent, void* path, float distance,
                            PathEngineContext* context); // vf20, moves it along
void* PathEngineAgent_NewCurvedPath(PathEngineAgent* agent, void* path, PathEngineContext* context, int32_t headingX,
                            int32_t headingY, int32_t sections, float firstTurnRatio,
                            float secondTurnRatio); // vf22, a curved copy

void PathEnginePath_Destroy(void* path);                              // vf0, destroys it
int32_t PathEnginePath_GetPointCount(void* path);                           // vf1, its point count
PathEnginePosition PathEnginePath_GetPoint(void* path, int32_t index); // vf2, a point
int32_t PathEnginePath_GetConnectionFrom(void* path, int32_t index);            // vf3, the connection from a point, or -1
