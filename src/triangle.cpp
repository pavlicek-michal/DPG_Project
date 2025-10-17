// ===================================================================
//
// triangle.cpp
//     Source file for Triangle class in nanoGOLEM.
//
// Licence: The use of this C++ file is allowed only for the subject
// "Data structures for computer graphics", lectured by Vlastimil Havran,
// at Czech Technical University in Prague. Any other usage and distribution
// to any 3rd party, including its modified versions, requires written signed
// permission from Vlastimil Havran (havran_AT_fel.cvut.cz), see file doc/Licence.txt
//
// Last editing by Vlastimil Havran, 2023

// nanoGOLEM headers
#include "configg.h"
#include "ray.h"
#include "triangle.h"

__BEGIN_GOLEM_SOURCE

void
CObject3D::SetCountID(int newCnt)
{
  CObject3D::countID = newCnt;
}

int
CObject3D::countID = 0;

bool
CObject3D::twoSidedPlanars = false;

// Computes a ray-triangle intersection
bool
CTriangle::NearestInt(CRay &ray, CHitPointInfo &info) const
{
  glm::vec3 e1 = vertices[1] - vertices[0];
  glm::vec3 e2 = vertices[2] - vertices[0];
  glm::vec3 p = glm::cross(ray.GetDir(), e2);
  float a = glm::dot(e1, p);

  if (fabs(a) < CLimits::Small)
    return false; // perpendicular, not intersected

  float f = 1.0f / a;
  if ((twoSidedPlanars) && (f < 0.f)) {
    f = -f; // both sides of a triangle are visible
  }
  glm::vec3 s = ray.GetLoc() - vertices[0];
  glm::vec3 q = glm::cross(s, e1);
  float t = f * glm::dot(e2, q);
  if (t < CLimits::Threshold) // ray goes away from triangle
    return false; // not intersected

  const float eps = 3e-5f;

  // Using barycentric coordinates with respect to vertex[0]
  float alpha = f * glm::dot(s, p);
  if ((alpha < -eps) ||
      (alpha > 1.0f + eps))
    return false; // not intersected

  float beta = f * glm::dot(ray.GetDir(), q);

  if ((beta < -eps) ||
      (alpha + beta > 1.0f + eps))
    return false; // not intersected

  if (t < info.GetMaxT()) {
    // Remember the closest intersection
    info.SetT(t);
    info.SetObject(this);
    info.SetMaxT(t);
    info.alpha = alpha;
    info.beta = beta;
    return true;	// intersected
  }
  return false; // not intersected
}

CTriangleNorm::CTriangleNorm(const glm::vec3 newVertices[3], const glm::vec3 newNormals[3]) :
  CTriangle(newVertices)
{
  normals[0] = newNormals[0];
  normals[1] = newNormals[1];
  normals[2] = newNormals[2];
}

CTriangleNorm::CTriangleNorm(const glm::vec3 newVertices[3], const glm::vec3 &newNormal) :
  CTriangle(newVertices)
{
  normals[0] = newNormal;
  normals[1] = newNormal;
  normals[2] = newNormal;
}

// -----------------------------------------------------------------
// Triangle with normals specified at vertices
void
CTriangleNorm::FindNormal(CHitPointInfo &info) const
{
  glm::vec3 N = normals[0] * (1.0f - info.alpha - info.beta) +
    normals[1] * info.alpha + normals[2] * info.beta;
  N = glm::normalize(N);
  info.SetNormal(N);
}

// -----------------------------------------------------------------
// Triangle with interpolated UV
CTriangleInt::CTriangleInt(const glm::vec3 newVertices[3], const glm::vec3 newNormals[3],
			   const glm::vec2 newUV[3]) :
  CTriangleNorm(newVertices, newNormals)
{
  for (int i = 0; i < 3; i++) {
    vectorU[i] = glm::vec3(0.f);
    vectorU[i] = glm::vec3(0.f);
  }
  uv[0] = newUV[0];
  uv[1] = newUV[1];
  uv[2] = newUV[2];
}

void
CTriangleInt::GetUV(CHitPointInfo &info) const
{
  glm::vec2 uvI = uv[0] * (1.0f - info.alpha - info.beta) +
    uv[1] * info.alpha + uv[2] * info.beta;
  //info.SetUV(uvI[0], uvI[1]);
  info.SetUV(uvI.x, uvI.y);
}

void
CTriangleInt::GetUVvectors(CHitPointInfo &info) const
{
  FindNormal(info);
  GetUV(info);
  glm::vec3 U = vectorU[0] * (1.0f - info.alpha - info.beta) +
    vectorU[1] * info.alpha + vectorU[2] * info.beta;
  U = glm::normalize(U);
  glm::vec3 V = vectorV[0] * (1.0f - info.alpha - info.beta) +
    vectorV[1] * info.alpha + vectorV[2] * info.beta;
  V = glm::normalize(V);
  info.SetDifferentials(U, V);
}

__END_GOLEM_SOURCE

