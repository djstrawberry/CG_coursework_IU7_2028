#include "TessellatedSphereImpl.h"
#include <cmath>
#include <map>
#include <array>

TessellatedSphereImpl::TessellatedSphereImpl(double radius, const Point& center, size_t subdivisions)
    : m_subdivisions(subdivisions)
{
    m_radius = radius;
    m_center = center;
    createBaseIcosahedron();
    for (size_t i = 0; i < m_subdivisions; ++i) {
        subdivideOnce();
    }
    normalizeToSphere();
}

std::shared_ptr<SphereImpl> TessellatedSphereImpl::clone() const {
    auto cloned = std::make_shared<TessellatedSphereImpl>(m_radius, m_center, m_subdivisions);
    cloned->m_material = m_material;
    cloned->m_vertices = m_vertices;
    cloned->m_edges = m_edges;
    cloned->m_baseCenter  = m_baseCenter;
    cloned->m_orbit = m_orbit;
    cloned->m_orbitEnabled = m_orbitEnabled;
    cloned->m_spinAngle = m_spinAngle;
    cloned->m_spinSpeed = m_spinSpeed;
    cloned->m_axialTilt = m_axialTilt;
    return cloned;
}

void TessellatedSphereImpl::createBaseIcosahedron() {
    const double t = (1.0 + std::sqrt(5.0)) / 2.0;

    std::array<Point, 12> baseVerts = {{
        {-1,  t,  0}, {1,  t,  0}, {-1, -t,  0}, {1, -t,  0},
        {0, -1,  t}, {0,  1,  t}, {0, -1, -t}, {0,  1, -t},
        {t,  0, -1}, {t,  0,  1}, {-t,  0, -1}, {-t,  0,  1}
    }};

    for (const auto& v : baseVerts) {
        Point normalized = v.normalized();
        Point result = normalized * m_radius + m_center;
        m_vertices.emplace_back(result.getX(), result.getY(), result.getZ());
    }

    std::array<std::array<size_t, 3>, 20> faces = {{
        {0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11},
        {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
        {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9},
        {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}
    }};

    auto addEdge = [this](size_t a, size_t b) {
        if (a > b) std::swap(a, b);
        for (const auto& e : m_edges) {
            if (e.getStart() == a && e.getEnd() == b) return;
        }
        m_edges.emplace_back(a, b);
    };

    for (const auto& face : faces) {
        m_faces.push_back(face);
        addEdge(face[0], face[1]);
        addEdge(face[1], face[2]);
        addEdge(face[2], face[0]);
    }
}

void TessellatedSphereImpl::subdivideOnce() {
    std::vector<Vertex> newVertices = m_vertices;
    std::vector<Edge> newEdges;
    std::map<std::pair<size_t, size_t>, size_t> midpointCache;

    auto getMidpoint = [&](size_t a, size_t b) -> size_t {
        if (a > b) std::swap(a, b);
        auto key = std::make_pair(a, b);
        auto it = midpointCache.find(key);
        if (it != midpointCache.end()) {
            return it->second;
        }

        const Point direction = ((m_vertices[a].getPosition() + m_vertices[b].getPosition()) * 0.5 - m_center).normalized();
        Vertex mid(m_center + direction * m_radius);
        size_t newIdx = newVertices.size();
        newVertices.push_back(mid);
        midpointCache[key] = newIdx;
        return newIdx;
    };

    std::vector<std::array<size_t, 3>> newFaces;
    for (const auto& face : m_faces) {
        const size_t first = getMidpoint(face[0], face[1]);
        const size_t second = getMidpoint(face[1], face[2]);
        const size_t third = getMidpoint(face[2], face[0]);
        newFaces.push_back({face[0], first, third});
        newFaces.push_back({face[1], second, first});
        newFaces.push_back({face[2], third, second});
        newFaces.push_back({first, second, third});
    }
    for (const auto& face : newFaces) {
        newEdges.emplace_back(face[0], face[1]);
        newEdges.emplace_back(face[1], face[2]);
        newEdges.emplace_back(face[2], face[0]);
    }
    m_faces = std::move(newFaces);

    m_vertices = std::move(newVertices);
    m_edges = std::move(newEdges);
}

void TessellatedSphereImpl::normalizeToSphere() {
    for (auto& vertex : m_vertices) {
        Point dir(vertex.getX() - m_center.getX(),
                  vertex.getY() - m_center.getY(),
                  vertex.getZ() - m_center.getZ());
        dir = dir.normalized();
        vertex = Vertex(m_center.getX() + dir.getX() * m_radius,
                        m_center.getY() + dir.getY() * m_radius,
                        m_center.getZ() + dir.getZ() * m_radius);
    }
}

double TessellatedSphereImpl::getRadius() const { return m_radius; }
void TessellatedSphereImpl::setRadius(double r) { m_radius = r; generateMesh(); }

Point TessellatedSphereImpl::getCenter() const { return m_center; }

void TessellatedSphereImpl::setCenter(const Point& c) {
    Point offset = c - m_center;
    m_center = c;
    for (auto& v : m_vertices) {
        v.setX(v.getX() + offset.getX());
        v.setY(v.getY() + offset.getY());
        v.setZ(v.getZ() + offset.getZ());
    }
}

void TessellatedSphereImpl::setMaterial(const Material& material) { m_material = material; }
Material TessellatedSphereImpl::getMaterial() const { return m_material; }

size_t TessellatedSphereImpl::getSlices() const { return static_cast<size_t>(1 << (m_subdivisions + 1)); }
size_t TessellatedSphereImpl::getStacks() const { return static_cast<size_t>(1 << m_subdivisions); }
void TessellatedSphereImpl::setResolution(int slices, int stacks) {
    m_subdivisions = std::max(0, (slices + stacks) / 32);
    generateMesh();
}

const std::vector<Vertex>& TessellatedSphereImpl::getVertices() { return m_vertices; }
const std::vector<Vertex>& TessellatedSphereImpl::getVertices() const { return m_vertices; }
const std::vector<Edge>& TessellatedSphereImpl::getEdges() { return m_edges; }
const std::vector<Edge>& TessellatedSphereImpl::getEdges() const { return m_edges; }

void TessellatedSphereImpl::generateMesh() {
    m_vertices.clear();
    m_edges.clear();
    m_faces.clear();
    createBaseIcosahedron();
    for (size_t i = 0; i < m_subdivisions; ++i) {
        subdivideOnce();
    }
    normalizeToSphere();
}

void TessellatedSphereImpl::accept(std::shared_ptr<BaseVisitor> visitor)
{
    if (visitor) visitor->visit(*this);
}
