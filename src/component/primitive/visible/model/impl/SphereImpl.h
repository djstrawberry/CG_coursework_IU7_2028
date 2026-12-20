#pragma once

#include "../../../../../point/Point.h"
#include "../../../../../materials/Material.h"
#include "../../../../../visitors/BaseVisitor.h"
#include "../vertex/Vertex.h"
#include "../edge/Edge.h"
#include <memory>
#include <vector>
#include <array>
#include "Orbit.h"

class SphereImpl {
protected:
    Material m_material;
    double m_radius;
    Point m_center;
    Point m_baseCenter;
    OrbitParameters m_orbit;
    bool m_orbitEnabled = false;
    double m_spinAngle = 0.0;
    double m_spinSpeed = 0.35;
    double m_axialTilt = 0.15;
    bool m_selected = false;
public:
    bool isSelected() const { return m_selected; }
    void setSelected(bool selected) { m_selected = selected; }
    const OrbitParameters& getOrbit() const { return m_orbit; }
    bool hasOrbit() const { return m_orbitEnabled; }
    double getSpinAngle() const { return m_spinAngle; }
    double getSpinSpeed() const { return m_spinSpeed; }
    double getAxialTilt() const { return m_axialTilt; }
    virtual int getGeometryType() const { return 0; }
    virtual size_t getSubdivisions() const { return 0; }
    void setSpinAngle(double angle) {
        if (!std::isfinite(angle)) throw std::invalid_argument("Некорректный угол вращения");
        m_spinAngle = OrbitParameters::wrap(angle);
    }
    void setOrbit(const OrbitParameters& orbit, bool enabled) {
        orbit.validate();
        m_orbit = orbit;
        m_orbitEnabled = enabled;
    }
    void setRotation(double speed, double tilt) {
        if (!std::isfinite(speed) || !std::isfinite(tilt))
            throw std::invalid_argument("Invalid rotation parameters");
        m_spinSpeed = speed;
        m_axialTilt = tilt;
    }

    void advance(double seconds, const Point& focus) {
        m_baseCenter = focus;
        if (m_orbitEnabled) {
            m_orbit.advance(seconds);
            setCenter(focus + m_orbit.position());
        }
        m_spinAngle = OrbitParameters::wrap(m_spinAngle + m_spinSpeed * seconds);
    }

    virtual std::vector<std::array<size_t, 3>> getTriangles() const {
        std::vector<std::array<size_t, 3>> triangles;
        for (size_t stack = 0; stack < getStacks(); ++stack)
            for (size_t slice = 0; slice < getSlices(); ++slice) {
                const size_t first = stack * (getSlices() + 1) + slice;
                const size_t below = first + getSlices() + 1;
                triangles.push_back({first, first + 1, below});
                triangles.push_back({first + 1, below + 1, below});
            }
        return triangles;
    }
    SphereImpl() = default;
    virtual ~SphereImpl() = default;

    virtual std::shared_ptr<SphereImpl> clone() const = 0;
    
    virtual double getRadius() const = 0;
    virtual void setRadius(double r) = 0;
    
    virtual Point getCenter() const = 0;
    virtual void setCenter(const Point& center) = 0;

    virtual void setMaterial(const Material& material) = 0;
    virtual Material getMaterial() const = 0;

    virtual double getOrbitRadius() const { return m_orbitEnabled ? m_orbit.semiMajorAxis : 0.0; }
    virtual void setOrbitRadius(double radius) {
        auto orbit = m_orbit;
        orbit.semiMajorAxis = radius;
        setOrbit(orbit, true);
        updatePosition();
    }
    virtual double getOrbitSpeed() const { return m_orbitEnabled ? 360.0 / m_orbit.period() : 0.0; }
    virtual void setOrbitSpeed(double speed) {
        if (!std::isfinite(speed) || (speed != 0.0 && std::abs(speed - getOrbitSpeed()) > 1e-8))
            throw std::invalid_argument("Скорость обращения определяется размером орбиты и коэффициентом Кеплера");
    }
    virtual double getOrbitAngle() const { return m_orbit.meanAnomaly * 180.0 / std::numbers::pi; }
    virtual void setOrbitAngle(double angle) {
        auto orbit = m_orbit;
        orbit.meanAnomaly = angle * std::numbers::pi / 180.0;
        setOrbit(orbit, m_orbitEnabled);
        updatePosition();
    }
    virtual Point getBaseCenter() const { return m_baseCenter; }
    virtual void setBaseCenter(const Point& center) { m_baseCenter = center; updatePosition(); }

    virtual size_t getSlices() const = 0;
    virtual size_t getStacks() const = 0;
    virtual void setResolution(int slices, int stacks) = 0;

    virtual const std::vector<Vertex>& getVertices() = 0;
    virtual const std::vector<Vertex>& getVertices() const = 0;
    virtual const std::vector<Edge>& getEdges() = 0;
    virtual const std::vector<Edge>& getEdges() const = 0;

    virtual void generateMesh() = 0;

    virtual void updatePosition() {
        if (m_orbitEnabled) setCenter(m_baseCenter + m_orbit.position());
    }

    virtual void accept(std::shared_ptr<BaseVisitor> visitor)
    {
        if (visitor)
            visitor->visit(*this);
    }
};
