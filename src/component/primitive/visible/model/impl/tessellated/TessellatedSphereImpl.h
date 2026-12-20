#pragma once

#include "../SphereImpl.h"
#include "../../vertex/Vertex.h"
#include "../../edge/Edge.h"
#include "../../../../../../point/Point.h"
#include <vector>
#include <map>

class TessellatedSphereImpl : public SphereImpl {
public:
    TessellatedSphereImpl(double radius, const Point& center, size_t subdivisions = 2);
    ~TessellatedSphereImpl() override = default;

    std::shared_ptr<SphereImpl> clone() const override;

    double getRadius() const override;
    void setRadius(double r) override;

    Point getCenter() const override;
    void setCenter(const Point& c) override;

    void setMaterial(const Material& material) override;
    Material getMaterial() const override;






    size_t getSlices() const override;   
    size_t getStacks() const override;     
    void setResolution(int slices, int stacks) override;

    const std::vector<Vertex>& getVertices() override;
    const std::vector<Vertex>& getVertices() const override;
    const std::vector<Edge>& getEdges() override;
    const std::vector<Edge>& getEdges() const override;

    void generateMesh() override;
    std::vector<std::array<size_t, 3>> getTriangles() const override { return m_faces; }
    int getGeometryType() const override { return 1; }
    size_t getSubdivisions() const override { return m_subdivisions; }

    void accept(std::shared_ptr<BaseVisitor> visitor) override;

private:
    void createBaseIcosahedron();
    void subdivideOnce();
    void normalizeToSphere();

    size_t m_subdivisions;

    std::vector<Vertex> m_vertices;
    std::vector<Edge> m_edges;
    std::vector<std::array<size_t, 3>> m_faces;
    
    std::map<std::pair<size_t, size_t>, size_t> m_midpointCache;
};
