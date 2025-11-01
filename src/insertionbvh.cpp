// ===================================================================
//
// insertionbvh.cpp
//      Implementation of insertion-based BVH optimization
//
// ===================================================================
#include "insertionbvh.h"

#include <glm/vec3.hpp>

#include "configg.h"
#include "hminfo.h"
#include "ray.h"
#include "tdbvh.h"
#include "world.h"

__BEGIN_GOLEM_SOURCE

void CInsertionBVH::BuildUp(const CObjectList& objlist) {
	// calls the original BuildUp function from CTDBVH
	CTDBVH::BuildUp(objlist);

	STATUS << "CTDBVH base build finished. Optimization should start here eventually." << endl;
}

void CInsertionBVH::OptimizeBVH() {}

float CInsertionBVH::CalculateSAHCost() {}

void CInsertionBVH::SelectNodesToOptimize() {}

__END_GOLEM_SOURCE