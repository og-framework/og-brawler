#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/VizDrawList-rationale.md

#include "OGBrawler/Attacks/Radial/DAttackVisualizationUtils.h"
#include "OGBrawler/Presentation/VizPalette.h"
#include "OGSimulation/SimTrig.h"
#include "OGSimulation/SimulationFrame.h"

#include "glm/geometric.hpp"
#include "glm/mat3x3.hpp"
#include "glm/vec3.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace vizDrawList
{

enum class VizOp : std::uint8_t
{
    Line = 1u,
    CircleArc = 2u,
    Triangle = 3u,
    Mesh = 4u,
    Sphere = 5u,
    Point = 6u,
    SolidBox = 7u,
};

inline constexpr std::uint32_t kArcSegments = 10u;
inline constexpr unsigned int kDefaultMeshAlpha = 150u;
inline constexpr float kDefaultSphereLifetime = -1.f;
inline constexpr float kTimedSphereExpirySeconds = 1e-6f;

struct VizVertex
{
    glm::vec3 position{0.f};
    vizPalette::Srgb8Color color{};
};
static_assert(sizeof(VizVertex) == 16u, "vizDrawList::VizVertex is one vec3 and four colour bytes, 16 bytes with no padding");

struct VizLine
{
    glm::vec3 start{0.f};
    glm::vec3 end{0.f};
    float thickness = 0.f;
    std::uint32_t colorId = 0u;
    vizPalette::Srgb8Color color{};
};

struct VizArc
{
    glm::vec3 center{0.f};
    glm::vec3 direction{0.f};
    float radius = 0.f;
    float halfAngle = 0.f;
    float thickness = 0.f;
    std::uint32_t colorId = 0u;
    vizPalette::Srgb8Color color{};
    std::uint32_t firstLine = 0u;
    std::uint32_t lineCount = 0u;
};

struct VizBatch
{
    std::uint32_t firstVertex = 0u;
    std::uint32_t vertexCount = 0u;
    std::uint32_t firstIndex = 0u;
    std::uint32_t indexCount = 0u;
    std::uint32_t colorId = 0u;
    vizPalette::Srgb8Color color{};
};

struct VizSphere
{
    glm::vec3 center{0.f};
    float radius = 0.f;
    std::uint32_t colorId = 0u;
    float lifetime = kDefaultSphereLifetime;
    vizPalette::Srgb8Color color{};
};

struct VizPoint
{
    glm::vec3 position{0.f};
};

struct VizBox
{
    glm::vec3 position{0.f};
    glm::mat3 rotation{1.f};
    glm::vec3 extents{0.f};
    std::uint32_t colorId = 0u;
    vizPalette::Srgb8Color color{};
};

struct VizCommand
{
    VizOp op = VizOp::Line;
    std::uint32_t owner = 0u;
    std::uint32_t index = 0u;
};

struct VizDrawListCapacity
{
    std::uint32_t commands = 0u;
    std::uint32_t vertices = 0u;
    std::uint32_t indices = 0u;
    std::uint32_t lines = 0u;
    std::uint32_t arcs = 0u;
    std::uint32_t batches = 0u;
    std::uint32_t spheres = 0u;
    std::uint32_t points = 0u;
    std::uint32_t boxes = 0u;
};

constexpr VizDrawListCapacity scaled(const VizDrawListCapacity& capacity, std::uint32_t factor)
{
    return VizDrawListCapacity{capacity.commands * factor, capacity.vertices * factor, capacity.indices * factor,
        capacity.lines * factor, capacity.arcs * factor, capacity.batches * factor, capacity.spheres * factor,
        capacity.points * factor, capacity.boxes * factor};
}

inline constexpr VizDrawListCapacity kPerBrawlerCapacity{272u, 192u, 424u, 248u, 16u, 24u, 8u, 2u, 2u};
inline constexpr std::uint32_t kCapacityBrawlers = 8u;
inline constexpr VizDrawListCapacity kDefaultCapacity = scaled(kPerBrawlerCapacity, kCapacityBrawlers);

inline vizPalette::Srgb8Color colorWithAlpha(unsigned int colorId, unsigned int alpha)
{
    vizPalette::Srgb8Color color = vizPalette::vizColor(colorId);
    color.a = static_cast<std::uint8_t>(alpha);
    return color;
}

inline glm::vec3 arcPoint(const glm::vec3& center, const glm::vec3& along, float radius, float angle)
{
    constexpr glm::vec3 turnAxis = simFrame::kTurnAxis;
    const simTrig::SinCos sc = simTrig::sinCos(angle);
    const glm::vec3 rotated = along * sc.cos + glm::cross(turnAxis, along) * sc.sin
        + turnAxis * (glm::dot(turnAxis, along) * (1.f - sc.cos));
    return center + rotated * radius;
}

inline bool isTimed(const VizSphere& sphere)
{
    return sphere.lifetime > 0.f;
}

template <typename AllocatorT = std::allocator<std::byte>>
class BasicVizDrawList
{
    template <typename T>
    using Vector = std::vector<T, typename std::allocator_traits<AllocatorT>::template rebind_alloc<T>>;

public:
    explicit BasicVizDrawList(const VizDrawListCapacity& capacity = kDefaultCapacity, const AllocatorT& allocator = AllocatorT())
        : m_capacity(capacity)
        , m_commands(allocator)
        , m_vertices(allocator)
        , m_indices(allocator)
        , m_lines(allocator)
        , m_arcs(allocator)
        , m_batches(allocator)
        , m_spheres(allocator)
        , m_points(allocator)
        , m_boxes(allocator)
    {
        m_commands.reserve(capacity.commands);
        m_vertices.reserve(capacity.vertices);
        m_indices.reserve(capacity.indices);
        m_lines.reserve(capacity.lines);
        m_arcs.reserve(capacity.arcs);
        m_batches.reserve(capacity.batches);
        m_spheres.reserve(capacity.spheres);
        m_points.reserve(capacity.points);
        m_boxes.reserve(capacity.boxes);
    }

    BasicVizDrawList(const BasicVizDrawList&) = delete;
    BasicVizDrawList& operator=(const BasicVizDrawList&) = delete;

    void clear()
    {
        m_commands.clear();
        m_vertices.clear();
        m_indices.clear();
        m_lines.clear();
        m_arcs.clear();
        m_batches.clear();
        m_spheres.clear();
        m_points.clear();
        m_boxes.clear();
        m_overflowCount = 0u;
    }

    bool appendLine(std::uint32_t owner, const glm::vec3& start, const glm::vec3& end, unsigned int colorId, float thickness)
    {
        if (!hasRoom(VizDrawListCapacity{1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u}))
            return refuse();
        m_commands.push_back(VizCommand{VizOp::Line, owner, sizeOf(m_lines)});
        m_lines.push_back(VizLine{start, end, thickness, colorId, vizPalette::vizColor(colorId)});
        return true;
    }

    bool appendCircleArc(std::uint32_t owner, const glm::vec3& center, const glm::vec3& direction, float radius, float halfAngle,
        unsigned int colorId, float thickness)
    {
        if (!hasRoom(VizDrawListCapacity{1u, 0u, 0u, kArcSegments, 1u, 0u, 0u, 0u, 0u}))
            return refuse();
        const vizPalette::Srgb8Color color = vizPalette::vizColor(colorId);
        m_commands.push_back(VizCommand{VizOp::CircleArc, owner, sizeOf(m_arcs)});
        m_arcs.push_back(VizArc{center, direction, radius, halfAngle, thickness, colorId, color, sizeOf(m_lines), kArcSegments});
        const glm::vec3 along = glm::normalize(direction);
        const float step = halfAngle * 2.f / static_cast<float>(kArcSegments);
        glm::vec3 previous = arcPoint(center, along, radius, -halfAngle);
        for (std::uint32_t segment = 1u; segment <= kArcSegments; ++segment)
        {
            const glm::vec3 next = arcPoint(center, along, radius, -halfAngle + step * static_cast<float>(segment));
            m_lines.push_back(VizLine{previous, next, thickness, colorId, color});
            previous = next;
        }
        return true;
    }

    bool appendTriangle(std::uint32_t owner, const glm::vec3& one, const glm::vec3& two, const glm::vec3& three, unsigned int colorId)
    {
        if (!hasRoom(VizDrawListCapacity{1u, 3u, 3u, 0u, 0u, 1u, 0u, 0u, 0u}))
            return refuse();
        const vizPalette::Srgb8Color color = vizPalette::vizColor(colorId);
        const std::uint32_t firstVertex = sizeOf(m_vertices);
        m_commands.push_back(VizCommand{VizOp::Triangle, owner, sizeOf(m_batches)});
        m_batches.push_back(VizBatch{firstVertex, 3u, sizeOf(m_indices), 3u, colorId, color});
        m_vertices.push_back(VizVertex{one, color});
        m_vertices.push_back(VizVertex{two, color});
        m_vertices.push_back(VizVertex{three, color});
        m_indices.push_back(firstVertex);
        m_indices.push_back(firstVertex + 1u);
        m_indices.push_back(firstVertex + 2u);
        return true;
    }

    bool appendMesh(std::uint32_t owner, std::span<const glm::vec3> vertices, std::span<const unsigned int> indices,
        unsigned int colorId, unsigned int alpha)
    {
        const std::uint32_t vertexCount = static_cast<std::uint32_t>(vertices.size());
        const std::uint32_t indexCount = static_cast<std::uint32_t>(indices.size());
        if (!hasRoom(VizDrawListCapacity{1u, vertexCount, indexCount, 0u, 0u, 1u, 0u, 0u, 0u}))
            return refuse();
        const vizPalette::Srgb8Color color = colorWithAlpha(colorId, alpha);
        const std::uint32_t firstVertex = sizeOf(m_vertices);
        m_commands.push_back(VizCommand{VizOp::Mesh, owner, sizeOf(m_batches)});
        m_batches.push_back(VizBatch{firstVertex, vertexCount, sizeOf(m_indices), indexCount, colorId, color});
        for (const glm::vec3& vertex : vertices)
            m_vertices.push_back(VizVertex{vertex, color});
        for (const unsigned int index : indices)
            m_indices.push_back(firstVertex + static_cast<std::uint32_t>(index));
        return true;
    }

    bool appendSphere(std::uint32_t owner, const glm::vec3& center, float radius, unsigned int colorId, float lifetime)
    {
        if (!hasRoom(VizDrawListCapacity{1u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u}))
            return refuse();
        m_commands.push_back(VizCommand{VizOp::Sphere, owner, sizeOf(m_spheres)});
        m_spheres.push_back(VizSphere{center, radius, colorId, lifetime, vizPalette::vizColor(colorId)});
        return true;
    }

    bool appendPoint(std::uint32_t owner, const glm::vec3& position)
    {
        if (!hasRoom(VizDrawListCapacity{1u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u}))
            return refuse();
        m_commands.push_back(VizCommand{VizOp::Point, owner, sizeOf(m_points)});
        m_points.push_back(VizPoint{position});
        return true;
    }

    bool appendSolidBox(std::uint32_t owner, const glm::vec3& position, const glm::mat3& rotation, const glm::vec3& extents,
        unsigned int colorId)
    {
        if (!hasRoom(VizDrawListCapacity{1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u}))
            return refuse();
        m_commands.push_back(VizCommand{VizOp::SolidBox, owner, sizeOf(m_boxes)});
        m_boxes.push_back(VizBox{position, rotation, extents, colorId, vizPalette::vizColor(colorId)});
        return true;
    }

    std::span<const VizCommand> commands() const { return {m_commands.data(), m_commands.size()}; }
    std::span<const VizVertex> vertices() const { return {m_vertices.data(), m_vertices.size()}; }
    std::span<const std::uint32_t> indices() const { return {m_indices.data(), m_indices.size()}; }
    std::span<const VizLine> lines() const { return {m_lines.data(), m_lines.size()}; }
    std::span<const VizArc> arcs() const { return {m_arcs.data(), m_arcs.size()}; }
    std::span<const VizBatch> batches() const { return {m_batches.data(), m_batches.size()}; }
    std::span<const VizSphere> spheres() const { return {m_spheres.data(), m_spheres.size()}; }
    std::span<const VizPoint> points() const { return {m_points.data(), m_points.size()}; }
    std::span<const VizBox> boxes() const { return {m_boxes.data(), m_boxes.size()}; }

    const VizDrawListCapacity& capacity() const { return m_capacity; }

    VizDrawListCapacity usage() const
    {
        return VizDrawListCapacity{sizeOf(m_commands), sizeOf(m_vertices), sizeOf(m_indices), sizeOf(m_lines), sizeOf(m_arcs),
            sizeOf(m_batches), sizeOf(m_spheres), sizeOf(m_points), sizeOf(m_boxes)};
    }

    std::uint32_t overflowCount() const { return m_overflowCount; }

private:
    template <typename VectorT>
    static std::uint32_t sizeOf(const VectorT& vector)
    {
        return static_cast<std::uint32_t>(vector.size());
    }

    bool hasRoom(const VizDrawListCapacity& need) const
    {
        const VizDrawListCapacity used = usage();
        return used.commands + need.commands <= m_capacity.commands && used.vertices + need.vertices <= m_capacity.vertices
            && used.indices + need.indices <= m_capacity.indices && used.lines + need.lines <= m_capacity.lines
            && used.arcs + need.arcs <= m_capacity.arcs && used.batches + need.batches <= m_capacity.batches
            && used.spheres + need.spheres <= m_capacity.spheres && used.points + need.points <= m_capacity.points
            && used.boxes + need.boxes <= m_capacity.boxes;
    }

    bool refuse()
    {
        ++m_overflowCount;
        return false;
    }

    VizDrawListCapacity m_capacity;
    Vector<VizCommand> m_commands;
    Vector<VizVertex> m_vertices;
    Vector<std::uint32_t> m_indices;
    Vector<VizLine> m_lines;
    Vector<VizArc> m_arcs;
    Vector<VizBatch> m_batches;
    Vector<VizSphere> m_spheres;
    Vector<VizPoint> m_points;
    Vector<VizBox> m_boxes;
    std::uint32_t m_overflowCount = 0u;
};

template <typename AllocatorT = std::allocator<std::byte>>
class BasicDrawListRenderer
{
public:
    BasicDrawListRenderer(BasicVizDrawList<AllocatorT>& list, std::uint32_t owner)
        : m_list(&list)
        , m_owner(owner)
    {}

    void drawLine(const glm::vec3& start, const glm::vec3& end, unsigned int colorId, float thickness) const
    {
        m_list->appendLine(m_owner, start, end, colorId, thickness);
    }

    void drawCircleArc(const glm::vec3& center, const glm::vec3& direction, float radius, float angle, unsigned int colorId,
        float thickness) const
    {
        m_list->appendCircleArc(m_owner, center, direction, radius, angle, colorId, thickness);
    }

    void drawTriangle(const glm::vec3& one, const glm::vec3& two, const glm::vec3& three, unsigned int colorId) const
    {
        m_list->appendTriangle(m_owner, one, two, three, colorId);
    }

    void drawPoint(const glm::vec3& point) const
    {
        m_list->appendPoint(m_owner, point);
    }

    void drawSphere(const glm::vec3& position, float radius, unsigned int colorId, float lifetime = kDefaultSphereLifetime) const
    {
        m_list->appendSphere(m_owner, position, radius, colorId, lifetime);
    }

    void drawSolidBox(const glm::vec3& position, const glm::mat3& rotation, const glm::vec3& extents, unsigned int colorId) const
    {
        m_list->appendSolidBox(m_owner, position, rotation, extents, colorId);
    }

    void drawMesh(const std::vector<glm::vec3>& vertices, const std::vector<unsigned int>& indices, unsigned int colorId,
        unsigned int alpha = kDefaultMeshAlpha) const
    {
        m_list->appendMesh(m_owner, std::span<const glm::vec3>(vertices.data(), vertices.size()),
            std::span<const unsigned int>(indices.data(), indices.size()), colorId, alpha);
    }

private:
    BasicVizDrawList<AllocatorT>* m_list;
    std::uint32_t m_owner;
};

using VizDrawList = BasicVizDrawList<>;
using DrawListRenderer = BasicDrawListRenderer<>;

static_assert(kArcSegments == static_cast<std::uint32_t>(dAttackVisualizationUtils::GroundFrameRenderer<DrawListRenderer>::kArcSegments),
    "vizDrawList: an arc tessellates into as many lines as GroundFrameRenderer sweeps, the count Unreal's functor passes "
    "DrawDebugCircleArc");

template <typename AllocatorT, typename RendererT>
void replay(const BasicVizDrawList<AllocatorT>& list, RendererT renderer)
{
    std::vector<glm::vec3> meshVertices;
    std::vector<unsigned int> meshIndices;
    for (const VizCommand& command : list.commands())
    {
        switch (command.op)
        {
        case VizOp::Line:
        {
            const VizLine& line = list.lines()[command.index];
            renderer.drawLine(line.start, line.end, line.colorId, line.thickness);
            break;
        }
        case VizOp::CircleArc:
        {
            const VizArc& arc = list.arcs()[command.index];
            renderer.drawCircleArc(arc.center, arc.direction, arc.radius, arc.halfAngle, arc.colorId, arc.thickness);
            break;
        }
        case VizOp::Triangle:
        {
            const VizBatch& batch = list.batches()[command.index];
            const std::span<const VizVertex> vertices = list.vertices().subspan(batch.firstVertex, 3u);
            renderer.drawTriangle(vertices[0].position, vertices[1].position, vertices[2].position, batch.colorId);
            break;
        }
        case VizOp::Mesh:
        {
            const VizBatch& batch = list.batches()[command.index];
            meshVertices.clear();
            meshIndices.clear();
            for (const VizVertex& vertex : list.vertices().subspan(batch.firstVertex, batch.vertexCount))
                meshVertices.push_back(vertex.position);
            for (const std::uint32_t index : list.indices().subspan(batch.firstIndex, batch.indexCount))
                meshIndices.push_back(static_cast<unsigned int>(index - batch.firstVertex));
            renderer.drawMesh(meshVertices, meshIndices, batch.colorId, batch.color.a);
            break;
        }
        case VizOp::Sphere:
        {
            const VizSphere& sphere = list.spheres()[command.index];
            renderer.drawSphere(sphere.center, sphere.radius, sphere.colorId, sphere.lifetime);
            break;
        }
        case VizOp::Point:
            renderer.drawPoint(list.points()[command.index].position);
            break;
        case VizOp::SolidBox:
        {
            const VizBox& box = list.boxes()[command.index];
            renderer.drawSolidBox(box.position, box.rotation, box.extents, box.colorId);
            break;
        }
        }
    }
}

struct TimedSphere
{
    glm::vec3 center{0.f};
    float radius = 0.f;
    std::uint32_t colorId = 0u;
    vizPalette::Srgb8Color color{};
    std::uint32_t owner = 0u;
    float remainingSeconds = 0.f;
};

template <typename AllocatorT = std::allocator<std::byte>>
class BasicTimedPrimitives
{
    using Vector = std::vector<TimedSphere, typename std::allocator_traits<AllocatorT>::template rebind_alloc<TimedSphere>>;

public:
    explicit BasicTimedPrimitives(std::uint32_t capacity = kDefaultCapacity.spheres, const AllocatorT& allocator = AllocatorT())
        : m_capacity(capacity)
        , m_spheres(allocator)
    {
        m_spheres.reserve(capacity);
    }

    BasicTimedPrimitives(const BasicTimedPrimitives&) = delete;
    BasicTimedPrimitives& operator=(const BasicTimedPrimitives&) = delete;

    template <typename ListAllocatorT>
    void collect(const BasicVizDrawList<ListAllocatorT>& list)
    {
        for (const VizCommand& command : list.commands())
        {
            if (command.op != VizOp::Sphere)
                continue;
            const VizSphere& sphere = list.spheres()[command.index];
            if (isTimed(sphere))
                keep(command.owner, sphere);
        }
    }

    void advance(float deltaSeconds)
    {
        std::size_t kept = 0u;
        for (std::size_t i = 0u; i < m_spheres.size(); ++i)
        {
            TimedSphere sphere = m_spheres[i];
            sphere.remainingSeconds -= deltaSeconds;
            if (sphere.remainingSeconds > kTimedSphereExpirySeconds)
                m_spheres[kept++] = sphere;
        }
        m_spheres.erase(m_spheres.begin() + static_cast<std::ptrdiff_t>(kept), m_spheres.end());
    }

    void clear() { m_spheres.clear(); }

    std::span<const TimedSphere> spheres() const { return {m_spheres.data(), m_spheres.size()}; }
    std::uint32_t capacity() const { return m_capacity; }
    std::uint32_t overflowCount() const { return m_overflowCount; }

private:
    void keep(std::uint32_t owner, const VizSphere& sphere)
    {
        for (TimedSphere& existing : m_spheres)
        {
            if (existing.center == sphere.center && existing.radius == sphere.radius && existing.colorId == sphere.colorId)
            {
                if (sphere.lifetime > existing.remainingSeconds)
                    existing.remainingSeconds = sphere.lifetime;
                return;
            }
        }
        if (m_spheres.size() >= m_capacity)
        {
            ++m_overflowCount;
            return;
        }
        m_spheres.push_back(TimedSphere{sphere.center, sphere.radius, sphere.colorId, sphere.color, owner, sphere.lifetime});
    }

    std::uint32_t m_capacity;
    Vector m_spheres;
    std::uint32_t m_overflowCount = 0u;
};

using TimedPrimitives = BasicTimedPrimitives<>;

} // namespace vizDrawList
