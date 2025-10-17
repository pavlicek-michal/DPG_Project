// ============================================================================
//
// ray.h
//	  CRay class - core of the ray-tracer design.
//
// Class: CRay
//
// Licence: The use of this C++ file is allowed only for the subject
// "Data structures for computer graphics", lectured by Vlastimil Havran,
// at Czech Technical University in Prague. Any other usage and distribution
// to any 3rd party, including its modified versions, requires written signed
// permission from Vlastimil Havran (havran_AT_fel.cvut.cz), see file doc/Licence.txt
//
// Last editing by Vlastimil Havran, 2023.

#ifndef __RAY_H__
#define __RAY_H__

// standard headers
#include <vector>
#include <glm/vec3.hpp>
#include <glm/glm.hpp>

// nanoGOLEM headers
#include "configh.h"

__BEGIN_GOLEM_HEADER

// forward declarations
class CObject3D;

// -------------------------------------------------------------------
// CRay class.  A ray is defined by a location and a direction.
// The direction is always normalized (length == 1).
// -------------------------------------------------------------------
class CRay
{
public:
  // constructors
  CRay(const glm::vec3 &wherefrom, const glm::vec3 &whichdir) {
    loc = wherefrom;
    dir = glm::normalize(whichdir);
    Init();
  }
  // dummy constructor
  CRay() {}

  // Inititalize the ray again when already constructed
  void Init(const glm::vec3 &wherefrom, const glm::vec3 &whichdir,
	    bool dirNormalized = false) {
    loc = wherefrom;
    dir = (dirNormalized) ? whichdir: glm::normalize(whichdir) ;
    Init();
  }

  // --------------------------------------------------------
  // Extrapolate ray given a signed distance, returns a point
  // --------------------------------------------------------
  glm::vec3 Extrap(float t) const {
    return loc + dir * t;
  }

  // -----------------------------------
  // Reflects direction of reflection for the ray, 
  // given the normal to the surface.
  // -----------------------------------
  glm::vec3 ReflectRay(const glm::vec3 &N) const {
    return dir + (2.0f * glm::dot(N, -dir))*N;
  }

  // returns ID of this ray (use for mailboxes)
  int GetID() const { return ID; }

  // set unique ID for a given ray - always avoid setting to zero
  void SetID() {
    if ((ID = ++genID) == 0)
      ID = ++genID;
  }
  // set ID to explicit value - it can be even 0 for rays transformed
  // to the canonical object space to supress the mailbox failure.
  void SetID(int newID) {
    ID = newID;
    // note that transfID is not changed!
  }

  inline void SetLoc(const glm::vec3 &l);
  const glm::vec3& GetLoc() const { return loc; }
  glm::vec3  GetLoc() { return loc; }

  void SetDir(const glm::vec3 &ndir) { dir = ndir;} 
  const glm::vec3& GetDir() const { return dir; }
  glm::vec3 GetDir() { return dir; }

private:
  glm::vec3 loc, dir;		// Describes ray origin and vector

  // unique ID of a ray for the use in the mailboxes
  int ID;
  /// Precompute some CRay parameters. Most of them used for ropes traversal.
  inline void Init();

  // generator ID
  static int genID;

  // Precompute some values that are necessary.
  inline void Precompute();
};

// --------------------------------------------------------------------------
//  CRay::SetLoc()
// --------------------------------------------------------------------------
inline void
CRay::SetLoc(const glm::vec3 &l)
{
  loc = l;
}

// --------------------------------------------------------------------------
//  CRay::Precompute()
// --------------------------------------------------------------------------
inline void
CRay::Precompute()
{
  SetID();
}

// --------------------------------------------------------------------------
//  CRay::Init()
// --------------------------------------------------------------------------
inline void
CRay::Init()
{
  // apply the standard precomputation
  Precompute();
}

__END_GOLEM_HEADER

#endif // __RAY_H__

