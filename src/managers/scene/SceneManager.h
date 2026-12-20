#pragma once

#include "../../scene/Scene.h"
#include "../../visitors/BaseVisitor.h"
#include "../../point/Point.h"
#include "../../materials/Material.h"
#include "../../factories/sphere/SphereFactory.h"
#include "../../component/primitive/invisible/light/BaseLight.h"
#include <map>
#include <memory>
#include "../../component/composite/Composite.h"
#include "../../visitors/params/BodyStateVisitor.h"
#include "../../scene/SceneState.h"
#include <limits>

class SceneManager {
public:
    SceneManager();
    ~SceneManager() = default;

    size_t addObject(const std::shared_ptr<BaseObject>& obj);
    void removeObject(size_t id);
    std::shared_ptr<BaseObject> getObject(size_t id);
    void setObjectName(size_t id, const std::string& name);
    std::string getObjectName(size_t id) const;
    void setOrbitCenter(size_t id, const Point& center);
    size_t addCelestialBody(const std::string &name, double radius, const Point &center, const Material &material);
    size_t addPlanet(const std::string &name, double radius, const Point &orbitCenter, double orbitRadius, double orbitAngle, double orbitSpeed, const Material &material);
    void updateCelestialBody(size_t id, double radius, const Point &center, const Material &material);
    void advanceOrbits(double deltaSeconds);
    void setCelestialMaterial(size_t id, const Material &mat);
    void transformCelestial(size_t id, double orbitRadius, double orbitSpeed);
    void setSphereFactory(std::shared_ptr<SphereFactory> factory);
    BodyParameters getBodyParameters(size_t id) const;
    void configureBody(size_t id, const BodyParameters& parameters, size_t parentId);
    size_t getParent(size_t id) const;
    bool isDescendant(size_t id, size_t ancestor) const;
    void setKeplerConstant(double value);
    double getKeplerConstant() const { return m_keplerConstant; }
    SceneState captureState() const;
    void restoreState(const SceneState& state);
    void selectBody(size_t id);
    size_t getSelectedBody() const { return m_selectedId; }
    size_t pickBody(const Point& origin, const Point& direction) const;
    double getSystemRadius() const;

    void addLightSource(std::shared_ptr<BaseLight> light);
    std::shared_ptr<BaseLight> getLightSource() const;
    void addLight(const Point& pos, const std::vector<float>& color);
    void updateLight(const Point& pos, const std::vector<float>& color);

    void accept(std::shared_ptr<BaseVisitor> visitor);
    const std::map<size_t, std::shared_ptr<BaseObject>>& getObjects() const;

private:
    Scene& m_scene;
    std::shared_ptr<SphereFactory> m_sphereFactory;
    std::map<size_t, std::string> m_names;
    std::map<size_t, std::shared_ptr<Composite>> m_systems;
    std::map<size_t, size_t> m_parents;
    double m_keplerConstant = 0.05;
    size_t m_selectedId = std::numeric_limits<size_t>::max();
    void advanceSystem(size_t id, double seconds, const Point& focus);
};
