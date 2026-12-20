#pragma once

#include "../BaseVisitor.h"
#include "../../component/primitive/visible/model/impl/parametric/ParametricSphereImpl.h"
#include "../../component/primitive/visible/model/impl/tessellated/TessellatedSphereImpl.h"
#include <optional>

struct BodyParameters {
    double radius = 2.0;
    Material material;
    OrbitParameters orbit;
    double spinSpeed = 0.35;
    double axialTilt = 0.15;
    bool orbitEnabled = true;
    double spinAngle = 0.0;
    int geometryType = 0;
    size_t slices = 36;
    size_t stacks = 24;
    size_t subdivisions = 3;
};

class BodyStateVisitor : public BaseVisitor {
    BodyParameters* m_output;
    std::optional<BodyParameters> m_input;
    Point m_focus;
    std::optional<bool> m_selection;

    void process(SphereImpl& sphere) const {
        if (m_selection) sphere.setSelected(*m_selection);
        if (m_input) {
            if (sphere.getGeometryType() == 0 &&
                (sphere.getSlices() != m_input->slices || sphere.getStacks() != m_input->stacks))
                sphere.setResolution(int(m_input->slices), int(m_input->stacks));
            sphere.setOrbit(m_input->orbit, m_input->orbitEnabled);
            sphere.setRotation(m_input->spinSpeed, m_input->axialTilt);
            sphere.setSpinAngle(m_input->spinAngle);
            sphere.setRadius(m_input->radius);
            sphere.setMaterial(m_input->material);
            sphere.setBaseCenter(m_focus);
        }
        if (m_output) {
            *m_output = {sphere.getRadius(), sphere.getMaterial(), sphere.getOrbit(),
                         sphere.getSpinSpeed(), sphere.getAxialTilt(), sphere.hasOrbit(), sphere.getSpinAngle(),
                         sphere.getGeometryType(), sphere.getSlices(), sphere.getStacks(), sphere.getSubdivisions()};
        }
    }

public:
    explicit BodyStateVisitor(bool selected) : m_output(nullptr), m_selection(selected) {}
    explicit BodyStateVisitor(BodyParameters& output) : m_output(&output) {}
    BodyStateVisitor(const BodyParameters& input, const Point& focus)
        : m_output(nullptr), m_input(input), m_focus(focus) {}
    void visit(SphereImpl& sphere) const override { process(sphere); }
    void visit(ParametricSphereImpl& sphere) const override { process(sphere); }
    void visit(TessellatedSphereImpl& sphere) const override { process(sphere); }
    void visit(CameraImpl&) const override {}
    void visit(LightImpl&) const override {}
};
