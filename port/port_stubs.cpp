// Definitions the original's linker never needed: they are only used by functions that nothing calls (LINK /OPT:REF drops
// such functions with their undefined references; lld reports them).
#include "Engine/Collision/scPartitionerStatic.h"

scPhysics* pDebugStaticPhysics = 0;
scPhysics* pDebugMobilePhysics = 0;
cCollisionObject* pDebugStaticObject = 0;
cCollisionObject* pDebugMobileObject = 0;
