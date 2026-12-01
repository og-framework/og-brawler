#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/HumanoidTessellation-rationale.md

#include "OGBrawler/CharacterVisualizationData.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include "glm/geometric.hpp"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace humanoidTessellation
{

struct Tangent
{
    glm::vec3 tangentX{0.f};
    bool flipTangentY = false;
};

struct SectionGeometry
{
    std::vector<glm::vec3>    vertices;
    std::vector<std::int32_t> triangles;
    std::vector<glm::vec3>    normals;
    std::vector<glm::vec2>    uvs;
    std::vector<Tangent>      tangents;
};

inline void buildEllipsoidSection(
    const EllipsoidPart& part,
    std::int32_t latitudeSegments,
    std::int32_t longitudeSegments,
    SectionGeometry& outGeometry)
{
    outGeometry.vertices.clear();
    outGeometry.triangles.clear();
    outGeometry.normals.clear();
    outGeometry.uvs.clear();
    outGeometry.tangents.clear();

    const glm::vec3 radii     = part.radii;
    const glm::quat rotation  = part.localRotation;
    const glm::vec3 offset    = part.localOffset;

    const std::int32_t numRings   = latitudeSegments + 1;
    const std::int32_t numCols    = longitudeSegments + 1;

    outGeometry.vertices.reserve(numRings * numCols);
    outGeometry.normals.reserve(numRings * numCols);
    outGeometry.uvs.reserve(numRings * numCols);

    outGeometry.tangents.reserve(numRings * numCols);

    for (std::int32_t ring = 0; ring <= latitudeSegments; ++ring)
    {
        const float v      = static_cast<float>(ring) / static_cast<float>(latitudeSegments);
        const float lat    = v * glm::pi<float>();
        const float sinLat = std::sin(lat);
        const float cosLat = std::cos(lat);

        for (std::int32_t col = 0; col <= longitudeSegments; ++col)
        {
            const float u      = static_cast<float>(col) / static_cast<float>(longitudeSegments);
            const float lon    = u * 2.f * glm::pi<float>();
            const float sinLon = std::sin(lon);
            const float cosLon = std::cos(lon);

            const glm::vec3 dir(sinLat * cosLon, sinLat * sinLon, cosLat);

            const glm::vec3 localPos(dir.x * radii.x, dir.y * radii.y, dir.z * radii.z);

            const glm::vec3 localNormal = glm::normalize(glm::vec3(dir.x / radii.x, dir.y / radii.y, dir.z / radii.z));

            glm::vec3 localTangent(-sinLon * radii.x, cosLon * radii.y, 0.f);
            const float tangentLen = glm::length(localTangent);
            localTangent = (tangentLen > 1e-6f) ? (localTangent / tangentLen) : glm::vec3(1.f, 0.f, 0.f);

            const glm::vec3 worldPos     = rotation * localPos + offset;
            const glm::vec3 worldNormal  = rotation * localNormal;
            const glm::vec3 worldTangent = rotation * localTangent;

            outGeometry.vertices.push_back(worldPos);
            outGeometry.normals.push_back(worldNormal);
            outGeometry.uvs.push_back(glm::vec2(u, v));
            outGeometry.tangents.push_back(Tangent{worldTangent, false});
        }
    }

    outGeometry.triangles.reserve(latitudeSegments * longitudeSegments * 6);

    for (std::int32_t ring = 0; ring < latitudeSegments; ++ring)
    {
        for (std::int32_t col = 0; col < longitudeSegments; ++col)
        {
            const std::int32_t i0 = ring       * numCols + col;
            const std::int32_t i1 = ring       * numCols + col + 1;
            const std::int32_t i2 = (ring + 1) * numCols + col;
            const std::int32_t i3 = (ring + 1) * numCols + col + 1;

            outGeometry.triangles.push_back(i0);
            outGeometry.triangles.push_back(i1);
            outGeometry.triangles.push_back(i2);

            outGeometry.triangles.push_back(i1);
            outGeometry.triangles.push_back(i3);
            outGeometry.triangles.push_back(i2);
        }
    }
}

inline void buildConvexHullSection(
    const ConvexHullPart& part,
    SectionGeometry& outGeometry)
{
    outGeometry.vertices.clear();
    outGeometry.triangles.clear();
    outGeometry.normals.clear();
    outGeometry.uvs.clear();
    outGeometry.tangents.clear();

    const glm::quat rotation = part.localRotation;
    const glm::vec3 offset   = part.localOffset;

    const std::int32_t numTriangles = static_cast<std::int32_t>(part.triangles.size() / 3);
    const std::int32_t numVerts     = numTriangles * 3;

    outGeometry.vertices.reserve(numVerts);
    outGeometry.normals.reserve(numVerts);
    outGeometry.uvs.reserve(numVerts);
    outGeometry.tangents.reserve(numVerts);
    outGeometry.triangles.reserve(numVerts);

    for (std::int32_t t = 0; t < numTriangles; ++t)
    {
        const unsigned int i0 = part.triangles[t * 3 + 0];
        const unsigned int i1 = part.triangles[t * 3 + 1];
        const unsigned int i2 = part.triangles[t * 3 + 2];

        const glm::vec3& c0 = part.corners[i0];
        const glm::vec3& c1 = part.corners[i1];
        const glm::vec3& c2 = part.corners[i2];

        const glm::vec3 rhCross = glm::cross(c1 - c0, c2 - c0);
        const float     rhLen   = glm::length(rhCross);
        const glm::vec3 localNormal = (rhLen > 1e-6f)
            ? (-rhCross / rhLen)
            : glm::vec3(0.f, 0.f, 1.f);

        const glm::vec3 edge0     = c1 - c0;
        const float     edgeLen   = glm::length(edge0);
        const glm::vec3 localTan  = (edgeLen > 1e-6f)
            ? (edge0 / edgeLen)
            : glm::vec3(1.f, 0.f, 0.f);

        const glm::vec3 worldNormal  = rotation * localNormal;
        const glm::vec3 worldTangent = rotation * localTan;

        const glm::vec3 worldPos0 = rotation * c0 + offset;
        const glm::vec3 worldPos1 = rotation * c1 + offset;
        const glm::vec3 worldPos2 = rotation * c2 + offset;

        const std::int32_t baseIndex = static_cast<std::int32_t>(outGeometry.vertices.size());

        outGeometry.vertices.push_back(worldPos0);
        outGeometry.vertices.push_back(worldPos1);
        outGeometry.vertices.push_back(worldPos2);

        outGeometry.normals.push_back(worldNormal);
        outGeometry.normals.push_back(worldNormal);
        outGeometry.normals.push_back(worldNormal);

        outGeometry.uvs.push_back(glm::vec2(0.f, 0.f));
        outGeometry.uvs.push_back(glm::vec2(1.f, 0.f));
        outGeometry.uvs.push_back(glm::vec2(0.f, 1.f));

        const Tangent tan{worldTangent, false};
        outGeometry.tangents.push_back(tan);
        outGeometry.tangents.push_back(tan);
        outGeometry.tangents.push_back(tan);

        outGeometry.triangles.push_back(baseIndex + 0);
        outGeometry.triangles.push_back(baseIndex + 1);
        outGeometry.triangles.push_back(baseIndex + 2);
    }
}

inline void buildTaperedCylinderSection(
    const TaperedCylinderPart& part,
    SectionGeometry& outGeometry)
{
    outGeometry.vertices.clear();
    outGeometry.triangles.clear();
    outGeometry.normals.clear();
    outGeometry.uvs.clear();
    outGeometry.tangents.clear();

    const glm::quat rotation = part.localRotation;
    const glm::vec3 offset   = part.localOffset;

    const std::int32_t segments   = std::max(part.segments, 3);
    const float topR       = part.topRadius;
    const float botR       = part.bottomRadius;
    const float halfH      = part.height * 0.5f;
    const float twoPi      = 2.f * glm::pi<float>();

    const std::int32_t baseSideTop = static_cast<std::int32_t>(outGeometry.vertices.size());
    for (std::int32_t i = 0; i <= segments; ++i)
    {
        const float u   = static_cast<float>(i) / static_cast<float>(segments);
        const float th  = u * twoPi;
        const float c   = std::cos(th);
        const float s   = std::sin(th);

        const glm::vec3 localPos(topR * c, topR * s, +halfH);
        glm::vec3 localNormal(c * part.height, s * part.height, botR - topR);
        const float nLen = glm::length(localNormal);
        localNormal = (nLen > 1e-6f) ? (localNormal / nLen) : glm::vec3(c, s, 0.f);

        const glm::vec3 localTan(-s, c, 0.f);

        const glm::vec3 worldPos    = rotation * localPos + offset;
        const glm::vec3 worldNormal = rotation * localNormal;
        const glm::vec3 worldTan    = rotation * localTan;

        outGeometry.vertices.push_back(worldPos);
        outGeometry.normals.push_back(worldNormal);
        outGeometry.uvs.push_back(glm::vec2(u, 0.f));
        outGeometry.tangents.push_back(Tangent{worldTan, false});
    }
    const std::int32_t baseSideBot = static_cast<std::int32_t>(outGeometry.vertices.size());
    for (std::int32_t i = 0; i <= segments; ++i)
    {
        const float u   = static_cast<float>(i) / static_cast<float>(segments);
        const float th  = u * twoPi;
        const float c   = std::cos(th);
        const float s   = std::sin(th);

        const glm::vec3 localPos(botR * c, botR * s, -halfH);
        glm::vec3 localNormal(c * part.height, s * part.height, botR - topR);
        const float nLen = glm::length(localNormal);
        localNormal = (nLen > 1e-6f) ? (localNormal / nLen) : glm::vec3(c, s, 0.f);

        const glm::vec3 localTan(-s, c, 0.f);

        const glm::vec3 worldPos    = rotation * localPos + offset;
        const glm::vec3 worldNormal = rotation * localNormal;
        const glm::vec3 worldTan    = rotation * localTan;

        outGeometry.vertices.push_back(worldPos);
        outGeometry.normals.push_back(worldNormal);
        outGeometry.uvs.push_back(glm::vec2(u, 1.f));
        outGeometry.tangents.push_back(Tangent{worldTan, false});
    }

    for (std::int32_t i = 0; i < segments; ++i)
    {
        const std::int32_t t0 = baseSideTop + i;
        const std::int32_t t1 = baseSideTop + i + 1;
        const std::int32_t b0 = baseSideBot + i;
        const std::int32_t b1 = baseSideBot + i + 1;

        outGeometry.triangles.push_back(t0);
        outGeometry.triangles.push_back(b1);
        outGeometry.triangles.push_back(b0);

        outGeometry.triangles.push_back(t0);
        outGeometry.triangles.push_back(t1);
        outGeometry.triangles.push_back(b1);
    }

    {
        const glm::vec3 localCapNormal(0.f, 0.f, 1.f);
        const glm::vec3 worldCapNormal = rotation * localCapNormal;
        const glm::vec3 localCapTan(1.f, 0.f, 0.f);
        const glm::vec3 worldCapTan    = rotation * localCapTan;
        const Tangent capTan{worldCapTan, false};

        const std::int32_t centerIdx = static_cast<std::int32_t>(outGeometry.vertices.size());
        const glm::vec3 localCenter(0.f, 0.f, +halfH);
        outGeometry.vertices.push_back(rotation * localCenter + offset);
        outGeometry.normals.push_back(worldCapNormal);
        outGeometry.uvs.push_back(glm::vec2(0.5f, 0.5f));
        outGeometry.tangents.push_back(capTan);

        const std::int32_t rimBase = static_cast<std::int32_t>(outGeometry.vertices.size());
        for (std::int32_t i = 0; i <= segments; ++i)
        {
            const float u  = static_cast<float>(i) / static_cast<float>(segments);
            const float th = u * twoPi;
            const float c  = std::cos(th);
            const float s  = std::sin(th);
            const glm::vec3 localPos(topR * c, topR * s, +halfH);
            outGeometry.vertices.push_back(rotation * localPos + offset);
            outGeometry.normals.push_back(worldCapNormal);
            outGeometry.uvs.push_back(glm::vec2(0.5f + 0.5f * c, 0.5f + 0.5f * s));
            outGeometry.tangents.push_back(capTan);
        }

        for (std::int32_t i = 0; i < segments; ++i)
        {
            outGeometry.triangles.push_back(centerIdx);
            outGeometry.triangles.push_back(rimBase + i + 1);
            outGeometry.triangles.push_back(rimBase + i);
        }
    }

    {
        const glm::vec3 localCapNormal(0.f, 0.f, -1.f);
        const glm::vec3 worldCapNormal = rotation * localCapNormal;
        const glm::vec3 localCapTan(1.f, 0.f, 0.f);
        const glm::vec3 worldCapTan    = rotation * localCapTan;
        const Tangent capTan{worldCapTan, false};

        const std::int32_t centerIdx = static_cast<std::int32_t>(outGeometry.vertices.size());
        const glm::vec3 localCenter(0.f, 0.f, -halfH);
        outGeometry.vertices.push_back(rotation * localCenter + offset);
        outGeometry.normals.push_back(worldCapNormal);
        outGeometry.uvs.push_back(glm::vec2(0.5f, 0.5f));
        outGeometry.tangents.push_back(capTan);

        const std::int32_t rimBase = static_cast<std::int32_t>(outGeometry.vertices.size());
        for (std::int32_t i = 0; i <= segments; ++i)
        {
            const float u  = static_cast<float>(i) / static_cast<float>(segments);
            const float th = u * twoPi;
            const float c  = std::cos(th);
            const float s  = std::sin(th);
            const glm::vec3 localPos(botR * c, botR * s, -halfH);
            outGeometry.vertices.push_back(rotation * localPos + offset);
            outGeometry.normals.push_back(worldCapNormal);
            outGeometry.uvs.push_back(glm::vec2(0.5f + 0.5f * c, 0.5f + 0.5f * s));
            outGeometry.tangents.push_back(capTan);
        }

        for (std::int32_t i = 0; i < segments; ++i)
        {
            outGeometry.triangles.push_back(centerIdx);
            outGeometry.triangles.push_back(rimBase + i);
            outGeometry.triangles.push_back(rimBase + i + 1);
        }
    }
}

} // namespace humanoidTessellation
