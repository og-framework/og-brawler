#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerModel-rationale.md

#include "OGBrawler/CharacterVisualizationData.h"
#include "OGBrawler/Presentation/HumanoidTessellation.h"
#include "OGSimulation/SimulationFrame.h"

#include "glm/geometric.hpp"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace brawlerModel
{

inline constexpr glm::vec3 kAuthoredXToModel = simFrame::kLeft;
inline constexpr glm::vec3 kAuthoredYToModel = simFrame::kForward;
inline constexpr glm::vec3 kAuthoredZToModel = simFrame::kUp;
inline constexpr double kAuthoredUnitsPerModelUnit = static_cast<double>(simFrame::kUeCentimetresPerUnit);

static_assert(simFrameDetail::isSignedBasisAxis(kAuthoredXToModel) && simFrameDetail::isSignedBasisAxis(kAuthoredYToModel)
        && simFrameDetail::isSignedBasisAxis(kAuthoredZToModel)
        && simFrameDetail::axisIndex(kAuthoredXToModel) != simFrameDetail::axisIndex(kAuthoredYToModel)
        && simFrameDetail::axisIndex(kAuthoredXToModel) != simFrameDetail::axisIndex(kAuthoredZToModel)
        && simFrameDetail::axisIndex(kAuthoredYToModel) != simFrameDetail::axisIndex(kAuthoredZToModel),
    "brawlerModel: the authored axes map onto three different signed model axes, so a direction keeps its length and a "
    "point converts exactly before the unit division");

inline constexpr bool kAuthoredToModelReflects
    = glm::dot(glm::cross(kAuthoredXToModel, kAuthoredYToModel), kAuthoredZToModel) < 0.f;

inline constexpr bool kReverseWinding = !kAuthoredToModelReflects;

inline constexpr std::int32_t kDefaultLatitudeSegments = 12;
inline constexpr std::int32_t kDefaultLongitudeSegments = 16;
inline constexpr std::size_t kSectionCount = 3;

struct ModelSection
{
    std::uint32_t firstVertex = 0u;
    std::uint32_t vertexCount = 0u;
    std::uint32_t firstIndex = 0u;
    std::uint32_t indexCount = 0u;
};

struct BrawlerModel
{
    std::vector<glm::vec3>     positions;
    std::vector<glm::vec3>     normals;
    std::vector<glm::vec2>     uvs;
    std::vector<glm::vec4>     tangents;
    std::vector<std::uint32_t> indices;
    std::array<ModelSection, kSectionCount> sections{};
    glm::vec3 rootToModelOffset{0.f};
};

struct BrawlerModelOptions
{
    std::int32_t latitudeSegments = kDefaultLatitudeSegments;
    std::int32_t longitudeSegments = kDefaultLongitudeSegments;
};

inline glm::vec3 authoredDirectionToModel(const glm::vec3& v)
{
    return kAuthoredXToModel * v.x + kAuthoredYToModel * v.y + kAuthoredZToModel * v.z;
}

inline glm::vec3 authoredPointToModel(const glm::vec3& p)
{
    const glm::vec3 axes = authoredDirectionToModel(p);
    return glm::vec3(static_cast<float>(static_cast<double>(axes.x) / kAuthoredUnitsPerModelUnit),
        static_cast<float>(static_cast<double>(axes.y) / kAuthoredUnitsPerModelUnit),
        static_cast<float>(static_cast<double>(axes.z) / kAuthoredUnitsPerModelUnit));
}

constexpr float modelTangentSign(bool flipTangentY)
{
    return (flipTangentY ? -1.f : 1.f) * (kAuthoredToModelReflects ? -1.f : 1.f);
}

inline ModelSection appendAuthoredSection(const humanoidTessellation::SectionGeometry& authored, BrawlerModel& model)
{
    ModelSection section;
    section.firstVertex = static_cast<std::uint32_t>(model.positions.size());
    section.vertexCount = static_cast<std::uint32_t>(authored.vertices.size());
    section.firstIndex = static_cast<std::uint32_t>(model.indices.size());
    section.indexCount = static_cast<std::uint32_t>(authored.triangles.size());

    for (const glm::vec3& vertex : authored.vertices)
    {
        model.positions.push_back(authoredPointToModel(vertex));
    }
    for (const glm::vec3& normal : authored.normals)
    {
        model.normals.push_back(authoredDirectionToModel(normal));
    }
    for (const glm::vec2& uv : authored.uvs)
    {
        model.uvs.push_back(uv);
    }
    for (const humanoidTessellation::Tangent& tangent : authored.tangents)
    {
        model.tangents.push_back(glm::vec4(authoredDirectionToModel(tangent.tangentX), modelTangentSign(tangent.flipTangentY)));
    }
    for (std::size_t i = 0; i + 2 < authored.triangles.size(); i += 3)
    {
        const std::uint32_t a = section.firstVertex + static_cast<std::uint32_t>(authored.triangles[i]);
        const std::uint32_t b = section.firstVertex + static_cast<std::uint32_t>(authored.triangles[i + 1]);
        const std::uint32_t c = section.firstVertex + static_cast<std::uint32_t>(authored.triangles[i + 2]);
        model.indices.push_back(a);
        model.indices.push_back(kReverseWinding ? c : b);
        model.indices.push_back(kReverseWinding ? b : c);
    }
    return section;
}

inline BrawlerModel buildBrawlerModel(const HumanoidVisualization& authored, float capsuleHalfHeight, float rideHeight,
    const BrawlerModelOptions& options = {})
{
    BrawlerModel model;
    const EllipsoidPart* const parts[kSectionCount] = { &authored.head, &authored.torso, &authored.legs };
    humanoidTessellation::SectionGeometry geometry;
    for (std::size_t s = 0; s < kSectionCount; ++s)
    {
        humanoidTessellation::buildEllipsoidSection(*parts[s], options.latitudeSegments, options.longitudeSegments, geometry);
        model.sections[s] = appendAuthoredSection(geometry, model);
    }
    model.rootToModelOffset = simFrame::withHeight(glm::vec3(0.f), -(capsuleHalfHeight + rideHeight));
    return model;
}

} // namespace brawlerModel
