#pragma once
#include "managers/ManagerProvider.h"
#include "managers/scene/SceneManager.h"
#include "managers/camera/CameraManager.h"
#include "component/primitive/invisible/camera/CameraAdapter.h"
#include "component/primitive/invisible/camera/default/DefaultCamera.h"
#include "component/primitive/visible/model/impl/parametric/ParametricSphereImpl.h"
#include "component/primitive/visible/model/impl/tessellated/TessellatedSphereImpl.h"
#include <tuple>

namespace experiment {
constexpr size_t width = 1280, height = 720;
using Configuration = std::tuple<int, int, int>;
inline std::vector<Configuration> configurations() {
    std::vector<Configuration> result;
    for (int count : {0, 1, 4, 8, 16, 24})
        for (int slices : {16, 32, 64, 128}) result.emplace_back(count, slices, slices / 2);
    return result;
}
inline Point center(int index) {
    return Point((index % 6 - 2.5) * 2.6, 0, (index / 6 - 1.5) * 2.6);
}
inline Material material(bool star) {
    Material result = star ? Material(1, 1, 1) : Material(0.3f, 0.55f, 0.8f);
    result.setIsStar(star);
    return result;
}
inline std::shared_ptr<DefaultCameraImpl> camera() {
    auto result = std::make_shared<DefaultCameraImpl>();
    result->setPosition(Point(0, -24, 0)); result->setTarget(Point{}); result->setFov(60);
    return result;
}
// Untimed scene placement only. Regeneration avoids roundoff from intermediate
// orbital placement during restoreState and reproduces the old world vertices.
class PlaceBody : public BaseVisitor {
    Point m_center;
    void place(SphereImpl& sphere) const {
        sphere.setOrbit(OrbitParameters{}, false);
        sphere.setCenter(m_center);
        sphere.generateMesh();
    }
public:
    explicit PlaceBody(Point center) : m_center(center) {}
    void visit(SphereImpl& sphere) const override { place(sphere); }
    void visit(ParametricSphereImpl& sphere) const override { place(sphere); }
    void visit(TessellatedSphereImpl& sphere) const override { place(sphere); }
    void visit(CameraImpl&) const override {}
    void visit(LightImpl&) const override {}
};
inline void prepare(const Configuration& configuration) {
    const auto [count, slices, stacks] = configuration;
    SceneState state;
    state.lightColor = {1, 1, 1, 1};
    for (int id = 0; id <= count; ++id) {
        BodyParameters parameters;
        parameters.radius = id == 0 ? 1 : 0.7;
        parameters.material = material(id == 0);
        parameters.slices = id == 0 ? 64 : slices;
        parameters.stacks = id == 0 ? 32 : stacks;
        state.bodies.push_back({size_t(id), 0, "Body " + std::to_string(id), parameters});
    }
    auto manager = ManagerProvider::getSceneManager();
    manager->restoreState(state);
    for (int id = 0; id <= count; ++id)
        manager->getObject(id)->accept(std::make_shared<PlaceBody>(id == 0 ? Point{} : center(id - 1)));
}
inline void installCamera() {
    auto manager = ManagerProvider::getCameraManager();
    manager->setActiveCamera(manager->addCamera(std::make_shared<CameraAdapter>(camera())));
}
} // namespace experiment
